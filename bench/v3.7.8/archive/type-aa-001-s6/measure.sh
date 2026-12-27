set -e
W=~/bench-runs/type-aa-001/s6; S=bench/v3.7.8/archive/type-aa-001-s6
date -u '+%F %T UTC measurement began (lock held)'
arms=; for i in 1 2 3 4 5 6 7 8; do arms="$arms --arm A$i=$W/bin/A$i --arm B$i=$W/bin/B$i"; done
python3 $S/r9_ab.py $arms --sample A1 --sample B1 --rounds 2 --seconds 1.2 --work $W/ab --wal /tmp/type-aa-s6-wal --out $W/close_ab.json
date -u '+%F %T UTC measurement ended'
