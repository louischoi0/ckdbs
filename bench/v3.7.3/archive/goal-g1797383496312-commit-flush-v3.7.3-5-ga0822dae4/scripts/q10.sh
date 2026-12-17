cd $HOME/bench-runs/g1797383496312
until grep -q 'measure P4' lockwait.txt; do sleep 1; done
./locked.sh measure L5-C1-PG ./cellpg.sh L5-C1-PG 120 300 30
