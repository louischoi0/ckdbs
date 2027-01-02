#!/bin/bash
# h41_batch.sh SECONDS ROWS OUTPREFIX SEED... : up to 4 seeds at a time, under one build lock
cd "$(dirname "$0")"
S=$1; N=$2; O=$HOME/bench-runs/audit-002/41-differential/$3; shift 3
printf '%s\n' "$@" | xargs -P 4 -I{} sh -c "timeout $((S+150)) python3 h41_diff.py {} $S $N > $O-{}.out 2>&1"
