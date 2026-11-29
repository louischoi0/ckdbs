#!/bin/bash
# archive.sh <archive dir>: copy the run's raw summaries, never data files
A=$1; S=$HOME/bench-runs/eu-close2
mkdir -p $A/runs $A/driver
for d in $S/runs/*; do
  n=$(basename $d); mkdir -p $A/runs/$n
  for f in out.json stats.txt host.txt kds.conf rc stderr; do [ -f $d/$f ] && cp $d/$f $A/runs/$n/; done
done
cp $S/drv/*.py $S/drv/*.sh $A/driver/
cp $S/analysis-*.md $S/bin.sha256 $S/status $A/
for c in bs1c1 bs1c4; do
  BASE=old TEST=new python3 $S/drv/shapes.py $S/runs $c 50 20 > $A/shapes-old-new-$c.txt
  BASE=oldr TEST=new python3 $S/drv/shapes.py $S/runs $c 50 20 > $A/shapes-oldr-new-$c.txt
done
python3 $S/drv/pershape.py $S/runs > $A/range-and-scan.txt
du -sh $A
