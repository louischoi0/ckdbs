run(){ ./locked.sh measure $1 ./cellv.sh $1 $2 $PWD/kds_server-A auto 120 600 30; }
run L1-C1-JA DBC01-KDS-v3.7.0-JA
run L2-C1-JC DBC01-KDS-v3.7.0-JC
run L3-C1-JC DBC01-KDS-v3.7.0-JC
run L4-C1-JA DBC01-KDS-v3.7.0-JA
./locked.sh measure L5-C1-PG ./cellpg.sh L5-C1-PG 120 600 30
run L6-C2-JA DBC02-KDS-v3.7.0-JA
run L7-C2-JC DBC02-KDS-v3.7.0-JC
run L8-C2-JC DBC02-KDS-v3.7.0-JC
run L9-C2-JA DBC02-KDS-v3.7.0-JA
