---
name: ckdbs-milestone-explain
description: Explain one or more ckdbs milestones (e.g. WAL-AA-001, IO-AA-001, FY) - what the order is, why it was written, how far it has gone and what waits on the operator. Use when asked to explain or describe a milestone ("explain WAL-AA-001", "what is IO-AB-001", "what is FY", or the same in Korean). Read-only.
---

# ckdbs milestone explain

Argument: one or more milestone ids (`WAL-AA-001`, `FY`, `IO-AA-001 IO-AB-001`).
With none, take the milestone most recently named in the conversation; if
there is none, ask in one line.

**Reply language and voice**: answer in Korean, polite declarative form,
referring to yourself as "CLA", dry and without emotional language. Every
claim carries its evidence: a file path, a commit id or a section number.
Open the reply with the branch or tag and the commit read.

**Read-only**: explain; change nothing in any repository.

## 1. Sync

Never answer from memory of an earlier read; fetch every time.

```sh
R=/home/claude/ckdbs
if [ -d $R/.git ] && git -C $R config --get remote.origin.url | grep -qi 'louischoi0/ckdbs'; then
  git -C $R fetch -q --depth 300 origin main dev --tags
else
  rm -rf $R; GIT_LFS_SKIP_SMUDGE=1 git clone -q --depth 300 --no-single-branch -b main https://github.com/louischoi0/ckdbs $R
  git -C $R fetch -q --depth 300 origin dev --tags
fi
cd $R
M=$(git rev-parse origin/main); D=$(git rev-parse origin/dev)
if git merge-base --is-ancestor $D $M; then B=origin/main
elif git merge-base --is-ancestor $M $D; then B=origin/dev
else [ $(git log -1 --format=%ct $D) -gt $(git log -1 --format=%ct $M) ] && B=origin/dev || B=origin/main; fi
git checkout -q --detach $B; echo "base=$B $(git describe --tags)"
```

- If the anonymous clone fails, call `mcp__claude-code-remote__add_repo`
  (owner `louischoi0`, repo `ckdbs`) and retry. Give a clone a 600000 ms
  timeout.
- When run inside the ckdbs checkout itself, the same commands apply to
  the current repository.

## 2. Find the material

```sh
ID=WAL-AA-001   # the argument
LID=$(echo $ID | tr 'A-Z' 'a-z')
grep -E "^\| $ID \|" instructions/milestones.md            # register row: state, dates, summary, order path
ls instructions/*/workorder-$LID-*.md                        # the work order
git log --format='%h %ad %s' --date=short $B --grep="^$ID" | head -40   # stage commits
ls bench/*/results-$LID-* instructions/*/$LID-*.md 2>/dev/null          # results, census and proof files
grep -ln "$ID" instructions/*/raft-marks-*.md                # the operator's marks
grep -n "$ID" docs/inflight/known-gaps.md | head             # known gaps naming it
grep -ln "$ID" instructions/*/workorder-*.md | grep -v $LID  # other orders that cite it
git tag --contains <last stage commit> | sort -V | head -1   # first tag that carries it
```

- A two-letter id (`FY`) is `workorder-fy-*.md`; a new id (`WAL-AA-001`)
  is `workorder-wal-aa-001-*.md` (`docs/rules/rule-document-ids.md`).
- For a long order, list its sections first (`grep -n '^## '`) and read
  only the ones needed.

## 3. What to read

1. The Status header: written, opened and closed dates, and the operator's
   words it came from.
2. §0, purpose and background: which measurement, known gap or earlier
   milestone led to it. Quote `[measured]` figures as written.
3. The candidates (C/E/B/V arms) and "what it does not do".
4. The hypotheses table (H): each claim and what would refute it. Always
   flag `[quiet-wrong]`.
5. The rules (R) that constrain the design.
6. The operator items (Q): the question, CLA's proposal, whether marked,
   and by whom (the operator's own word, or CLA's proposal adopted under
   auto gate).
7. The stages (S0..Sn) and what each lands.
8. The stage log: stages landed, verdicts (verified / holds / refuted /
   narrow), review findings applied and rejected, cells not built, the
   suite's result.
9. Results files: the Stamp (Method, commit, cores), the main tables, the
   hypotheses' verdicts, "What this does not read".
10. Relations: "What must be met first", and how other orders cite it.

## 4. Reply format

The headings below are written in Korean in the reply; their meaning:

```
## <ID> — <title in Korean> (<current state>)
**Conclusion**: 1-2 sentences - what the order is for and where it stands now. (order path, commit read)
- Built / Rejected / Improved: one line each, "none" where empty

### Why it was written
### What it sets out to do (candidates, out of scope)
### Hypotheses (table)
### Key rules
### Stages and progress (table: stage, content, state / commit / figure)
### Waiting on the operator (Q, marked or not)
### Relations (milestones before, after, independent)
```

- Built / Rejected / Improved follow `ckdbs-milestone-report`: only code that
  landed is Built; overlapping ranges read "no regression", not an improvement.
- Quote only figures in the order, a results file or a commit message;
  mark anything else as an estimate.
- Gloss each technical term (FUA, seam, park, spike, A/A) in one clause
  the first time it appears.
- Keep CLA's proposals adopted under auto gate apart from the operator's
  own marks.
- A `written` order with no progress says "nothing built or measured" and puts the
  item that opening it needs first (usually Q0) at the front.
- Several ids: one section per id in the same format, then one table or
  flow of how they relate.
