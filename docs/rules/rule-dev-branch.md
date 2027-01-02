# The `dev` branch — where workflow mode accumulates its work

**Operator decision, 2026-11-30**, verbal, recorded in English: *"Create a
branch dev where the work done through this workflow accumulates, and make
a policy that commits and pushes to it are free. Merging into main is the
operator's. The workflow must not concern itself with main and must keep
accumulating work on dev."*

Written by CLA in a claude.ai session in the main checkout on `main` at
`0e5425025` (`v3.5.1-137-g0e5425025`). `dev` is cut from the commit that
adds this file.

**Amended the same day, before landing** (operator, verbal): *"Delete the
push prohibition, and have dev merged and pushed at every milestone's close
... the push prohibition is for main only."*

**Amended 2026-11-30, a second time** (operator, in a session on worktree
`fa-what-still-stops-a-core`, recorded in English): *"Where a worktree has work confirmed stage by stage, try the merge and push to dev at every stage, and if a conflict arises have this step skipped for that stage. If the merge goes through at once, commit to dev and push directly, with no additional test hook (where the stage verified the code's validity)."* Rule 2b
below, and rule 3's exception for it.

**Amended 2027-01-02** (operator, given in Korean and rendered here): *"For
work whose merge into dev is complete, its build files and its (temporary)
bench files are all to be deleted, once it is all done, by the session that
did it."* Rule 9 below.

## What this file changes and what it does not

It changes **where workflow mode lands its work and who may push it**. It does
not change any Hard Invariant, any coding rule, the per-step
`critics-developer` review, the full suite, the per-milestone overhead
measurement, Version Management, or the worktree-and-commit-in-text
convention. Those apply on `dev` exactly as on `main`.

Interactive sessions that are not in workflow mode still work against
`main` and push **`main`** only on the word (`CLAUDE.md`, Session Workflow
step 4). **Rule 2b reaches them too**: the operator's sentence names a
worktree with confirmed stages and no mode, and was given in such a session.
That scope is CLA's reading of the sentence, recorded as a reading.

## The rules

1. **`dev` is workflow mode's only landing branch.** A milestone's work
   branch (`wf-<letter>`, one per milestone, its phases committed on it in
   order) is cut from `origin/dev` and synced with `git merge origin/dev`.
   Workflow mode never cuts from, merges from, syncs with, or pushes to
   `main`.
2. **The push prohibition is on `main` only.** Workflow mode may push any
   other ref without the operator's word: its work branches as often as it
   likes (a pushed branch is a backup, not a landing), and `dev` at the
   cadence of rule 2a. No push of any kind to `main`, under any instruction
   reaching the loop; that one stays the operator's.
2a. **`dev` is merged and pushed at every milestone's close.** When the
   milestone's last stage has landed on its work branch and the close gates
   pass — the full suite green, the reviews applied, the milestone's overhead
   measurement run (`CLAUDE.md` step 3) — the loop merges the work branch into
   `dev` with `git merge --no-ff` and runs `git push origin dev` immediately.
   A milestone that closes narrow, on paper, or is abandoned is merged the
   same way with whatever it committed. Nothing waits for a go-ahead.
