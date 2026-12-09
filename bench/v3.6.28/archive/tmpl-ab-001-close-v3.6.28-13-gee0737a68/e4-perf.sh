#!/bin/bash
# E4's sidecar: for each E4 cell, wait 40 s (the 30 s ramp-up and 10 s), then sample the cell's server
# for 40 s inside the measured window: cycles on the P-cores, 999 Hz, with LBR call stacks.
# The server is found by its executable's path under this rig, never by name alone.
R=$HOME/bench-runs/tmpl-ab-001-close
seen=""
while [ ! -e $R/e4.done ]; do
  tag=$(grep -E ' E4-[^ ]+: run ' $R/progress.txt 2>/dev/null | tail -n1 | sed -E 's/^[0-9:]+ (E4-[^:]+): run.*/\1/')
  if [ -n "$tag" ] && [ "$tag" != "$seen" ]; then
    seen=$tag
    sleep 40
    pid=""
    for p in $(pgrep -f "$R/bin/kds_server_[ABC] --config"); do
      case "$(readlink /proc/$p/exe 2>/dev/null)" in $R/bin/kds_server_[ABC]) pid=$p ;; esac
    done
    if [ -z "$pid" ]; then echo "$(date -u +%H:%M:%S) $tag: no server pid" ; continue; fi
    echo "$(date -u +%H:%M:%S) $tag: perf record pid $pid exe $(readlink /proc/$pid/exe) start_unix $(date -u +%s.%N)"
    perf record --call-graph lbr -e cpu_core/cycles/ -F 999 -p $pid -o $R/runs/$tag/perf.data -- sleep 40 > $R/runs/$tag/perf-record.out 2>&1
    echo "$(date -u +%H:%M:%S) $tag: perf record exit $? end_unix $(date -u +%s.%N)"
  fi
  sleep 1
done
