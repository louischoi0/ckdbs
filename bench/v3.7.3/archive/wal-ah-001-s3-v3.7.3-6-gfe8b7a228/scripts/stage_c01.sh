#!/bin/bash
# S3 part 1: C01, three cells - the patch at a threshold that asks, the base binary, the patch at its defaults.
R=$HOME/bench-runs/g1797033636885
$R/cell.sh 90 DBC01-KDS-v3.7.0-JB C $R/kds_server-B DBC01-KDS-v3.7.0-JA A $R/kds_server-A DBC01-KDS-v3.7.0-JA B $R/kds_server-B
