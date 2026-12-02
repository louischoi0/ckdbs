#!/bin/bash
# Builds base (142f66a87) and close (fad71348d) Release from git archive trees, same flags.
set -eu
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-fz; R=$HOME/bench-runs/fz/ab
for arm in base:142f66a87 close:fad71348d; do
  n=${arm%%:*}; c=${arm##*:}
  mkdir -p $R/src-$n $R/bin-$n
  git -C $W archive $c | tar -x -C $R/src-$n
  cmake -S $R/src-$n -B $R/build-$n -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_TESTS=OFF -DKDS_BUILD_SIM=OFF > $R/build-$n.configure.log 2>&1
  cmake --build $R/build-$n -j 20 --target kds_server > $R/build-$n.build.log 2>&1
  stat -c %y $R/build-$n/kds_server > $R/bin-$n/source-mtime.txt
  cp $R/build-$n/kds_server $R/bin-$n/kds_server
  cp $HOME/bench-runs/fz/bin-s1b/eqbench $R/bin-$n/eqbench
  echo $c > $R/bin-$n/commit.txt
  sha256sum $R/bin-$n/kds_server $R/bin-$n/eqbench > $R/bin-$n/sha256.txt
done
echo done > $R/build.done
