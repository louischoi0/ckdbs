# Raft marks - 2026-12-01

The operator's words of 2026-12-01 (UTC), recorded in English.

## 1. FS written: the hot row's hold, an exploratory order

| | |
|---|---|
| **Word** | *"Create an exploratory milestone on the basis of this analysis"* (given in Korean, rendered here), after CLA's answers in a claude.ai session to four questions of the same day: why the row lock wait grows at 32 terminals; whether snapshots do not already make it lock-free; what follows if a lock holder never parks; why one transaction makes network round trips |
| **Mark** | **`workorder-fs-hot-row-hold.md` written, not opened**, by CLA in a claude.ai session on `worktree-fs-hot-row-hold` from `d85f7e71e` (`v3.5.3-123-gd85f7e71e`), documents only; nothing built, run or measured. **That the order is exploratory and builds no remedy (FS-R1), and its scope against FN (FS-Q0, FS-Q1), are CLA's reading** of the word; every rule, stage and FS-Q0 to FS-Q6's proposals are CLA's, unmarked |
| **Does not settle** | FS's opening or its order against FN (FS-Q0); where the hold accounting lives (FS-Q2); any lever of §4; a commit to `main`, a push, a tag or a version |
| **Recorded at** | this file; `workorder-fs-hot-row-hold.md`; `index.md`; `instructions/milestones.md` |
