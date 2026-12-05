#!/bin/bash
# KEY-AA-001-S6, the A/B's second set, run because the first (A1 B1 A2 B2) left B's second rep below A's spread beside a
# device whose write time rose rep after rep: the same cell in the order B3 A3 B4 A4, so each configuration's four reps
# are A B B A (ash_interval_ms at its default: A1 B1 B3 A3; at 100 with the ASH read: A2 B2 B4 A4). Everything else is
# ab_cell.sh's: DEV-GATED as TXN-AA-002-S1 cut it, one gate before the set, run.py's 90 s idle before every rep.
# Then 90 s idle and H6 again (run/h6b.json), with sys.commit_wait_spans' delta a block.
set -u
D=/home/ukjin/bench-runs/key-aa-001-s6
H=$D/dpa
P=$D/log/ab.progress
CASE=DBC-C02-ICR-KDS-0013
log() { echo "$(date -u '+%H:%M:%S') $*" >> "$P"; }
log "set 2 start; harness $(git -C $H rev-parse --short HEAD); A $(cat $D/log/base.describe) B $(cat $D/log/head.describe)"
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
git -C $H diff --quiet -- configs/KDS-0013.json || { log "config not restored"; exit 1; }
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
for r in B3 A3 B4 A4; do
  case $r in A*) bin=$D/run/kds_server.base;; B*) bin=$D/run/kds_server.head;; esac
  if [ "${r:1}" = 4 ]; then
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
git -C $H checkout -q -- configs/KDS-0013.json
log "C02 end; idle 90 s; H6 start"; sleep 90
taskset -c 4 python3 $D/bin/h6_key_update.py --bin $D/run/kds_server.head --workdir $D/h6/run --port 15741 \
  --tools /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-key-aa-001/tools --out $D/run/h6b.json > $D/log/h6b.out 2>&1
log "H6 exit $?"
log "set 2 end"
