---
name: ckdbs-milestone-list
description: List the ckdbs milestones most recently written, opened or closed, newest first, N of them (10 by default), each with a few lines of what matters. Use when asked for a list of recent milestones ("list the latest milestones", "the last 5 closed milestones", or the same in Korean).
---

# ckdbs latest milestones

Arguments (optional): a count (10 by default), a branch (`main` or `dev`;
by default the newer of the two), a state filter (`written`, `open`,
`closed`).

**Reply language and voice**: answer in Korean, polite declarative form,
referring to yourself as "CLA", dry. Every time is KST (`MM-DD HH:MM
KST`).

**Read-only**: list; change nothing in any repository.

## 1. Sync

As `ckdbs-milestone-report` §1: fetch `/home/claude/ckdbs` and choose the
base `B` (a branch argument replaces the choice). Never list from memory
of an earlier read; fetch every time.

## 2. The list

The columns of `instructions/milestones.md`'s table: `id | status | last |
written | opened | closed | landed | tag | title | order`.

```sh
cd /home/claude/ckdbs
N=10   # the argument
grep -E '^\| [A-Z][A-Z0-9-]* \| ' instructions/milestones.md \
 | awk -F'|' '{for(i=2;i<=4;i++)gsub(/^ +| +$/,"",$i); print $4"\t"$2"\t"$3}' \
 | sort -r | head -$((N+10)) \
 | while IFS=$'\t' read d id st; do
     t=$(TZ=Asia/Seoul git log -1 --date=format-local:'%m-%d %H:%M' --format='%cd %h' -G "^\| $id \|" $B -- instructions/milestones.md)
     s=$(TZ=Asia/Seoul git log -1 --date=format-local:'%m-%d %H:%M' --format='%cd %h %s' --grep="^$id-S" $B | cut -c1-120)
     printf '%s\t%s\t%s\t%s\n' "$t" "$id" "$st" "$s"
   done | sort -r | head -$N
```

- The order is by the time of the commit that last changed the
  milestone's row (the `last` column is a date and cannot order one day's
  rows). The candidates are the top N + 10 by `last`.
- A state filter is applied on `st` (`closed` takes closed, closed-narrow,
  closed narrow and closed-paper; abandoned is its own).
- A row's title (the ninth column) is long: give its first clause in one
  line of Korean. Where needed, read the Status header of the work order
  (the tenth column, `instructions/<order>`).

## 3. What matters in each

Read the following briefly for each; grep and commit subjects, never the
whole order.

```sh
TZ=Asia/Seoul git log --date=format-local:'%m-%d %H:%M' --format='%cd %h %s' --grep="^$id" $B | head -12
grep -nE '^Status:' instructions/<order>
```

- Of the stages (S0..Sn): a stage that put code in (the setting's name and
  default), a measuring stage (one or two figures); proofs and censuses in
  one line together.
- A close, a rejection, an operator's decision: what was decided and when.
- An item only written: its aim in one line and "no stage commit".
- A figure is quoted only from a commit message or a results file.

## 4. Disagreements

- The register says `written` and a `<ID>-S<n>` stage commit follows it:
  mark it "in progress (the register says written)".
- The register says `open` and the order's Status says CLOSED: mark the
  difference.

## 5. The output's form

One title line an item and two to five indented lines under it; no table.
The example is in English; write the reply in Korean.

```
Base: <branch> <short id>, describe <..> (read MM-DD HH:MM KST)

1. **BTREE-AB-001** - closed, 12-05 22:10 KST
   An emptied btree leaf taken out of the range walk and freed after a grace
   - S1 F1 `pass_emptied_leaves` 563ebbfb7 · S3 the unlink `unlink_emptied_leaves` 0693ec479 · S4 the grace and the free b364e9e69
   - The close's measurement: Delivery 0.807 -> 0.9998, NewOrder p99 +10.0 %, Payment p99 +21.9 %
   - Arm B adopted by the operator's decision (12-05 22:09 KST)
```

- A disagreement is written in its item's lines.
- With fewer than N, list what there is and say so.
- No analysis in depth: for more on one milestone, use
  `ckdbs-milestone-report` or `ckdbs-milestone-explain`.
