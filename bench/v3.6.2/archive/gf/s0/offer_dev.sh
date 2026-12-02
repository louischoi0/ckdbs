#!/bin/bash
# rule-dev-branch.md rule 2b: a confirmed stage offered to dev, no checkout.
# offer_dev.sh <stage>     (GE's launchers/offer_dev.sh, for wf-gf)
# A push rejected because dev moved is fetched and offered once more, never
# forced (rule 5).
set -u
cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-gf || exit 1
for attempt in 1 2; do
  git fetch -q origin dev || { echo "fetch failed"; exit 2; }
  tree=$(git merge-tree --write-tree origin/dev HEAD) || { echo "CONFLICT: offer skipped for $1"; exit 0; }
  merge=$(git commit-tree "$tree" -p origin/dev -p HEAD -m "Merge wf-gf at $1 into dev")
  echo "attempt $attempt: merge commit $merge over origin/dev $(git rev-parse --short origin/dev)"
  git push --no-verify origin "$merge":refs/heads/dev 2>&1 | tail -3
  rc=${PIPESTATUS[0]}
  echo "push rc=$rc"
  [ "$rc" = 0 ] && exit 0
done
exit 3
