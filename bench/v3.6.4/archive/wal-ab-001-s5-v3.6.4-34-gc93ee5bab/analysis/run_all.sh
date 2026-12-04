#!/bin/bash
# Runs every S5 analysis script in order; the tables go to ./tables/ beside this file and what each prints to tables/printed.txt.
cd "$(dirname "$0")"
{
  for s in t1_rate.py t2_waitout.py t3_cold.py t4_kswapd.py t5_taken.py t6_q6.py t7_readsperwrite.py t8_side3.py t9_depth_at_pool.py explore_inodes.py explore2.py; do
    echo "=================== $s"
    python3 -I $s
  done
  echo "=================== cgroup_read.sh"
  bash cgroup_read.sh
} > tables/printed.txt 2>&1
echo done
