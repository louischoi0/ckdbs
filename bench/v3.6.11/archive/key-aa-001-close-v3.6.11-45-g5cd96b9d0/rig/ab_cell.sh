#!/bin/bash
# KEY-AA-001-S6, the close's A/B: C02's DBC-C02-ICR-KDS-0013 arm M (--templates mixed, no PURGE session), as
# TXN-AA-002-S1 ran it (45 s ramp-up + 210 s window, --idle 90, --attempts 1), on two release servers:
#   A = run/kds_server.base (863b0c2a5, the milestone's opening commit), B = run/kds_server.head (5cd96b9d0).
# Interleaved A1 B1 A2 B2; each binary loads its own base data (run.py keys an exploration binary's base by its hash).
# Method DEV-GATED as TXN-AA-002-S1 cut it: 90 s idle and the lone-syncer probe (gate 73,332 syncs / 6 s, 90 % of the
# rested 81,480) once before the set, at most twice; run.py restores the base and idles 90 s before every rep.
# The last run of each arm (A2, B2) collects its waits through ASH: ash_interval_ms = 100 in that run's config, and
# sys.ash read once the driver has written driver.json and before run.py stops the server (bench/README.md).
# Driver and collector unmodified: this run's copy of the archive branch txn-aa-002-s0-counters at c3eac14.
# Then H6: bin/h6_key_update.py on B, 6 blocks an arm of 5 s.
set -u
D=/home/ukjin/bench-runs/key-aa-001-s6
H=$D/dpa
P=$D/log/ab.progress
CASE=DBC-C02-ICR-KDS-0013
log() { echo "$(date -u '+%H:%M:%S') $*" >> "$P"; }
log "cell start; harness $(git -C $H rev-parse --short HEAD); A $(cat $D/log/base.describe) B $(cat $D/log/head.describe)"
log "loadavg $(cat /proc/loadavg); builds: $(pgrep -a -f 'cc1plus|cmake --build|ctest' | wc -l)"
gate=fail
for i in 1 2; do
  log "idle 90 s before probe $i"; sleep 90
  /home/ukjin/bench-runs/gf/bin/s1_probe.sh "$D/log/ab.probe"
  n=$(tail -1 "$D/log/ab.probe" | sed -n 's/.*lone syncer: \([0-9]*\) syncs.*/\1/p')
  log "probe $i: ${n:-?} syncs / 6 s"
  if [ -n "$n" ] && [ "$n" -ge 73332 ]; then gate=pass; break; fi
done
log "gate $gate"
cp $H/configs/KDS-0013.json $D/log/KDS-0013.orig.json
ash_reader() { # $1 label: waits for the newest run's driver.json, then reads sys.ash and sys.meta from the live server
  local t0=$(date +%s) d=""
  while [ $(( $(date +%s) - t0 )) -lt 900 ]; do
    d=$(ls -dt /home/ukjin/bench-runs/dpa/runs/*-smoke 2>/dev/null | head -1)
    if [ -n "$d" ] && [ "$(stat -c %Y "$d")" -ge "$t0" ] && [ -f "$d/$CASE/rep1/driver.json" ]; then
      $H/harness/oltpc/target/release/oltpc sql --engine kds --conn 127.0.0.1:15623:2 \
        --q "SELECT sample_ts_us, core, session_kind, state, event, class, late, wait_elapsed_us FROM sys.ash" > "$D/run/ash.$1.jsonl" 2> "$D/run/ash.$1.err"
      $H/harness/oltpc/target/release/oltpc sql --engine kds --conn 127.0.0.1:15623:2 \
        --q "SELECT section, field, value FROM sys.meta" > "$D/run/meta.$1.jsonl" 2>> "$D/run/ash.$1.err"
      log "ash $1: $(wc -l < "$D/run/ash.$1.jsonl") samples read from $d"
      return
    fi
    sleep 1
  done
  log "ash $1: no driver.json within 900 s"
}
cd $H
for r in A1 B1 A2 B2; do
  case $r in A*) bin=$D/run/kds_server.base;; B*) bin=$D/run/kds_server.head;; esac
  if [ "${r:1}" = 2 ]; then
    python3 -I - "$H/configs/KDS-0013.json" <<'PY'
import json, sys
c = json.load(open(sys.argv[1]))
if not any(p["name"] == "ash_interval_ms" for p in c["parameters"]):
    c["parameters"].append({"name": "ash_interval_ms", "value": "100", "default": "1000", "why": "KEY-AA-001-S6: the arm's last run collects its waits through ASH at 10 Hz (ckdbs bench/README.md)"})
json.dump(c, open(sys.argv[1], "w"), ensure_ascii=False, indent=2)
PY
    ash_reader $r &
  fi
  log "rep $r start ($(sha256sum $bin | cut -c1-8)); loadavg $(cat /proc/loadavg)"
  python3 harness/run.py $CASE --reps 1 --rampup 45 --measure 210 --idle 90 --attempts 1 --templates mixed --binary $bin >> "$D/log/ab.run.log" 2>&1
  rc=$?
  d=$(ls -dt /home/ukjin/bench-runs/dpa/runs/*-smoke | head -1)
  echo "$r $d" >> "$D/log/ab.runs"
  log "rep $r exit $rc; run $d"
  wait
done
cp $D/log/KDS-0013.orig.json $H/configs/KDS-0013.json
log "C02 end; H6 start"
taskset -c 4 python3 $D/bin/h6_key_update.py --bin $D/run/kds_server.head --workdir $D/h6/run --port 15741 \
  --tools /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-key-aa-001/tools --out $D/run/h6.json > $D/log/h6.out 2>&1
log "H6 exit $?"
log "cell end"
