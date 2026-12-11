# `instructions/` — one directory per y-series

The operator's work orders, marks and censuses, filed by the `x.y` series of
the version tags (`git tag --list 'v*'`). Each directory has an `index.md`
with one row per document; **`milestones.md`** is the register across all of
them: one row a milestone, sorted newest first, with the queries that read
it by id, status and date. A row moves in the commit that changes its
order's status.

| directory | series | tags | marks |
|---|---|---|---|
| `v3.0.0/` | v3.1 | `v3.1.0` | to 2026-10-13, with AR0, AR1, AR2 and their amendments |
| `v3.2.0/` | v3.2 | `v3.2.0` | 2026-10-14 |
| `v3.3.0/` | v3.3 | `v3.3.0` | 2026-10-15 to 2026-10-19 |
| `v3.4.0/` | v3.4 | `v3.4.0` - `v3.4.17` | 2026-10-20 to 2026-11-20 |
| `v3.5.0/` | v3.5 | `v3.5.1` - `v3.5.3` | 2026-11-21 to 2026-11-30 |
| `v3.6.0/` | v3.6 | `v3.6.1` - `v3.6.4`, and what no tag carries yet | from 2026-12-01 |
| `v3.7.0/` | v3.7 | `v3.7.0`, and what no tag carries yet | from 2026-12-11 |

Which order is where: `milestones.md`'s `order` column, or a directory's
`index.md`.

`v3.0.0/` keeps the version's operator-given name (D15): no `v3.0.0` tag was
taken, and the big-bang work was first tagged `v3.1.0`, the only v3.1 tag.
No `v3.5.0` or `v3.6.0` tag exists either; a directory names its series.

## Where a document goes

1. **An order with a `landed` commit** (`milestones.md`) goes to the series
   of the first tag carrying that commit.
2. **An order closed or closed narrow with no `landed` commit recorded**
   goes to the series of the first tag carrying the commit that first wrote
   its `CLOSED` status: its work, built or measured, ended there.
3. **Any other order** - written, open with nothing landed, abandoned,
   closed on paper - goes to the series it was written in: that of the
   first tag carrying the commit that added it.
4. **A mark, census or proof**: a census or proof follows its order; a
   `raft-marks-*` file, or any other document, follows rule 3.
5. A commit no tag carries yet is in the current series - the highest `v*`
   tag's. **A new order is written in the current series' directory**; if
   its work is first tagged in another series, its close moves it, with
   every citation to it, in the same commit.
6. **An order written from 2026-12-03 on is named
   `<CATEGORY>-<LL>-<NNN>`** (`docs/rules/rule-document-ids.md`), its file
   `workorder-<category>-<ll>-<nnn>-<slug>.md`; the two-letter orders keep
   their names.

The re-filing of 2026-12-03 applied these rules to every document in
`v3.0.0/` and `v3.2.0/` at `34c316050` (`v3.6.4`), which had held every order
since 2026-10-14 in `v3.2.0/`. Each citation in the tree was rewritten to the
new path, except inside `bench/*/archive/`, whose scripts and patches stay as
they ran.

## What is not here

**Nothing from `v2.x` returns here.** The operator's work orders,
ratifications and blueprints for `v2.3.0` through `v2.8.0` left ahead of
the big-bang change; what they built is in `docs/spec/`. The last commit
holding them is `1769487`:

    git ls-tree -r --name-only 1769487 instructions   # what was here
    git show 1769487:instructions/<path>              # any one file

A citation to an `instructions/...` path that is not in the working tree —
in `CLAUDE.md`, a spec, a test or a source comment — points at that commit,
or at `34c316050` for a path the re-filing moved.

This file as it was last written in full before the re-filing:
`git show 34c316050:instructions/README.md`.
