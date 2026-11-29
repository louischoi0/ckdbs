# The `dev` branch — where workflow mode accumulates its work

**Operator decision, 2026-11-30**, verbal, recorded verbatim: *"이 워크플로우를
통해 작업이 쌓이는 브런치 dev를 만들고 이 브런치는 자유롭게 커밋하고 푸시하게
정책을 만들어줘. Main 브런치 머지는 운영자가. 워크플로우는 main에 대해서
신경쓰지 않고 dev에 계속 작업을 누적시켜야해."* (Create a branch `dev` where the
workflow's work accumulates; commits and pushes to it are free. Merging into
`main` is the operator's. The workflow pays no attention to `main` and keeps
accumulating work on `dev`.)

Written by CLA in a claude.ai session in the main checkout on `main` at
`0e5425025` (`v3.5.1-137-g0e5425025`). `dev` is cut from the commit that
adds this file.

**Amended the same day, before landing** (operator, verbal): *"푸시 금지
제약은 삭제하고 dev는 마일스톤 종료시마다 병합하고 푸시하도록 … 푸시 금지는
main에만."* (Delete the push prohibition; merge and push `dev` at every
milestone's close; the push prohibition applies to `main` only.)

## What this file changes and what it does not

It changes **where workflow mode lands its work and who may push it**. It does
not change any Hard Invariant, any coding rule, the per-step
`critics-developer` review, the full suite, the per-milestone overhead
measurement, Version Management, or the worktree-and-commit-in-text
convention. Those apply on `dev` exactly as on `main`.

Interactive sessions that are not in workflow mode are untouched: they work
against `main` and push only on the word (`CLAUDE.md`, Session Workflow
step 4).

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
3. **The gates still gate.** "Free" means free of the operator's word, not
   free of the mechanical gates. `scripts/githooks/pre-push` runs on a push to
   `dev` as on any push, and `--no-verify` is allowed only on the hook's own
   terms (documentation only, toolchain unavailable — said so in the commit
   message). A phase whose review fails, whose suite is red or unrun, or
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

## Commands

```sh
# start of a milestone (in its worktree)
git fetch origin
git switch -c wf-<letter> origin/dev

# any time during the milestone (optional backup)
git push -u origin wf-<letter>

# milestone close, after the close gates pass
git fetch origin
git merge origin/dev                 # on the work branch; resolve here
scripts/test.sh                      # if the merge brought anything in
git switch dev && git merge --ff-only origin/dev
git merge --no-ff wf-<letter>
git push origin dev

# operator only
git switch main && git merge --no-ff origin/dev && git push origin main
git switch dev  && git merge origin/main        && git push origin dev
```

## Recommended outside the repository

Branch protection on GitHub, set by the operator: `main` restricted to the
operator's pushes; `dev` with force push and deletion disabled.
