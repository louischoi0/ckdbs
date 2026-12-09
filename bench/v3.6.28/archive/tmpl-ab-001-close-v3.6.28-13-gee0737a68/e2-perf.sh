#!/bin/bash
# E2's sidecar: for each E2 cell run-e1.py announces in progress.txt, wait 35 s (the 30 s ramp-up and 5 s),
# then count the cell's server process for 50 s with perf stat (counting mode, no sampling).
# The server is found by its executable's path under this rig, never by name alone.
R=$HOME/bench-runs/tmpl-ab-001-close
EV=cpu_core/instructions/,cpu_core/cycles/,cpu_core/cache-misses/,cpu_core/dTLB-load-misses/,cpu_core/mem_load_retired.l2_miss/,cpu_core/mem_load_retired.l3_miss/
seen=""
while [ ! -e $R/e2.done ]; do
  tag=$(grep -E ' E2-[^ ]+: run ' $R/progress.txt 2>/dev/null | tail -n1 | sed -E 's/^[0-9:]+ (E2-[^:]+): run.*/\1/')
  if [ -n "$tag" ] && [ "$tag" != "$seen" ]; then
    seen=$tag
    sleep 35
    pid=""
    for p in $(pgrep -f "$R/bin/kds_server_[ABC] --config"); do
      case "$(readlink /proc/$p/exe 2>/dev/null)" in $R/bin/kds_server_[ABC]) pid=$p ;; esac
    done
    if [ -z "$pid" ]; then echo "$(date -u +%H:%M:%S) $tag: no server pid" ; continue; fi
    echo "$(date -u +%H:%M:%S) $tag: perf stat pid $pid exe $(readlink /proc/$pid/exe) start_unix $(date -u +%s.%N)"
    perf stat -e $EV -p $pid -o $R/runs/$tag/perfstat.txt -- sleep 50
    echo "$(date -u +%H:%M:%S) $tag: perf stat exit $? end_unix $(date -u +%s.%N)"
  fi
  sleep 1
done
