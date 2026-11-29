#!/bin/bash
B=$HOME/bench-runs/eu-close
while [ ! -f $B/all.done ]; do sleep 5; done
$B/drv/pgcell.sh pg_s5 s5 --set warehouses=2 --set terminals=4 --set seconds=30
$B/drv/pgcell.sh pg_s1 s1 --set bars=10080
touch $B/pg.done
