S=~/bench-runs/vheap-aa-001/s6
bash $S/run.sh server-E oltpc oltpc-3 --rounds 10 --rest 10 --scenarios C02 > $S/oltpc-3.log 2>&1
bash $S/run.sh server-E updates updates-5 --rounds 4 --period > $S/updates-5.log 2>&1
echo GATE-END >> $S/updates-5.log
