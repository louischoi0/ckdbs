cd $HOME/bench-runs/g1797383496312
run(){ ./locked.sh measure $1 ./cellv.sh $1 $2-KDS-v3.7.0-$3 $PWD/kds_server-$4 auto $5 $6 $7; }
until grep -q 'measure N2' lockwait.txt; do sleep 2; done
run N3-C1-A DBC01 JA A 120 600 30
run P1-C2-A DBC02 JA A 120 300 30
run P2-C2-G DBC02 JI G 120 300 30
run P3-C2-G DBC02 JI G 120 300 30
run P4-C2-A DBC02 JA A 120 300 30
./locked.sh measure L5-C1-PG ./cellpg.sh L5-C1-PG 120 600 30
