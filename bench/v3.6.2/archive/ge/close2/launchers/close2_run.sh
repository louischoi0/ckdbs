#!/bin/bash
# GE-S6's second A/B, on the operator's word of 2026-12-02 (option (a)):
# A = the commit GE opened from (5168f2ee3, bin-open), B' = GE's closing
# server (a20f3c1cc, bin-s6: GE-S1's counter with `high_lsn_` beside `head_`).
# Scenario 5, group, 8 warehouses, 32 terminals, 10 s warm-up, 30 s mix:
# eight pairs at 4 cores and two at 1, each pair's order the reverse of the
# one before it (A B, B A, ...). The order of the pairs: four at 4 cores, one
# at 1, four at 4 cores, one at 1 - so a cut takes the second 1-core pair
# first.
# Both arms run GC's cell (bench/v3.5.3/archive/gc/cell.sh), whose sampler asks
# only what both binaries answer.
# Before each cell the lone syncer's probe (GE-S3): under 33,000 syncs in 6 s
# the device is left idle 75 s and probed again, twice at most a cell, where
# the wait fits the cap.
# The budget: no pair is begun unless both its cells can begin by CAP seconds;
# what that cuts is said in progress. Run under `mlock measure`; a 60 s
# watchdog polls progress beside it.
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
GE=$REPO/bench/v3.6.2/archive/ge
CELL=$REPO/bench/v3.5.3/archive/gc/cell.sh
RUN=/home/ukjin/bench-runs/ge/close2
A=/home/ukjin/bench-runs/ge/bin-open
B=/home/ukjin/bench-runs/ge/bin-s6
CAP=${CAP:?the cap in seconds}
ONE=${ONE:-66}  # a cell with its probe, as GE-S6's first A/B ran them
mkdir -p "$RUN"; rm -f "$RUN/finished"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
el() { echo $(( $(date +%s) - t0 )); }
say "locked $(date +%s) (close2_run.sh, cap ${CAP}s)"
( while [ ! -f "$RUN/finished" ]; do
    for _ in $(seq 1 60); do [ -f "$RUN/finished" ] && exit 0; sleep 1; done
    age=$(( $(date +%s) - $(stat -c %Y "$RUN/progress") ))
    echo "$(date -u +%T) progress age ${age}s: $(tail -1 "$RUN/progress")" >> "$RUN/watchdog"
    [ "$age" -gt 240 ] && echo "$(date -u +%T) ORPHAN: no progress for ${age}s" >> "$RUN/watchdog"
  done ) > /dev/null 2>&1 &
wd=$!
probe() {
  for try in 1 2 3; do
    /home/ukjin/bench-runs/ge/bin/s3_probe.sh "$RUN/probe.txt"
    n=$(tail -1 "$RUN/probe.txt" | sed -E 's/.*syncer: ([0-9]+) syncs.*/\1/')
    say "probe before $1: $n syncs in 6 s"
    [ "$n" -ge 33000 ] && return 0
    [ "$try" = 3 ] && { say "probe before $1: the device is still slow after two waits; the cell runs and says so"; return 0; }
    [ $(( $(el) + 81 )) -gt "$CAP" ] && { say "probe before $1: slow, and no wait fits the cap; the cell runs and says so"; return 0; }
    say "probe before $1: slow; the device is left idle 75 s"
    sleep 75
  done
}
cell() {  # tag bin cores
  probe "$1"
  say "cell $1"
  rm -f "$RUN/$1.stop" "$RUN/$1.dev.jsonl"
  taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/$1.dev.jsonl" "$RUN/$1.stop" nvme0n1 &
  dp=$!
  bash "$CELL" "$RUN" "$1" "$2" "$3" 32 8 group 30 > "$RUN/$1.cell.log" 2>&1
  touch "$RUN/$1.stop"; wait "$dp" 2>/dev/null; rm -f "$RUN/$1.stop"
  say "cell $1 $(cat "$RUN/$1/rc" 2>/dev/null) $(cat "$RUN/$1/FAIL" 2>/dev/null)"
}
pair() {  # cores n first(a|b)
  local g=c$1-t32 n=$2
  if [ $(( $(el) + ONE )) -gt "$CAP" ]; then say "CUT pair $g $n: its second cell could not begin by the cap ($(el)s of ${CAP}s)"; return 0; fi
  if [ "$3" = a ]; then cell "$g-a$n" "$A" "$1"; cell "$g-b$n" "$B" "$1"
  else cell "$g-b$n" "$B" "$1"; cell "$g-a$n" "$A" "$1"; fi
}
pair 4 1 a; pair 4 2 b; pair 4 3 a; pair 4 4 b
pair 1 1 a
pair 4 5 a; pair 4 6 b; pair 4 7 a; pair 4 8 b
pair 1 2 b
/home/ukjin/bench-runs/ge/bin/s3_probe.sh "$RUN/probe.txt"
say "probe at the end: $(tail -1 "$RUN/probe.txt" | sed -E 's/.*syncer: ([0-9]+) syncs.*/\1/') syncs in 6 s"
say "done $(el)s"
touch "$RUN/finished"; kill "$wd" 2>/dev/null
exit 0
