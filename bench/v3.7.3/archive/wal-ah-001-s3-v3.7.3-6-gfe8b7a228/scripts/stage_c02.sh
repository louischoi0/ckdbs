#!/bin/bash
# S3 part 2: C02, three cells in another arm order - the patch at its defaults, the base binary, the patch at a threshold that asks.
R=$HOME/bench-runs/g1797033636885
$R/cell.sh 90 DBC02-KDS-v3.7.0-JA B $R/kds_server-B DBC02-KDS-v3.7.0-JA A $R/kds_server-A DBC02-KDS-v3.7.0-JB C $R/kds_server-B
