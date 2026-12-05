#!/bin/bash
# Set 4b: A5 was discarded by the harness guard (foreign CPU 0.47 cores, a CLA wait loop spinning on /dev/zero); A5r replaces it, behind its own gate, after A8.
# KEY-AA-001-S6, third session (runner run 1796433602210): the operator's (B) of 2026-12-05 (KST).
# A DEV-GATED re-run of arm M, A (863b0c2a5) against B (5cd96b9d0), 4 more reps each, ASH in every rep, so every rep
# stands in the configuration of A2 B2 B4 A4 (ash_interval_ms = 100 with the ASH read); H4 is then re-judged on all
# arm-M reps of that configuration (6 per arm). The reps alternate in ABBA blocks, A5 B5 B6 A6 A7 B7 B8 A8, so each arm
# holds the earlier and the later slot equally often beside a device whose write time drifts rep after rep.
# Method: DEV-GATED as TXN-AA-002-S1 cut it and as ab_cell.sh ran it: 90 s idle, one lone-syncer probe at or above
# 73,332 before the set, run.py's 90 s idle before every rep. A set whose gate fails twice does not run.
set -u
D=/home/ukjin/bench-runs/key-aa-001-s6
H=$D/dpa
P=$D/log/ab4b.progress
CASE=DBC-C02-ICR-KDS-0013
log() { echo "$(date -u '+%H:%M:%S') $*" >> "$P"; }
log "set 4b start; harness $(git -C $H rev-parse --short HEAD); A $(cat $D/log/base.describe) B $(cat $D/log/head.describe)"
log "loadavg $(cat /proc/loadavg); builds: $(pgrep -a -f 'cc1plus|cmake --build|ctest' | wc -l)"
git -C $H diff --quiet -- configs/KDS-0013.json || { log "config not clean at start"; log "set 4b end"; exit 1; }
gate=fail
for i in 1 2; do
  log "idle 90 s before probe $i"; sleep 90
  /home/ukjin/bench-runs/gf/bin/s1_probe.sh "$D/log/ab4b.probe"
  n=$(tail -1 "$D/log/ab4b.probe" | sed -n 's/.*lone syncer: \([0-9]*\) syncs.*/\1/p')
  log "probe $i: ${n:-?} syncs / 6 s"
  if [ -n "$n" ] && [ "$n" -ge 73332 ]; then gate=pass; break; fi
done
log "gate $gate"
if [ $gate != pass ]; then log "set 4b end"; exit 2; fi
ash_reader() { # $1 label: waits for the newest run's driver.json, then reads sys.ash, sys.meta and the commit spans
  local t0=$(date +%s) d=""
  while [ $(( $(date +%s) - t0 )) -lt 900 ]; do
    d=$(ls -dt /home/ukjin/bench-runs/dpa/runs/*-smoke 2>/dev/null | head -1)
    if [ -n "$d" ] && [ "$(stat -c %Y "$d")" -ge "$t0" ] && [ -f "$d/$CASE/rep1/driver.json" ]; then
      $H/harness/oltpc/target/release/oltpc sql --engine kds --conn 127.0.0.1:15623:2 \
        --q "SELECT sample_ts_us, core, session_kind, state, event, class, late, wait_elapsed_us FROM sys.ash" > "$D/run/ash.$1.jsonl" 2> "$D/run/ash.$1.err"
      $H/harness/oltpc/target/release/oltpc sql --engine kds --conn 127.0.0.1:15623:2 \
        --q "SELECT section, field, value FROM sys.meta" > "$D/run/meta.$1.jsonl" 2>> "$D/run/ash.$1.err"
      $H/harness/oltpc/target/release/oltpc sql --engine kds --conn 127.0.0.1:15623:2 \
        --q "SELECT core, span, count, total_us, max_us FROM sys.commit_wait_spans" > "$D/run/spans.$1.jsonl" 2>> "$D/run/ash.$1.err"
      log "ash $1: $(wc -l < "$D/run/ash.$1.jsonl") samples read from $d"
      return
    fi
    sleep 1
  done
  log "ash $1: no driver.json within 900 s"
}
cd $H
python3 -I - "$H/configs/KDS-0013.json" <<'PY'
import json, sys
c = json.load(open(sys.argv[1]))
if not any(p["name"] == "ash_interval_ms" for p in c["parameters"]):
    c["parameters"].append({"name": "ash_interval_ms", "value": "100", "default": "1000", "why": "KEY-AA-001-S6: the arm's last run collects its waits through ASH at 10 Hz (ckdbs bench/README.md)"})
json.dump(c, open(sys.argv[1], "w"), ensure_ascii=False, indent=2)
PY
for r in A5r; do
  case $r in A*) bin=$D/run/kds_server.base;; B*) bin=$D/run/kds_server.head;; esac
  ash_reader $r &
  log "rep $r start ($(sha256sum $bin | cut -c1-8)); loadavg $(cat /proc/loadavg)"
  python3 harness/run.py $CASE --reps 1 --rampup 45 --measure 210 --idle 90 --attempts 1 --templates mixed --binary $bin >> "$D/log/ab4b.run.log" 2>&1
  rc=$?
  d=$(ls -dt /home/ukjin/bench-runs/dpa/runs/*-smoke | head -1)
  echo "$r $d" >> "$D/log/ab4b.runs"
  log "rep $r exit $rc; run $d"
  wait
done
git -C $H checkout -q -- configs/KDS-0013.json
log "set 4b end"
