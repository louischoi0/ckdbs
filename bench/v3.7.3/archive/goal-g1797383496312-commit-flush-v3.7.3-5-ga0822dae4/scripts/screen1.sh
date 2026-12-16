#!/bin/bash
R=$HOME/bench-runs/g1797383496312; D=$R/iomix; mkdir -p $D
run(){ a=$(cat /sys/block/nvme0n1/stat); echo -n "$(date +%H:%M:%S) "; taskset -c 0-7 $R/tools/iomix $D 70 "$@"; b=$(cat /sys/block/nvme0n1/stat); python3 -c "
a='''$a'''.split();b='''$b'''.split();d=[int(y)-int(x) for x,y in zip(a,b)];print('      dev MB/s %.0f w/s %.0f ms/w %.1f flush/s %.0f ms/f %.2f'%(d[6]*512/70e6,d[4]/70,d[7]/max(1,d[4]),d[15]/70,d[16]/max(1,d[15])))"; sleep 5; }
taskset -c 0 $R/tools/iomix $D 1 fds none 0 1 >/dev/null; sleep 20
run fds ds 3300 128 5000 30
run fds none 0 128 0 30
run fds ds 3300 128 0 30
run fds wb 3300 128 5000 30
run fds ds 3300 128 5000 30
run fua ds 3300 128 5000 30
run fds rw 3300 8 5000 30
