#!/bin/bash
# summ.sh: every table of GE-S2's results file, from this archive, into summary.md.
# Run from anywhere: bash bench/v3.6.2/archive/ge/s2/summ.sh
set -eu
cd "$(dirname "$0")"
GE=..; GC=../../../../v3.5.3/archive/gc
MAIN="c4-t32-a c4-t32-b x/c4-t32-c dev/c4-t32-d c4-t32-floor logalone/c4-t32-logalone c8-t32-a c8-t32-b c8-t32-floor logalone/c8-t32-logalone c1-t32-a c1-t32-b c1-t32-wcpu c1-t32-floor logalone/c1-t32-logalone c4-t8-a"
{
  echo "# GE-S2: the tables, as summ.sh printed them from this archive"
  echo; echo "## gesumm.py"; echo
  python3 -I $GE/gesumm.py $MAIN
  echo; echo "## classes.py"; echo
  python3 -I classes.py $MAIN
  echo; echo "## Rolls and the longest syncs, second by second (rollsync.py)"; echo
  python3 -I rollsync.py $MAIN
  echo; echo "## H3's arithmetic (s0/ge-s0-h3.py; times in µs)"; echo
  python3 -I $GE/s0/ge-s0-h3.py $MAIN
  echo; echo "## Waits (last run) (gcwaits.py; the window in s, the exact figures in µs an operation)"; echo
  python3 -I $GC/gcwaits.py $MAIN
  echo; echo "## syncbench: the first pass (H4, H5)"; echo
  python3 -I microsumm.py micro/shared.jsonl
  echo; echo "## syncbench: the pass of x/ (the lone syncer for 20 s, then the four phases)"; echo
  python3 -I microsumm.py x/micro/one.jsonl x/micro/h4.jsonl
  echo; echo "## syncbench: the pass of dev/ (the four phases, the device's counters beside them)"; echo
  python3 -I microsumm.py dev/micro/h4.jsonl
  echo; echo "## syncbench: a segment body built beside the lone syncer (body/)"; echo
  python3 -I microsumm.py body/body.jsonl body/paced.jsonl
  echo; echo "## The device's own counters (devsumm.py)"; echo
  python3 -I $GE/devsumm.py whole:idle:dev/idle.dev.jsonl phases:dev/micro/h4.jsonl:dev/micro-h4.dev.jsonl \
    cell:dev/c4-t32-d:dev/c4-t32-d.dev.jsonl \
    cell:logalone/c4-t32-logalone:logalone/c4-t32-logalone.dev.jsonl cell:logalone/c8-t32-logalone:logalone/c8-t32-logalone.dev.jsonl \
    cell:logalone/c1-t32-logalone:logalone/c1-t32-logalone.dev.jsonl \
    phases:body/body.jsonl:body/body.dev.jsonl phases:body/paced.jsonl:body/paced.dev.jsonl
  echo; echo "## gcsumm.py (GC's tables over the same cells; units in the headings)"; echo
  python3 -I $GC/gcsumm.py $MAIN
} > summary.md
wc -l summary.md
