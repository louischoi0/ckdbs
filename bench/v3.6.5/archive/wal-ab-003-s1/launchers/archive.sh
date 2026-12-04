#!/bin/bash
# archive.sh: copy WAL-AB-003's run directories into the tree, every .jsonl gzipped.
#   ~/bench-runs/wal-ab-003/s0/h1     -> bench/v3.6.5/archive/wal-ab-003-s0/h1
#   ~/bench-runs/wal-ab-003/s1/run    -> bench/v3.6.5/archive/wal-ab-003-s1/run1 (L1000 read; L100 void)
#   ~/bench-runs/wal-ab-003/s1/run2   -> bench/v3.6.5/archive/wal-ab-003-s1/run2 (L100 read)
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
A=$(cd "$HERE/../.." && pwd)
one() {
  rm -rf "$2"; mkdir -p "$(dirname "$2")"; cp -r "$1" "$2"
  find "$2" -name '*.jsonl' -exec gzip -9 {} +
  rm -f "$2"/*/server.pid
}
one "$HOME/bench-runs/wal-ab-003/s0/h1" "$A/wal-ab-003-s0/h1"
one "$HOME/bench-runs/wal-ab-003/s1/run" "$A/wal-ab-003-s1/run1"
one "$HOME/bench-runs/wal-ab-003/s1/run2" "$A/wal-ab-003-s1/run2"
du -sh "$A/wal-ab-003-s0" "$A/wal-ab-003-s1"
