#!/bin/bash
# pgcell.sh <tag> <scenario> [eqbench --set args...]  PostgreSQL 18 at defaults, fresh container, all processes on CPUs 0-7, harness on 16-23
set -u
tag=$1 scen=$2; shift 2
B=$HOME/bench-runs/eu-close; d=$B/runs/$tag; port=15832
S=$HOME/workspaces/ckdbs/.claude/worktrees/plan-cache-exploration-workorder/tools/eqbench/servers.sh
rm -rf "$d"; mkdir -p "$d"
{ date -u +%FT%TZ; cat /proc/loadavg; pgrep -a -x "cc1plus|cmake|ninja|ctest|kds_tests|cargo" || echo "no build or test process"; } > "$d/host.txt"
$S pg-down
$S pg-up $port > $d/pg-version.txt 2>&1 || { echo "pg-up failed" > $d/FAIL; exit 1; }
$S pin eq-pg 0-7
cg=$($S cgroup eq-pg)
echo "$tag start $(date -u +%T)" >> $B/status
t0=$(date +%s)
taskset -c 16-23 $B/bin/eqbench --engine pg --pg "host=127.0.0.1 port=$port user=postgres dbname=bench" --scenario $scen --seed 1 \
  --server-cpu cgroup:$cg --status $d/status.cell --json $d/out.json.part "$@" 2> $d/stderr
rc=$?
echo "rc $rc $(( $(date +%s)-t0 ))s" > $d/rc
[ -f $d/out.json.part ] && mv $d/out.json.part $d/out.json
podman exec eq-pg psql -X -h 127.0.0.1 -p $port -U postgres -d bench -Atc "select name,setting from pg_settings where source<>'default' order by 1" > $d/nondefault-settings.txt 2>&1
{ date -u +%FT%TZ; cat /proc/loadavg; } >> "$d/host.txt"
$S pg-down
echo "$tag end rc=$rc $(date -u +%T)" >> $B/status
