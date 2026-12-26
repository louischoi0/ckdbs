cd $HOME/bench-runs/g1797481023701
run(){ ./locked.sh measure $1 ./cellv.sh $1 $2-KDS-v3.7.0-$3 $PWD/kds_server-$4 auto $5 $6 $7; }
run A1-C1-A DBC01 JA A 120 600 30
run A2-C1-B DBC01 JI B 120 600 30
./locked.sh measure P2-C1-PG ./cellpg.sh P2-C1-PG 120 600 30
run A3-C1-B DBC01 JI B 120 600 30
run A4-C1-A DBC01 JA A 120 600 30
run B1-C2-A DBC02 JA A 120 600 30
run B2-C2-B DBC02 JI B 120 600 30
run B3-C2-B DBC02 JI B 120 600 30
run B4-C2-A DBC02 JA A 120 600 30
