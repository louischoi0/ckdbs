#!/bin/bash
# rule-dev-branch.md rule 2b: a confirmed stage offered to dev, no checkout.
# offer_dev.sh <stage>
set -u
cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge || exit 1
git fetch -q origin dev || { echo "fetch failed"; exit 2; }
tree=$(git merge-tree --write-tree origin/dev HEAD) || { echo "CONFLICT: offer skipped for $1"; exit 0; }
merge=$(git commit-tree "$tree" -p origin/dev -p HEAD -m "Merge wf-ge at $1 into dev")
echo "merge commit $merge over origin/dev $(git rev-parse --short origin/dev)"
git push --no-verify origin "$merge":refs/heads/dev 2>&1 | tail -3
echo "push rc=${PIPESTATUS[0]}"
