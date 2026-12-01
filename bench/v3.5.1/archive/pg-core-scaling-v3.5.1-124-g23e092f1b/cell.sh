#!/bin/bash
# cell.sh <tag> <terminals> [warehouses]
# PostgreSQL 18 at defaults in a fresh container, every PG process pinned to CPUs 0-7,
# the harness on 16-23, the wait sampler (psql inside the container) on 8-15.
set -u
tag=$1 term=$2 wh=${3:-8}
B=$HOME/bench-runs/pg-core-scaling; d=$B/runs/$tag; port=15802
S=/home/ukjin/workspaces/ckdbs/.claude/worktrees/agent-acfdcde6a78208da6/tools/eqbench/servers.sh
rm -rf "$d"; mkdir -p "$d"
{ date -u +%FT%TZ; cat /proc/loadavg; pgrep -a -f "cc1plus|cmake --build|ctest|kds_tests|cargo build" || echo "no build or test process"; } > "$d/host.txt"
$S pg-down
$S pg-up $port > $d/pg-version.txt 2>&1 || { echo "pg-up failed" > $d/FAIL; exit 1; }
$S pin eq-pg 0-7
cg=$($S cgroup eq-pg)
echo "$tag start $(date -u +%T)" >> $B/status
PSQL="podman exec -i eq-pg taskset -c 8-15 psql -X -q -h 127.0.0.1 -p $port -U postgres -d bench -At -F|"
$PSQL > $d/waits.txt 2>/dev/null <<'Q' &
select round(extract(epoch from clock_timestamp())::numeric,2), backend_type, state, coalesce(wait_event_type,''), coalesce(wait_event,''), count(*) from pg_stat_activity where backend_type in ('client backend','autovacuum worker') and pid<>pg_backend_pid() group by 2,3,4,5 \watch 0.1
Q
w1=$!
$PSQL > $d/counters.txt 2>/dev/null <<'Q' &
select round(extract(epoch from clock_timestamp())::numeric,2), (select coalesce(sum(writes),0) from pg_stat_io where object='wal'), (select coalesce(sum(fsyncs),0) from pg_stat_io where object='wal'), (select xact_commit from pg_stat_database where datname='bench'), (select xact_rollback from pg_stat_database where datname='bench'), (select deadlocks from pg_stat_database where datname='bench'), (select wal_bytes from pg_stat_wal) \watch 1
Q
w2=$!
t0=$(date +%s)
taskset -c 16-23 $B/bin/eqbench --engine pg --pg "host=127.0.0.1 port=$port user=postgres dbname=bench" --scenario s5 --seed 1 \
  --server-cpu cgroup:$cg --status $d/status.cell --json $d/out.json.part \
  --set terminals=$term --set warehouses=$wh --set seconds=40 --set alone=50 --set warmup=10 2> $d/stderr
rc=$?
echo "rc $rc $(( $(date +%s)-t0 ))s" > $d/rc
[ -f $d/out.json.part ] && mv $d/out.json.part $d/out.json
kill $w1 $w2 2>/dev/null
podman exec eq-pg psql -X -h 127.0.0.1 -p $port -U postgres -d bench -Atc "select name,setting from pg_settings where source<>'default' order by 1" > $d/nondefault-settings.txt 2>&1
podman exec eq-pg psql -X -h 127.0.0.1 -p $port -U postgres -d bench -Atc "select relname, n_tup_upd, n_tup_hot_upd, n_dead_tup, n_live_tup from pg_stat_user_tables order by 1" > $d/tables.txt 2>&1
{ date -u +%FT%TZ; cat /proc/loadavg; } >> "$d/host.txt"
$S pg-down
echo "$tag end rc=$rc $(date -u +%T)" >> $B/status
