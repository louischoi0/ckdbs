#!/bin/bash
# KEY-AA-001-S6: the A/B's two release servers, each from a clean clone at its commit
# (A = 863b0c2a5, the opening commit; B = 5cd96b9d0, the work branch's head before the close's documents),
# so `git describe` in each binary is its own and the worktree's document edits do not mark it dirty.
# Both under one build lock, side by side at -j12.
D=/home/ukjin/bench-runs/key-aa-001-s6
R=/home/ukjin/workspaces/ckdbs
one() { # $1 name, $2 commit
  local s=$D/$1-src
  if [ ! -d "$s/.git" ]; then
    git clone -q --shared --no-checkout "$R" "$s" || return 1
    git -C "$s" checkout -q --detach "$2" || return 1
  fi
  git -C "$s" describe --tags --always --dirty > "$D/log/$1.describe"
  cmake -S "$s" -B "$s/build-release" -DCMAKE_BUILD_TYPE=Release > "$D/log/$1.cmake.log" 2>&1 || return 1
  cmake --build "$s/build-release" -j12 --target kds_server > "$D/log/$1.build.log" 2>&1
  echo "exit=$?" >> "$D/log/$1.build.log"
}
date -u '+start %H:%M:%S UTC' > $D/log/relbuild.time
one base 863b0c2a5 & one head 5cd96b9d0 & wait
date -u '+end %H:%M:%S UTC' >> $D/log/relbuild.time
for n in base head; do
  tail -1 $D/log/$n.build.log
  if [ -x $D/$n-src/build-release/kds_server ]; then
    cp $D/$n-src/build-release/kds_server $D/run/kds_server.$n
    sha256sum $D/run/kds_server.$n; cat $D/log/$n.describe
  fi
done
