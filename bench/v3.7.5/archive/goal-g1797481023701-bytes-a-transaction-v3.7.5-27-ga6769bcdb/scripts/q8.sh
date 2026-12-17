cd $HOME/bench-runs/g1797481023701
run(){ ./locked.sh measure $1 ./cellv.sh $1 $2-KDS-v3.7.0-$3 $PWD/kds_server-$4 $8 $5 $6 $7; }
until grep -q "measure A6-C1-A" lockwait.txt; do sleep 1; done
run A7-C1-A DBC01 JA A 120 600 30 auto
run R1-C1-BN DBC01 JI B 120 600 30 never
run A8-C1-B DBC01 JI B 120 600 30 auto
