#!/bin/bash
# PLAN-AB-001's close: one build's server linked under several code layouts.
#   layouts.sh <build dir> <out prefix> <layouts>
# The same objects in a random order (seeded by the layout's number), behind a
# pad of 16 to 4096 bytes of text, so every function moves and none changes.
set -e
build=$1; out=$2; n=$3; tmp=$(dirname "$out")/pad; mkdir -p "$tmp"
for i in $(seq 1 "$n"); do
    pad=$((($(echo "$i" | cksum | cut -d' ' -f1) % 256 + 1) * 16))
    echo ".text; .globl kds_pad; kds_pad: .fill $pad, 1, 0xcc; .section .note.GNU-stack,\"\",@progbits" > "$tmp/p$i.s"
    cc -c "$tmp/p$i.s" -o "$tmp/p$i.o"
    mapfile -t objects < <(find "$build/CMakeFiles/kds.dir" -name '*.o' | sort |
        shuf --random-source=<(yes "$i"))
    c++ -O3 -DNDEBUG "$tmp/p$i.o" "$build/CMakeFiles/kds_server.dir/src/server/main.cpp.o" \
        "${objects[@]}" -o "$out$i" -lssl -lcrypto
done
