#!/bin/bash
R=$HOME/bench-runs/g1796882317000
bash $R/build_debug.sh
cp $R/suite.log $R/suite-run1.log 2>/dev/null
bash $R/suite.sh
grep -E "StripedLatch|FrameTableStripe" $R/suite.log | grep -E "Passed|Failed" | cut -c1-200
