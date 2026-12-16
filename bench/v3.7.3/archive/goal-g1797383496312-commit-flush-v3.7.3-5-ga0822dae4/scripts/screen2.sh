#!/bin/bash
R=$HOME/bench-runs/g1797383496312; D=$R/iomix; mkdir -p $D
run(){ S=$1; shift; a=$(cat /sys/block/nvme0n1/stat); echo -n "$(date +%H:%M:%S) "; taskset -c 0-7 $R/tools/iomix $D $S "$@"; b=$(cat /sys/block/nvme0n1/stat); python3 -c "
a='''$a'''.split();b='''$b'''.split();d=[int(y)-int(x) for x,y in zip(a,b)];print('      dev MB/s %.0f w/s %.0f ms/w %.1f flush/s %.0f ms/f %.2f'%(d[6]*512/$S.e6,d[4]/$S,d[7]/max(1,d[4]),d[15]/$S,d[16]/max(1,d[15])))"; sleep 10; }
run 100 fds ds 6600 128 2500 60
run 100 fds ds 6600 128 0 90
run 100 fds ds 3300 128 0 30
