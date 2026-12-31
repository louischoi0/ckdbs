# the probe with every CPU of the cell kept from idling by a SCHED_IDLE spinner, and without, by turns
P=""; spin() { for c in 0 1 2 3 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23; do taskset -c $c chrt -i 0 sh -c 'while :; do :; done' & P="$P $!"; done; }
calm() { kill $P; wait $P 2>/dev/null; P=""; }
for r in 1 2 3; do echo "-- idle CPUs"; python3 probe.py advisory row; spin; echo "-- CPUs kept awake"; python3 probe.py advisory row; calm; done
