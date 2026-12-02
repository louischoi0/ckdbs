#!/bin/bash
# summ.sh: every table of GE's close results file, from this archive, into summary.md.
# Run from anywhere: bash bench/v3.6.2/archive/ge/close/summ.sh
# The cells ran GC's cell (its sampler), so GC's summarisers read them.
set -eu
cd "$(dirname "$0")"
GE=..; GC=../../../../v3.5.3/archive/gc
ALL=""; for c in c4-t32-a1 c4-t32-b1 c1-t32-a1 c1-t32-b1 c4-t32-b2 c4-t32-a2 c1-t32-b2 c1-t32-a2 c4-t32-a3p c4-t32-b3p c4-t32-b4 c4-t32-a4 c4-t32-a5 c4-t32-b5; do [ -f "$c/out.json" ] && ALL="$ALL $c"; done
kst() {  # a file's lines, their leading UTC time of day set to KST
  cut -d'{' -f1 "$1" | awk '{ split($1, t, ":"); printf "%02d:%s:%s (KST)", (t[1] + 9) % 24, t[2], t[3]; $1 = ""; print }'
}
{
  echo "# GE's close: the tables, as summ.sh printed them from this archive"
  echo; echo "## The cells, in the order they ran (gcab.py; A is 5168f2ee3, B is 3ddad5856)"; echo
  python3 -I $GC/gcab.py $ALL
  echo; echo "## The pairs, H8 and H8a (pairs.py)"; echo
  python3 -I pairs.py .
  echo; echo "## The spans and the device's syncs (gcsumm.py)"; echo
  python3 -I $GC/gcsumm.py $ALL
  echo; echo "## Waits (gcwaits.py; the window in s, the exact figures in µs an operation)"; echo
  python3 -I $GC/gcwaits.py $ALL
  echo; echo "## The profiled pair: self time by symbol, A against B (perfdiff.py; perf.self.txt lists a symbol at 0.3 % of the samples or over)"; echo
  python3 -I perfdiff.py c4-t32-a3p c4-t32-b3p
  echo; echo "## The device's own counters over each cell's window (devsumm.py)"; echo
  python3 -I $GE/devsumm.py $(for c in $ALL; do echo "cell:$c:$c.dev.jsonl"; done)
  echo; echo "## The device's state by the lone syncer, 6 s a line (probe.txt)"; echo
  echo '```'; kst probe.txt; echo '```'
  echo; echo "## The launcher's own record (progress; a launcher's 'rc=' is the status of the date it printed, always 0 - a cell's own rc is its line's)"; echo
  echo '```'; kst progress; echo '```'
  echo; echo "## The host at each cell's start and end (host.txt, as the cell wrote it: UTC)"; echo
  echo '```'; for c in $ALL; do echo "$c: $(tr '\n' ' ' < "$c/host.txt")"; done; echo '```'
  echo; echo "## What each cell's server logged beside conflicts (serverlog.other, lines)"; echo
  echo '```'; for c in $ALL; do echo "$c: $(wc -l < "$c/serverlog.other") lines"; done; echo '```'
} > summary.md
wc -l summary.md
