set -e
W=~/bench-runs/type-ab-001/s4; S=bench/v3.7.8/archive/type-ab-001-s4
date -u '+%F %T UTC measurement began (lock held)'
arms=; for i in 1 2 3 4 5 6 7 8; do arms="$arms --arm A$i=$W/bin/A$i --arm B$i=$W/bin/B$i"; done
python3 $S/r8_ab.py $arms --sample A1 --sample B1 --rounds 2 --seconds 1.2 --work $W/ab --wal /tmp/type-ab-s4-wal --out $W/r8.json
date -u '+%F %T UTC r8 ended'
python3 $S/h4_rate.py --binary $W/bin/kds_server_b --work $W/h4 --wal /tmp/type-ab-s4-h4 --reps 3 --rows 400000,1600000 --out $W/h4-tmpfs.json
date -u '+%F %T UTC h4 tmpfs ended'
python3 $S/h4_rate.py --binary $W/bin/kds_server_b --work $W/h4 --wal $W/h4wal --reps 3 --rows 400000 --out $W/h4-nvme.json
date -u '+%F %T UTC measurement ended'
