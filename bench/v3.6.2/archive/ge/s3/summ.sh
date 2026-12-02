#!/bin/bash
# summ.sh: every table of GE-S3's results file, from this archive, into summary.md.
# Run from anywhere: bash bench/v3.6.2/archive/ge/s3/summ.sh
# The second pass's cells are this directory's; the first pass's (void as an A/B) are pass1/'s.
set -eu
cd "$(dirname "$0")"
GE=..; S2=../s2; GC=../../../../v3.5.3/archive/gc
C4="c4-t32-a1 c4-t32-b1 c4-t32-a2 c4-t32-b2"; C8="c8-t32-a1 c8-t32-b1 c8-t32-b2 c8-t32-a2"; C1="c1-t32-a1 c1-t32-b1 c1-t32-b2 c1-t32-a2"
MAIN="$C4 $C8 $C1"
P1="c4-t32-a1 c4-t32-b1 c4-t32-b2 c4-t32-a2 c8-t32-a1"
kst() {  # a probe file's lines, their leading UTC time of day set to KST
  cut -d'{' -f1 "$1" | awk '{ split($1, t, ":"); printf "%02d:%s:%s (KST)", (t[1] + 9) % 24, t[2], t[3]; $1 = ""; print }'
}
{
  echo "# GE-S3: the tables, as summ.sh printed them from this archive"
  echo; echo "## ab.py, the second pass (A is GE-S1's binary, B the arm; the order the cells ran in, then the runs of other passes)"; echo
  python3 -I ab.py $S2 c4-t32=A:c4-t32-a1,B:c4-t32-b1,A:c4-t32-a2,B:c4-t32-b2,a:pass1/c4-t32-a1,x:pass1/c4-t32-a2 \
    c8-t32=A:c8-t32-a1,B:c8-t32-b1,B:c8-t32-b2,A:c8-t32-a2,x:pass1/c8-t32-a1 c1-t32=A:c1-t32-a1,B:c1-t32-b1,B:c1-t32-b2,A:c1-t32-a2
  echo; echo "## ab.py, the first pass (void as an A/B: its arm zeroed a pool before each of its cells)"; echo
  python3 -I ab.py $S2 c4-t32=A:pass1/c4-t32-a1,B:pass1/c4-t32-b1,B:pass1/c4-t32-b2,A:pass1/c4-t32-a2 c8-t32=A:pass1/c8-t32-a1 | sed 's/^### /### First pass: /'
  echo; echo "## One core (onecore.py)"; echo
  python3 -I onecore.py $C1
  echo; echo "## gesumm.py"; echo
  python3 -I $GE/gesumm.py $MAIN
  echo; echo "## classes.py"; echo
  python3 -I $S2/classes.py $MAIN
  echo; echo "## Rolls and the longest syncs, second by second (rollsync.py)"; echo
  python3 -I $S2/rollsync.py $MAIN
  echo; echo "## Waits (last run) (gcwaits.py; the window in s, the exact figures in µs an operation)"; echo
  python3 -I $GC/gcwaits.py $MAIN
  echo; echo "## The device's own counters (devsumm.py)"; echo
  python3 -I $GE/devsumm.py $(for c in $MAIN; do echo "cell:$c:$c.dev.jsonl"; done)
  echo; echo "## The first pass: the device's own counters (devsumm.py over pass1/)"; echo
  (cd pass1 && python3 -I ../$GE/devsumm.py $(for c in $P1; do echo "cell:$c:$c.dev.jsonl"; done))
  echo; echo "## The device's state by the lone syncer, 6 s a line (pass1/probe.txt, then probe.txt)"; echo
  echo '```'; kst pass1/probe.txt; kst probe.txt; echo '```'
} > summary.md
wc -l summary.md
