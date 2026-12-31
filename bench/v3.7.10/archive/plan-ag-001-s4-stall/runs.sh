M=/home/ukjin/workspaces/orchestration/bin/mlock
for a in "2 HEAP 3000 60 4" "3 BTREE 20000 90 4" "4 HEAP 20000 90 4" "5 BTREE 3000 40 1" "6 HEAP 300 40 2" "7 BTREE 300 40 2"; do
 $M build -- python3 diff.py ../build/kds_server $a 2>&1 | cut -c1-500 | tail -12
done
