cd $HOME/bench-runs/g1797383496312
run(){ ./locked.sh measure $1 ./cellv.sh $1 $2-KDS-v3.7.0-$3 $PWD/kds_server-$4 auto $5 $6 $7; }
until grep -q 'build G-build.*rc=' lockwait.txt; do sleep 5; done
grep -q 'build G-build.*rc=0' lockwait.txt || exit 1
for i in "1 JA A" "2 JI G" "3 JI G" "4 JA A"; do set -- $i; run M$1-C4-$3 DBC04 $2 $3 30 60 15; done
run N1-C1-G DBC01 JI G 120 600 30
run N2-C1-G DBC01 JI G 120 600 30