2b. **A confirmed stage is offered to `dev`, and a conflict skips the
   offer** (operator, 2026-11-30, the second amendment above). A stage is
   **confirmed** when its work is committed on the work branch with its
   review applied and the full suite green on that commit. At each such
   stage the session tries the merge of the work branch into `origin/dev`:
   - **It conflicts**: nothing is resolved, nothing is pushed, and the step
     is skipped for that stage. The stage's record says so. A branch merges
     whole, so the next stage's offer carries this stage's commits with it.
   - **It applies**: the merge is committed on `dev` and pushed at once,
     **with no further test hook** (`--no-verify`). What was verified is the
     stage's commit; where `dev` held commits the work branch does not, the
     merge's own tree was built and run by nobody, and the reply and the
     stage's record name the hook as skipped and the commit the suite ran
     at - never the merge as tested.
   - A stage that is not confirmed - a red or unrun suite, a review not
     applied - is not offered (rule 3).
   - `main` is not touched by this rule, and rule 2a's merge at the close
     stands: it is what carries a milestone whose every offer was skipped.

   **How, in a worktree** (CLA's mechanics, `[design]`): `dev` may be
   checked out in another tree, so the merge is made without a checkout -
   `git merge-tree --write-tree` decides whether it applies, `git
   commit-tree` makes the merge commit over `origin/dev`, and the push is of
   that commit to `refs/heads/dev`. No local `dev` and no other tree is
   moved. A push rejected because `dev` moved is fetched and offered once
   more; it is never forced (rule 5).
3. **The gates still gate.** "Free" means free of the operator's word, not
   free of the mechanical gates. `scripts/githooks/pre-push` runs on a push to
   `dev` as on any push, and `--no-verify` is allowed only on the hook's own
   terms (documentation only, toolchain unavailable — said so in the commit
   message) **and for rule 2b's push of a confirmed stage, which the
   operator exempted**. A phase whose review fails, whose suite is red or unrun, or
   whose measurement regressed stays committed on its work branch, is
   reported with the failure named, and does not reach `dev` (its work
   branch may still be pushed).
4. **Who pushes.** `intermediary-agent`'s blanket "never run `git push`"
   rule is narrowed to `main` (`intermediary-agent.md`); the agent, the
   session driving workflow mode, or the milestone runner may make the pushes
   rule 2 allows. The 2026-08-27 incident that rule was written after stays
   recorded there: what it guards against now is a push to `main`.
5. **No history rewrite on `dev`.** No force push, no rebase of pushed
   commits, no branch deletion. A rejected push (someone else moved `dev`) is
   resolved by `git fetch origin && git merge origin/dev` on the work branch,
   the gates re-run, and the push retried.
6. **No tags from `dev`.** Version tags are annotated tags on `main`
   (`CLAUDE.md`, Version Management). A measurement on `dev` names itself by
   `git describe --tags` as usual (`v3.5.1-N-g<sha>`); that is not a version.
   **One exception**: a milestone that moves the superblock version and
   closes on `dev` takes its `y` + 1 tag on `dev`'s closing merge and pushes
   it unasked (operator, 2026-11-30; `CLAUDE.md`, Version Management, "A
   milestone that moves the superblock version raises `y` at its close").
7. **The repository's records are kept on `dev`.** A work order's status
   line, its stage log, `instructions/milestones.md` and
   `docs/inflight/known-gaps.md` are updated on `dev` in the commit that
   changes them. The register on `main` lags until the operator merges.
   Tools that read workflow progress read `origin/dev`.
8. **`main` ↔ `dev` is the operator's.** Only the operator merges `dev` into
   `main`, and only the operator merges `main` back into `dev` when `main`
   has moved (an interactive session's push, a claude.ai documentation push).
   Workflow mode does not notice that `main` moved, and does not try to
   reconcile it.
9. **Merged work leaves no build and no temporary bench file behind**
   (operator, 2027-01-02, the amendment above). Once a milestone, or other
   work that lands on `dev`, is complete and its last merge is on
   `origin/dev`, the session that made that merge deletes them as its last
   step, before it reports the work closed. What follows is CLA's reading, `[design]`:
   - **When**: after the close's push, not after each stage's (rule 2b): the
     next stage builds on the same tree. First `git fetch origin`, then
     `git merge-base --is-ancestor HEAD origin/dev` passes and `git status
     --short` is empty. Work that is stopped, not merged or waiting for the
     operator keeps its files.
   - **Deleted**: every build tree of the work's own worktree (`build`,
     `build-release`, any other), and under `$HOME/bench-runs/<work>/` the
     build trees, the copied source trees, the data files and the log
     directories (`*.db`, `wal-*.log`, `pool-*.body`), a review's and a
     smoke run's included.
   - **Kept**: the worktree and its branch; results, raw output, run logs,
     scripts and rules; the server binaries a results file names by sha256;
     and any file a `known-gaps.md` entry, a `bugs/` file or an open order
     names as evidence. Raw output a results file rests on is in
     `bench/<version>/archive/` before anything is deleted.
   - **Only its own**: another work's directory, a base volume other work
     reads, and a file a running process holds are left alone. Nothing is
     deleted by a pattern over `$HOME/bench-runs` as a whole: list the files
     first, then delete from inside the work's own directory by relative
     path (the runner's gate refuses a recursive delete of an absolute one).
   - **Reported**: the close's reply names what was deleted, what was kept
     as evidence, and the free space before and after (`df -h`). A deletion
     that was refused or skipped is named there with its reason.

## Commands

```sh
# start of a milestone (in its worktree)
git fetch origin
git switch -c wf-<letter> origin/dev

# any time during the milestone (optional backup)
git push -u origin wf-<letter>

# a confirmed stage (rule 2b), from the work branch's worktree
git fetch origin dev
tree=$(git merge-tree --write-tree origin/dev HEAD) || exit 0   # conflicts: skipped for this stage
merge=$(git commit-tree "$tree" -p origin/dev -p HEAD -m "Merge <branch> at <stage> into dev")
git push --no-verify origin "$merge":refs/heads/dev

# milestone close, after the close gates pass
git fetch origin
git merge origin/dev                 # on the work branch; resolve here
scripts/test.sh                      # if the merge brought anything in
git switch dev && git merge --ff-only origin/dev
git merge --no-ff wf-<letter>
git push origin dev

# after that push, the session's last step (rule 9), in the work's worktree
git fetch origin && git merge-base --is-ancestor HEAD origin/dev && git status --short   # merged, and nothing printed
rm -rf build build-release
cd "$HOME/bench-runs/<work>" && find . -xdev -type f \( -name '*.db' -o -name 'wal-*.log*' -o -name 'pool-*.body' \)   # read the list, then again with -delete

# operator only
git switch main && git merge --no-ff origin/dev && git push origin main
git switch dev  && git merge origin/main        && git push origin dev
```

## Recommended outside the repository

Branch protection on GitHub, set by the operator: `main` restricted to the
operator's pushes; `dev` with force push and deletion disabled.
