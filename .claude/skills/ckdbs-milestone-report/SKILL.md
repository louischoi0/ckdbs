---
name: ckdbs-milestone-report
description: Sync whichever of ckdbs's main and dev is newer and report the recent work milestone by milestone, in detail - what was built, what was rejected, what improved and when. Use when asked for a report of recent ckdbs work ("report the last 24 hours", "what happened on dev", "how did SCHED-AA-001 go", or the same in Korean).
---

# ckdbs milestone report

Arguments (optional): a period (`24h`, `3d`, `since:<commit>`,
`<YYYY-MM-DD>`), a list of milestone ids (`FD ED BTREE-AB-001`), or a
branch (`main`, `dev`). With no period, the last 24 hours counted from now
in Asia/Seoul. A branch argument replaces §1's choice of base.

**Reply language and voice**: answer in Korean, polite declarative form,
referring to yourself as "CLA", dry and without emotional language. Every
claim carries its evidence: a file path or a commit id.

**Read-only**: report; change nothing in any repository.

## Times (KST)

- Every event in the report carries its time in KST (Asia/Seoul): a
  stage's landing, a measurement (its run window), a close (closed /
  closed-narrow / closed-paper / abandoned), a rejection (a refuted
  reading, a stop), an operator's decision (a raft mark's Words), an
  approval asked and answered, a merge, a tag.
- One form: `MM-DD HH:MM KST` (`YYYY-MM-DD HH:MM KST` across a year's
  end). The period's bounds are in KST too.
- A commit's time comes from `TZ=Asia/Seoul git log
  --date=format-local:'%m-%d %H:%M' ...`. The committer date is the
  default; where a document states the event's own time (a raft mark's
  "at 13:09 UTC", a results file's Stamp with its lock window, a stage
  log's UTC time, an EST time), convert that to KST and use it, and where
  it differs from the commit's, give both (decided 12-05 22:09 KST,
  recorded by a commit at 22:10 KST).
- A measurement is a window, start to end. Where no window is found in a
  document, write that the measurement's time is not stated; the commit's
  time does not stand in for it.
- Conversion: UTC + 9 hours; EST (UTC-5) + 14 hours. Keep the original
  time beside the converted one in the evidence.

## 1. Sync (once, quickly)

Never report from memory of an earlier read; fetch every time.

```sh
R=/home/claude/ckdbs
if [ -d $R/.git ] && git -C $R config --get remote.origin.url | grep -qi 'louischoi0/ckdbs'; then
  git -C $R fetch --depth 300 origin main dev
else
  rm -rf $R; GIT_LFS_SKIP_SMUDGE=1 git clone --depth 300 --no-single-branch -b main https://github.com/louischoi0/ckdbs $R
  git -C $R fetch --depth 300 origin dev
fi
cd $R
M=$(git rev-parse origin/main); D=$(git rev-parse origin/dev 2>/dev/null)
if [ -z "$D" ] || git merge-base --is-ancestor $D $M; then B=origin/main
elif git merge-base --is-ancestor $M $D; then B=origin/dev
else # diverged: the later commit time; the report also names what only the other side has
  [ $(git log -1 --format=%ct $D) -gt $(git log -1 --format=%ct $M) ] && B=origin/dev || B=origin/main
fi
# a branch argument: B=origin/<branch>
git checkout -q --detach $B
echo "base=$B $(git describe --tags) main=${M:0:8} dev=${D:0:8}"
git log --oneline $M..$D | head -20   # only on dev
git log --oneline $D..$M | head -20   # only on main
git diff --stat $D $M | tail -1       # the trees' difference (empty where only merge commits differ)
```

- The repository is public and an anonymous clone works. If it fails, call
  `mcp__claude-code-remote__add_repo` (owner `louischoi0`, repo `ckdbs`)
  and retry.
- Give a clone a 600000 ms timeout.
- Inside a checkout of ckdbs itself, read that checkout's `origin` instead
  of cloning; do not move its working tree.

## 2. What changed in the period

```sh
SINCE='24 hours ago'   # by the argument (e.g. '2026-12-05 09:19 +0900')
TZ=Asia/Seoul git log --first-parent --date=format-local:'%m-%d %H:%M' --format='%h %cd %s' --since="$SINCE" $B
# where dev was fast-forwarded into main, first-parent alone drops the work commits
TZ=Asia/Seoul git log --no-merges --date=format-local:'%m-%d %H:%M' --format='%h %cd %s' --since="$SINCE" $B
OLD=$(git rev-list -1 --first-parent --before="$SINCE" $B)
git diff $OLD $B -- instructions/milestones.md | grep -E '^[+-]\| [A-Z][A-Z0-9-]* '
git diff --stat $OLD $B | tail -3
git diff --name-only $OLD $B -- 'instructions/*/raft-marks-*.md' 'bench/**/results-*.md' 'instructions/*/workorder-*.md' docs/inflight/known-gaps.md CLAUDE.md
```

- Milestone ids come in two forms: two letters (`DY`) and `CAT-XX-NNN`
  (`BTREE-AB-001`).
- The milestones are those whose rows of `instructions/milestones.md`
  changed (written, open, closed / closed-narrow / closed-paper /
  abandoned). Where `OLD` lies well before the period and the diff is
  wide, keep the changes inside the period by the rows' dates and the
  non-merge commits' times. With ids as arguments, report those only.
- Open and paused milestones now: `grep -E '^\| [A-Z][A-Z0-9-]* \|
  (open|paused) ' instructions/milestones.md`.
