#!/bin/bash
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r3
cd $W/build
ctest -j4 --output-on-failure -R 'FrameTableRace|PinProtocol|ContentionCounters|FreeMapRace|DevicePageStore|Eviction|PageLatch|Writeback|WriteBack|Checkpoint' 2>&1 | tail -25
echo "FOCUS rc=${PIPESTATUS[0]} $(date -u +%H:%M:%S)"
