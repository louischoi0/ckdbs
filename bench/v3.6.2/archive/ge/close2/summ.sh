#!/bin/bash
# summ.sh: every table of GE's second close results file, from this archive, into summary.md.
# Run from anywhere: bash bench/v3.6.2/archive/ge/close2/summ.sh
# The cells ran GC's cell (its sampler), so GC's summarisers read them.
set -eu
cd "$(dirname "$0")"
GE=..; GC=../../../../v3.5.3/archive/gc
ORDER="c4-t32-a1 c4-t32-b1 c4-t32-b2 c4-t32-a2 c4-t32-a3 c4-t32-b3 c4-t32-b4 c4-t32-a4 c1-t32-a1 c1-t32-b1
       c4-t32-a5 c4-t32-b5 c4-t32-b6 c4-t32-a6 c4-t32-a7 c4-t32-b7 c4-t32-b8 c4-t32-a8 c1-t32-b2 c1-t32-a2"
ALL=""; for c in $ORDER; do [ -f "$c/out.json" ] && ALL="$ALL $c"; done
kst() {  # a file's lines, their leading UTC time of day set to KST
  cut -d'{' -f1 "$1" | awk '{ split($1, t, ":"); printf "%02d:%s:%s (KST)", (t[1] + 9) % 24, t[2], t[3]; $1 = ""; print }'
}
python3 -I $GC/gcsumm.py $ALL --json cells.json > gcsumm.md
{
  echo "# GE's second close A/B: the tables, as summ.sh printed them from this archive"
  echo; echo "## The cells, in the order they ran (gcab.py; A is 5168f2ee3, B' is a20f3c1cc)"; echo
  python3 -I $GC/gcab.py $ALL
  echo; echo "## The pairs and H9 (pairs2.py)"; echo
  python3 -I pairs2.py . cells.json
  echo; echo "## The flush wait-out beside the CPU (covar.py; written after the cells were read)"; echo
  python3 -I covar.py cells.json
  echo; echo "## The spans and the device's syncs (gcsumm.py)"; echo
  cat gcsumm.md
  echo; echo "## Waits (gcwaits.py; the window in s, the exact figures in µs an operation)"; echo
  python3 -I $GC/gcwaits.py $ALL
  echo; echo "## The device's own counters over each cell's window (devsumm.py)"; echo
  python3 -I $GE/devsumm.py $(for c in $ALL; do echo "cell:$c:$c.dev.jsonl"; done)
  echo; echo "## The device's state by the lone syncer, 6 s a line (probe.txt)"; echo
  echo '```'; kst probe.txt; echo '```'
  echo; echo "## The launcher's own record (progress)"; echo
  echo '```'; kst progress; echo '```'
  echo; echo "## The 60 s watchdog's record (watchdog)"; echo
  echo '```'; kst watchdog; echo '```'
  echo; echo "## The host at each cell's start and end (host.txt, as the cell wrote it: UTC)"; echo
  echo '```'; for c in $ALL; do echo "$c: $(tr '\n' ' ' < "$c/host.txt")"; done; echo '```'
  echo; echo "## What each cell's server logged beside conflicts (serverlog.other, lines)"; echo
  echo '```'; for c in $ALL; do echo "$c: $(wc -l < "$c/serverlog.other") lines"; done; echo '```'
} > summary.md
rm -f gcsumm.md
wc -l summary.md
