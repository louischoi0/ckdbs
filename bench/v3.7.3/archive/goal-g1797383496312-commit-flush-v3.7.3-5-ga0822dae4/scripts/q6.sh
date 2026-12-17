until grep -q '^L3' cells.txt; do sleep 3; done
run(){ ./locked.sh measure $1 ./cellv.sh $1 DBC01-KDS-v3.7.0-$2 $PWD/kds_server-$3 auto 60 150 20; }
run v6-1-JH JH F; run v6-2-JA JA A; run v6-3-JH JH F
