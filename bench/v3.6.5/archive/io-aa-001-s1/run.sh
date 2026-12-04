#!/bin/bash
# IO-AA-001-S1 run: fill a 40 GiB file, rest 90 s, gate on the lone-syncer
# probe (DEV-GATED: >= 90 % of 81,480 syncs / 6 s), then the grid:
# 3 reps x depths {1,4,8,16,32} x {buffered,direct} x {threads,ring}, 4 s a
# cell, the backend order reversed on odd reps. Pinned to CPUs 0-7.
set -u
D=/home/ukjin/bench-runs/io-aa-001/s1
OUT=$D/out; mkdir -p "$OUT"
BIN=$D/s1_spike; F=$D/data.dat
P=$OUT/progress.txt
log() { echo "$(date -u '+%H:%M:%S') $*" | tee -a "$P"; }
sha256sum "$BIN" > "$OUT/binary-sha256.txt"
df -T "$D" > "$OUT/df.txt"; uname -r > "$OUT/kernel.txt"; grep MemTotal /proc/meminfo >> "$OUT/kernel.txt"
if [ ! -f "$F" ] || [ "$(stat -c %s "$F")" -ne $((40*1024*1024*1024)) ]; then
  log "fill start"; t0=$(date +%s)
  taskset -c 0-7 "$BIN" fill "$F" 40 >> "$OUT/fill.txt" || { log "fill failed"; exit 1; }
  log "fill done in $(( $(date +%s) - t0 )) s"
fi
log "rest 90 s"; sleep 90
ok=0
for try in 1 2 3 4 5; do
  /home/ukjin/bench-runs/gf/bin/s1_probe.sh "$OUT/gate.txt"
  n=$(tail -1 "$OUT/gate.txt" | sed -n 's/.*lone syncer: \([0-9]*\) syncs.*/\1/p')
  log "gate try $try: ${n:-?} syncs / 6 s (bar 73332)"
  if [ -n "$n" ] && [ "$n" -ge 73332 ]; then ok=1; break; fi
  sleep 30
done
[ $ok = 1 ] || { log "gate not met"; exit 3; }
cell=0
for rep in 0 1 2; do
  if [ $((rep % 2)) = 0 ]; then order="threads ring"; else order="ring threads"; fi
  for depth in 1 4 8 16 32; do
    for mode in buffered direct; do
      for b in $order; do
        cell=$((cell+1))
        { echo "cell=$cell rep=$rep $b $mode qd=$depth $(date -u '+%H:%M:%S') load=$(cat /proc/loadavg)";
          pgrep -a -f "cc1plus|cmake --build|ctest" | head -5; } >> "$OUT/host-load.txt"
        r=$(taskset -c 0-7 "$BIN" run "$F" $b $mode $depth 4 $((1000+depth)) nvme0n1)
        echo "{\"rep\":$rep,${r#\{}" >> "$OUT/cells.jsonl"
        log "cell $cell/60 rep=$rep $b $mode qd=$depth"
      done
    done
  done
done
log "done"
