#!/bin/sh
# E1: arm C = arm B's source with the forms switched off by default (a spike, never committed). Under the build lock.
# A fresh configure: a copied build tree builds B's source (CMAKE_HOME_DIRECTORY), which the first attempt did.
R=$HOME/bench-runs/tmpl-ab-001-close
echo "e1 build got $(date -u +%s)" >> $R/times.log
cd $R/src-C
grep -q "template_forms_kept_ = false;  // E1 spike" include/kds/server/command_dispatcher.hpp || exit 3
rm -rf build-release
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_SIM=OFF -DKDS_WAL_SEGMENT_POOL=ON > $R/build-C.log 2>&1
cmake --build build-release --target kds_server -j16 >> $R/build-C.log 2>&1
echo "build-C exit $? $(date -u +%s)" >> $R/times.log
cp $(find build-release -name kds_server -type f | head -1) $R/bin/kds_server_C
sha256sum $R/bin/kds_server_A $R/bin/kds_server_B $R/bin/kds_server_C > $R/bin/sha256.txt
