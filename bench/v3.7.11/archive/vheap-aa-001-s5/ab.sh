cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-vheap-aa-001
B=~/bench-runs/vheap-aa-001/s5; A=bench/v3.7.11/archive/vheap-aa-001-s5
rm -rf $B/ab; mkdir $B/ab
for i in 1 2 3 4; do
  order="new old"; [ $((i%2)) = 0 ] && order="old new"
  for w in $order; do
    bin=$B/kds_server; [ $w = old ] && bin=~/bench-runs/vheap-aa-001/s4/kds_server_r2
    sleep 15
    echo "## pair $i $w"
    python3 $A/plateau.py --server $bin --dir $B/ab/$i$w --cells random-3072,random-200
    rm -rf $B/ab/$i$w
  done
done > $A/ab.txt 2>&1
