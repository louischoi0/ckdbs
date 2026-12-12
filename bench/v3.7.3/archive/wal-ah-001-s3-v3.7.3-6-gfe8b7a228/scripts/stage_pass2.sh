#!/bin/bash
# The second C01 pair at the defaults, in the order opposite to the first (patch, then base). C02's second pair is cut: the run's time limit.
R=$HOME/bench-runs/g1797033636885
$R/cell.sh 90 DBC01-KDS-v3.7.0-JA B $R/kds_server-B DBC01-KDS-v3.7.0-JA A $R/kds_server-A