- The version: `CLAUDE.md`'s version of record and `git tag
  --sort=-creatordate | head -3` (a tag's time in KST as well).

## 3. Each milestone

Read the following for each; where there is much, grep for the sections
needed.

1. The work order (`instructions/<ver>/workorder-<xx>-*.md`): its Status
   header, its purpose (§0), its stages (S0..Sn), its Q and R items.
2. The stage commits and their times: `TZ=Asia/Seoul git log
   --date=format-local:'%m-%d %H:%M' --format='%h %cd %s' $OLD..$B
   --grep='^<XX>-'`.
3. The close's measurement: `bench/**/results-<xx>-close-*.md` - the
   conditions (commits A and B, cores, clients), the window (the Stamp's
   lock times, to KST), the main tables, the Reading or Estimate section.
4. known-gaps: the KG numbers in commit messages and in
   `docs/inflight/known-gaps.md`'s diff (retired / narrowed / restated /
   new).
5. Raft marks: that day's file - the operator's decision (Words), its time
   and what it does not settle.
6. The size of the code change: `git show --stat <merge>`.
7. Approvals waited for: search the order's stage log, the commit messages
   and the raft marks (`grep -niE 'approv|held|waits? for|sudo|auto
   gate'`). For each item waiting, or stopped or closed for the wait: what
   the approval is for (a call, a launcher, a Q number), why it needs one
   (e.g. the runner's policy holds a `sudo` in the call's text; auto gate
   on refuses, off waits without bound), when it was asked and answered or
   stopped (KST) and how long it waited, its state now (waiting / refused
   / stopped / answered), and how it differs from the approval point the
   order intended, if it does.
8. Sort what was read into three. An item in two is written in both.
   - **Built**: engine or tool code that went in. Give the default (on or
     off), whether it is a build option, the commit and its time. A stage
     that measured and added no code is not Built.
   - **Rejected**: a refuted hypothesis, a bar not met so that a default
     did not move, abandoned or closed-paper, code removed, a line the
     operator ended. Give the reason (the figure or the decision's
     document) and the time of the reading.
   - **Improved**: a gain a measurement shows (throughput, latency, CPU,
     log bytes), a KG retired or narrowed, a hypothesis verified. Give the
     conditions (commits A and B, cores, the `DEV-*` method), the window
     and the figures. Where the spreads overlap and no difference is read,
     write "no regression", not an improvement.

## 4. The report's form

The conclusion comes first: the first section alone says what went in,
what was rejected, what improved and when. The headings below are given in
English; write them in Korean in the reply.

```
## Conclusion
(two or three sentences: the period's main results and where the work stands)

### Built
- <item> - <milestone/stage>, default and option, commit (MM-DD HH:MM KST)

### Rejected
- <item> - reason (a refuting figure, a bar not met, the operator's decision), its time in KST, the file and commit

### Improved
- <item> - conditions and figures (before -> after), the window in KST, the file

(a group with nothing in it reads "none")

## Summary
- the base branch, commit and describe; main against dev; the newest tag (time in KST)
- the period (KST, start to end), the commits, the milestones whose state changed, the milestones open now

## In order of time
| Time (KST) | Milestone | Event (landing, measurement, decision, approval, close, rejection, merge, tag) | Evidence |
(one row an event; stage landings may be grouped, and every measurement, decision, close, rejection and approval is listed)

## The work (each milestone)
### <XX> - <title> (<state before> -> <state now>, closed MM-DD HH:MM KST)
- Purpose: one or two sentences
- Stages: what each of S0..Sn put in (commit, time in KST)
- Measurement: conditions, window in KST, the main figures, the reading (a regression or not, the floor)
- Decisions: the operator's and those adopted at the auto gate, with times in KST
- known-gaps: KG numbers retired, narrowed, new
- What is left / why the close is narrow / what waits on the operator (Q, R)

## Outside the milestones
- benchmark reports, scripts, skills and tools, changes to CLAUDE.md (times in KST)

## Approvals waited for
- <milestone> - what the approval is for, why it was held, asked at (KST), how long, answered or stopped at (KST), its state, the file and commit
(left out where there is none; items stopped or closed for a wait inside the period are included)

## Reading and next steps
- risks (an item half in, a claim with no measurement, a possible quiet-wrong)
- what needs the operator's decision
```

- With more than 8 milestones in the period, those that reached a closed
  state are written in full and those only written get one table row each
  (with the time of writing).
- A figure is quoted only from a results file; an estimate is named as
  one.
- The conclusion and the work sections agree: every item of the conclusion
  has its evidence in the work section, and one event has one time in
  every section.
- A question about one milestone ("how did <XX> go") is answered in the
  same order: one line of conclusion, built / rejected / improved, then
  the events in order, the stages and what is left.
