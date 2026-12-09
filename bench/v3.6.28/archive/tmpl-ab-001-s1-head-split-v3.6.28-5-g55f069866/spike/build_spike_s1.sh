#!/bin/bash
# TMPL-AB-001-S1: the spike copy with the head's bind and CHECK split, Release, kds_server only.
R=$HOME/bench-runs/tmpl-ab-001
date -u '+%s start' > $R/build-spike-s1.time
cmake --build $R/src-spike/build-release --target kds_server -j10 > $R/build-spike-s1.log 2>&1
echo "exit $?" >> $R/build-spike-s1.log
date -u '+%s end' >> $R/build-spike-s1.time
cp $R/src-spike/build-release/kds_server $R/bin-copy/kds_server_spike_s1
sha256sum $R/bin-copy/kds_server_spike_s1 > $R/bin-copy/bin-s1.sha256
