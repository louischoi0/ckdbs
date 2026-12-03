# Raft marks - 2026-12-03

The operator's words of 2026-12-03 (UTC), recorded in English; §2 also
carries the words of 2026-12-02 that led to them.

## 1. Document ids: `<CATEGORY>-<LL>-<NNN>`

| | |
|---|---|
| **Word** | *"And the document management scheme changes. `$Category`, a two-letter code, a version. Example: `WAL-AA-001`. `001`, `002` state that an order is a follow-up milestone to the same milestone."*; then *"Leave this in Claude's development rules."* (both given in Korean in a claude.ai session, rendered here) |
| **Mark** | **`docs/rules/rule-document-ids.md` written, and a Working Rule added to `CLAUDE.md` that points to it.** `[operator]`: the three parts, their order, the example, and that the number marks a follow-up to the same milestone. **`[design]`, CLA's reading, adopted with the file unless the operator says otherwise**: letters run per category from `AA` and are not reused; a category is a subsystem's short name with a row in the rule's table (`WAL` and `IO` so far); a new piece of work takes new letters at `001`; the file name and the item ids (`WAL-AA-001-S0`, short forms inside the order's own file); **no order written before today is renamed**; a follow-up to a two-letter order is a new id whose header names it; the register keeps one table |
| **Does not settle** | whether letters run per category or across all; the category list and whether it is closed; whether AL to GF are ever renamed; whether a follow-up to a two-letter order may be numbered under the old id; whether the scheme reaches documents other than work orders and the files they produce (the rule's §5) |
| **Recorded at** | this file; `docs/rules/rule-document-ids.md`; `CLAUDE.md` (Working Rules); `instructions/README.md`; `instructions/milestones.md` (its queries) |

## 2. Four orders written: the log direct, a completion queue, the data file direct, a page written whole

| | |
|---|---|
| **Word** | 2026-12-02: *"Compare and analyse direct writes on Linux, database by database"*; *"What value is Oracle usually run with?"*; *"What direction should kdbs take?"*. 2026-12-03, to CLA's answer, which proposed four steps: *"Write the milestones for steps 1 to 4, one milestone each."* (all given in Korean in a claude.ai session, rendered here) |
| **Mark** | **Four orders written, not opened**, by CLA in a claude.ai session on `direct-io-orders-and-document-ids`, a branch of the session's clone, from `34c31605` (`origin/dev`), documents only; nothing built, run or measured: **`WAL-AA-001`** (`workorder-wal-aa-001-log-written-direct.md`), **`IO-AA-001`** (`workorder-io-aa-001-completion-queue.md`), **`IO-AB-001`** (`workorder-io-ab-001-data-file-direct.md`), **`IO-AC-001`** (`workorder-io-ac-001-page-written-whole.md`). `[operator]`: that there are four, one a step, and the four subjects as CLA's answer named them. **Everything inside each order - candidates, hypotheses, rules, stages - is CLA's**, `[design]`. The four steps were CLA's proposal in the session; the comparison of other databases that preceded it was made from the web and from CLA's general knowledge and is cited in no order |
| **Does not settle** | any order's opening (each order's Q0) or the order among them and against GB, GD, DY and FZ; **`IO-AB-001`-Q2 and `WAL-AA-001`-Q6, `[quiet-wrong]`, each reserved for the operator's own mark on a proof**; **`IO-AC-001`-Q1, which asks DB-Q4 again - DB-Q4's mark (a), "the protection is always on", stands**; a kernel floor, a library dependency (`IO-AA-001`-Q2, Q3); a default open mode for the data file (`IO-AB-001`-Q6); a commit, a merge, a push, a tag or a version |
| **Recorded at** | this file; the four orders; `index.md`; `instructions/milestones.md` |

## 3. WAL-AB-001 written: a retired segment's file as the next body above one core, behind a format event

| | |
|---|---|
| **Word** | *"Then build GF and the throughput rises and the wait falls? Other than at one core"*; then *"Then, for now, allow the format change, and keep the existing behaviour at one core while GF is built at two cores and above - would that be worth doing?"*; then *"Write the work order."* (all given in Korean in a claude.ai session, rendered here) |
| **Mark** | **`workorder-wal-ab-001-recycled-segment-body.md` written, not opened**, by CLA on `wal-ab-001-recycled-segment-body` from `6f99ea39`, documents only; nothing built, run or measured. **A follow-up to GF under a new id** (`docs/rules/rule-document-ids.md` §3). `[operator]`: that a format change is allowed for it, that one core keeps today's behaviour, that the pool is for two cores and above. **CLA's, `[design]`**: the guard is `gf-s2-proof.md`'s G1 (a random seed in the segment header that every record's CRC starts from); the volume's identity in the same header (KG-512); the flush's wait-out (KG-511) measured and its hand-over built only past a bar; the close read on the sync spans and the tail, not on the rate. **The allowance was given inside a question and followed by the instruction to write**; the order records it so and marks it at its Q1 and Q2 |
| **Does not settle** | the order's opening (Q0); **Q1, `[quiet-wrong]`, the proof's acceptance, the operator's own mark**; the version the format event takes (Q2) and whether older volumes get a converter (Q5); the identity's inclusion (Q3); the one-core fall (KG-499), which the order leaves; its order against DY and WAL-AA-001; a commit, a merge, a push, a tag or a version |
| **Recorded at** | this file; the order; `index.md`; `instructions/milestones.md` |

## 4. The format change allowed; the day's orders merged into `dev` and pushed

| | |
|---|---|
| **Word** | *"I allow it, so just push."* (given in Korean in a claude.ai session, rendered here), to CLA's report that the allowance of a format change had been given inside a question and was recorded so |
| **Mark** | **A format change is allowed for `WAL-AB-001`**, `[operator]`, stated outright: the segment's format may move for the seed (the order's C1). **The commits of §1 to §3 and this record merged into `dev` and pushed**, from a claude.ai session's clone: a merge commit made over `origin/dev`, documents only (`CLAUDE.md`, `docs/rules/`, `instructions/`). Pushed with `--no-verify` on the hook's own terms, documentation only: **no hook ran and the suite was not executed**; no build input changed. No `critics-developer` review was made of any of the five orders |
| **Does not settle** | **`WAL-AB-001`-Q1, the proof's acceptance, `[quiet-wrong]`**: the allowance is of a format event, not of a proof not yet written; the version the event takes (Q2), a converter (Q5), the identity's inclusion (Q3); any order's opening; `main`, which the operator merges; a tag or a version |
| **Recorded at** | this file; `workorder-wal-ab-001-recycled-segment-body.md` §9; `index.md` |

## 5. WAL-AB-001 opened; the session's commits under a named identity

| | |
|---|---|
| **Word** | *"Open the WAL-AB-001 milestone."*; then, while the worktree was being made, *"Every git commit in this session must be written as `louischoi0`"* with the mail address the operator gave (both given in Korean in a Claude Code session, rendered here; the address is the one `origin/dev`'s operator commits already carry and is not repeated in this file) |
| **Mark** | **`WAL-AB-001` is open** (`workorder-wal-ab-001-recycled-segment-body.md`, its status and §9), `[operator]`, in an interactive session and not workflow mode, on the worktree `wal-ab-001-recycled-segment-body` cut from `30855b2ae` (`origin/dev`), the order being on `dev` only. **CLA's, `[design]`**: the extent is Q0 (a), CLA's own proposal - S0 (the census) and S1 (the proof), then a stop for Q1 - which every option begins with; the branch's base and name. **Every commit of the session, a merge commit made for `dev` included, carries the operator's named identity as author and committer**, `[operator]`; it is given to each commit and written to no configuration file |
| **Does not settle** | **the extent** (Q0 (a), (b) or (c)); **Q1, `[quiet-wrong]`, the proof's acceptance, the operator's own mark**; Q2 to Q8; the order against DY and WAL-AA-001, asked again before S3; whether the named identity outlives the session; `main`, a tag or a version |
| **Recorded at** | this file; the order's status, Q0 row and §9; `index.md`; `instructions/milestones.md` |

## 6. WAL-AB-001 under auto gate: CLA's proposals adopted, to the close without a wait

| | |
|---|---|
| **Word** | *"In auto gate mode, adopt this milestone as the CLA system proposes and go straight on to the close without waiting."* (given in Korean in a Claude Code session while WAL-AB-001-S0 was being read, rendered here) |
| **Mark** | **The operator's standing go-ahead for `WAL-AB-001`**, `[operator]`: every stage through the close is run in the session, and an item the order leaves open is adopted as CLA proposes it (`.claude/skills/go-ahead-achieving-milestone`). **Q0 is thereby (c), the whole order**, `[operator]`, replacing §5's (a). **Each later adoption is recorded as "adopted on the operator's standing go-ahead of 2026-12-03", never as the operator's own mark on the item**, in the order's items table and stage log as its stage reaches it. **Q1, `[quiet-wrong]`, is adopted the same way and is not thereby the operator's mark on a proof**: the order wrote Q1's proposal as "the operator's own mark ... no session's proposal stands in for it", and the word given after it says to go on without waiting, so S1's reading of H1 and H2 is what S2 opens on, CLA's and named as CLA's; where S1 does not prove them the order closes narrow at S1, as GF did |
| **Does not settle** | **the operator's own reading of S1's proof** (H1, H2), which stays open to the operator at any time and reopens S2 on a different reading; a push or a merge to `main`; a tag or a version, which the session proposes at the close and does not take; the order against DY and WAL-AA-001 beyond this order's own stages |
| **Recorded at** | this file; the order's status, items table and §9; `index.md` |

## 7. WAL-AB-001-S1: what was adopted under the standing go-ahead

No word of the operator's; recorded here because this file is where the
day's marks are kept, and so that none of these is later read as one.

| | |
|---|---|
| **Adopted, CLA's proposal each** | **C1 revised to C1'** - a keyed tag over the record's CRC in place of a seeded CRC, because a run refuted H1 for the seed (`wal-ab-001-s1-proof.md` §3); **Q1, `[quiet-wrong]`** - S2 opens on CLA's reading of the proof; **Q4 (a)**, after its premise was re-read (H8 does not hold by construction); **Q5 (a)**; **Q9 (a), `[quiet-wrong]`**, an item S1 wrote: the open's scrub writes a marker over the header it keeps (E2) |
| **Not the operator's** | every line above. In particular **the proof has not been read by the operator**, and the order's Q1 asked for exactly that |
| **Within the allowance of §4** | C1' is still one format event - one header field and one rule for a record's bytes 4 to 7 - at the versions Q2 named |
| **Recorded at** | the order's status, items table and §9; `wal-ab-001-s1-proof.md` §9; `index.md` |

## 8. WAL-AB-001 handed to another host at S2; dev and main synced and pushed with the hook skipped

| | |
|---|---|
| **Word** | *"Then the measurements and the implementation after this will be done on another host. Mark the milestone so the work can be taken up on the other host, sync dev and main, and push, no verify."* (given in Korean in the Claude Code session that ran WAL-AB-001 under §6, after CLA reported that nothing of the engine had landed and that this host - four cores, a rotational virtual disk, no toolchain of its own - cannot read the order's cells at 4 and 8 cores; rendered here). Before it: *"End the current build."* |
| **Mark** | **The session stops at S2, in progress**, `[operator]`: the order's status and §9 say where the work stands and what the next session does first. **`dev` and `main` receive the branch** - S0, S1, the merge of `main`'s re-filing, and this mark - **pushed with the pre-push hook skipped**, `[operator]`. **`main` thereby also receives what `dev` held and `main` did not**: the sixteen commits to `30855b2ae`, GD-S1's engine change among them |
| **What was skipped, said plainly** | **the hook, and with it the suite: this session ran no suite on anything that is pushed** - not at the opening commit, not on the merge of the re-filing, which was not built either. What GD's stages ran on `dev` is in GD's own records and was not re-run or read here |
| **CLA's reading, not the operator's word** | S2's written and unbuilt code is **not** in `dev` or `main`: it is on its own branch, `wal-ab-001-s2-wip`, pushed beside them. The word asked for the milestone to be marked and the branches synced; it did not ask for an unbuilt format event - superblock 44, segment format 3 - on `main`, and one word puts it there if that was meant |
| **Does not settle** | Q1, the operator's own reading of the proof; who takes the order up, and under which word - §6's standing go-ahead was the session's and ends with it; a tag or a version |
| **Recorded at** | this file; the order's status and §9; `index.md`; `milestones.md` is unchanged, the order being open still |

## 9. WAL-AB-001 taken up on another host at S2; Q1 marked

| | |
|---|---|
| **Words** | A table of the three hand-over branches and their commits, pasted; then *"Look at the code above and carry on with the WAL-AB-001 milestone."*; then, after CLA reported that `wal-ab-001-handover-sync` was not on `origin`, *"I pushed the handover sync branch again, look once more."*; then, to CLA's statement that R1 opens S2 on the operator's mark of the proof and that the earlier session had adopted Q1 as its own proposal, **"q1 okay"** (the first three given in Korean in the Claude Code session that took the order up, rendered here; the last as given) |
| **Mark** | **The order is taken up in an interactive session**, `[operator]`: on `wal-ab-001-s2-wip`, a worktree of the branch of that name, from `dbe24949a`. **Q1 is the operator's mark**, `[operator]`: the proof of `wal-ab-001-s1-proof.md` is accepted - H1 refuted for C1 and held for C1' with E2, H2 held - and R1's condition for S2 is met by the operator and no longer by a session's proposal |
| **What the mark was given on** | the proof as S1 landed it and as §8 handed it over. It was given before S2's review had read §4.4 and §6.2, which no review had read; that review found both to hold, with one qualifier and one paragraph's premise replaced (the proof's §12). Nothing in H1's or H2's reading moved |
| **What this session is not given** | the standing go-ahead of §6: it was the earlier session's and ended with it (§8). An item a later stage reaches - Q6, Q7, Q8 - is asked, not adopted |
| **The hand-over's sync, as found** | `wal-ab-001-handover-sync` is `d96ebd2b2` on `origin` (the merge of `dev` into `main` that §8 describes, its tree the tree of `f0c410df7`); **`origin/dev` was `30855b2ae` and `origin/main` `8b03d9b2e`, neither moved by §8's push** - what §8 records as pushed to `dev` and `main` had reached `origin` as that branch only |
| **Word, later the same session** | *"Reflect the handover sync in dev and main."* (given in Korean, rendered here) |
| **Mark** | **`main` and `dev` take the hand-over's sync**, `[operator]`. `origin/main` `8b03d9b2e` -> `d96ebd2b2`, a fast-forward, the commit as the other host made it. `dev` had taken GD-S3 meanwhile (`e9247d540`), so the hand-over's dev side `fc0305238` no longer fast-forwarded: it is merged into `dev` as `aeb0b3701`, **a commit this session made**, with one conflict - `instructions/v3.2.0/index.md`, whose GD row the re-filing had moved to `v3.6.0/index.md` and GD-S3 had rewritten in the old file - resolved by putting GD-S3's row in the new file (the moved row was the row GD-S3 started from, byte for byte) |
| **What was skipped, said plainly** | **the pre-push hook on both pushes, and with it any suite: this session built and ran neither `d96ebd2b2` nor `aeb0b3701`.** `main` thereby holds `dev`'s sixteen commits to `30855b2ae` - GD-S1's engine change among them - as §8 said it would, unbuilt by this session and by §8's. `aeb0b3701`'s build inputs differ from `e9247d540`'s, which GD-S3's own stage ran, by 299 lines replaced one for one in 194 files, each a path under `instructions/` in a comment or a string (`git diff e9247d540 aeb0b3701 -- src include tests sim contrib CMakeLists.txt`); that is a reading of the diff, not a build. The hook tests the worktree it is run from, which was S2's and neither of these trees, and would have run a build and a suite beside H3's measurement |
| **CLA's reading, not the operator's word** | "dev" is the hand-over's dev side merged into `dev` as it stands, not `dev` reset to `fc0305238`, which would have dropped GD-S3. **S2's format is in neither branch**: the word names the hand-over's sync, and `wal-ab-001-s2-wip` waits for a word of its own |
| **Word, last** | *"Put S2 on dev and tag it."* (given in Korean, rendered here), to CLA's statement that S2 is a format event with no converter and that a `dev` build would then refuse every older volume and backup by name |
| **Mark** | **S2 lands on `dev` and takes its group's tag**, `[operator]`: `bb30ac859`, the merge of `wal-ab-001-s2-wip` at `b504e7180` over `dev` at `aeb0b3701`; **`v3.6.5`** annotated on it and pushed, `z` raised by CLA under the order's group {S2}, `y` not raised (the superblock rule raises it at the close). The hook was skipped on the push; the merge's own tree was built and its suite read 5,890 of 5,890 before it |
| **Word, after the landing** | *"Start S3."* (given in Korean, rendered here), to CLA's statement that S3's order against DY and WAL-AA-001 is the operator's (the order's §8) |
| **Mark** | **S3 is opened**, `[operator]`. **CLA's reading, not a mark**: the word takes S3 before DY and WAL-AA-001 |
| **Word, while S3's sources were being read** | *"Before the work goes on, prepare a hand-over; the work will be done in a new session."* (given in Korean, rendered here) |
| **Mark** | S3 stops where it stands - read, nothing built - and the order's stage log carries the hand-over, `[operator]`. The work branch is pushed with it, the hook skipped: documents only |
| **Does not settle** | whether `main` takes S2; S3's design, which is CLA's proposal in the hand-over and marked by no one; Q6 to Q8 |
| **Recorded at** | this file; the order's status, its Q1 row and §9; `index.md` |

## 10. WAL-AC-001 written: an update's redo as the bytes it changed, exploratory

| | |
|---|---|
| **Words** | *"Is there a way to cut the size of the WAL files (redo, undo, operation and so on) by compression or by merging data?"*; *"The full page image as it is has parts that do not fit kdbs, does it not?"*; *"What about delta encoding?"*; then, to CLA's answer, which laid out two steps - `HEAP_OVERWRITE` logged as the byte ranges that changed, and the undo record kept as the changed ranges' old bytes - *"Write the exploratory milestone for step 1."* (all given in Korean in a claude.ai session, rendered here) |
| **Mark** | **`workorder-wal-ac-001-update-redo-as-changed-bytes.md` written, not opened**, `[operator]`: that an exploratory order is written for step 1. `[design]`, CLA's: the id (`WAL`, the next letters, `001`, GA named as the order it follows by the rule's §3), its candidates, hypotheses, rules, items and stages |
| **What CLA's answer did not say** | GA had measured step 1 as its V2 and not opened it (KG-504): 3.3 to 3.4 points of scenario 5's log, the redo half 8.1 to 9.5 % in the single-counter cells. The answer was given from the record layouts without GA's S0 re-read. The order is written after reading it and its §0 says so; the operator's word was given on the answer as it stood |
| **Does not settle** | whether the order is opened (Q0); the cells, the bar, the form, the check, the format event (Q1 to Q5); step 2, which is GA's V3 and is in no order; whether the operator still wants step 1 once GA's figures are before them |
| **Recorded at** | this file; the order; `index.md`; `milestones.md` |

## 11. WAL-AB-001-S3: CLA's proposals marked as proposed; S3 to `dev`; S4 opened

(§10 is WAL-AC-001's, written on `dev` from another branch.)

| | |
|---|---|
| **Word** | *"Mark them as proposed, put it on dev, then go on with S4."* (given in Korean in the Claude Code session that built S3, rendered here), to CLA's completion report of S3 at `2b16ad552`, which listed six proposals as built and unmarked and recommended that E1's placement be marked before any offer to `dev` |
| **Mark** | **Each of the six is marked as CLA proposed it**, `[operator]`: (1) **E1's write is the seal's own `WriteAt`, before the seal's flush, through no LSN** - GF §4.5's "in the flush it already makes" is replaced by this, the change to the proof that R5 asks for; (2) E1 runs at every seal, pooled or not, and H7's "byte for byte" is of the bytes, not of the write count; (3) a taken body is a count beside `BodyOutcome`'s three values (`wal_pool_taken`), not a fourth; (4) `kMaxPooledBodies` is 4 and stays `[provisional]` until S4's counters (R8); (5) `ckdbs-sim --pool` runs the device's pool at one core, outside C4, as C13's vehicle; (6) a clean shutdown leaves its pool files for the next open's P1 |
| **Mark** | **S3 lands on `dev`**, `[operator]`. **S4 is opened**, `[operator]` |
| **CLA's reading, not the operator's word** | The mark is of the six items the report put to the operator. **It is not read as a mark of Q6, Q7 or Q8**, which the report named as open at their stages; S4 runs Q7 (a)'s two-core cell either way, and nothing S4 builds depends on Q6 or Q8. The other items of the hand-over that S3 built as proposed (1, 6 and 7 of its list: the option gating the mount's argument only, the extents' seam, no hard-link fall-back) were stated in the same report's stage record and are read as covered by "as proposed" |
| **What the mark was given on** | the stage's record at `2b16ad552` and the report: the suite 5,911 of 5,911 at `c93ee5bab`, R7's runs, one review. **Not on a cell for E1's placement**: none exists, and the record says so |
| **`dev` had moved** | `origin/dev` was `906f51c10` (WAL-AC-001 written, §10), and the merge of the work branch conflicts with it in three files, each two additions side by side. Rule 2b of `docs/rules/rule-dev-branch.md` skips an offer that conflicts; **the word names the landing, so the conflicts are resolved by keeping both sides**, and the order's stage log says which files and what tree the suite read |
| **The landing** | `4a70e87df` on `dev`, over `906f51c10`, the merge's own tree built and its suite 5,918 of 5,918 before the push, the pre-push hook skipped (the order's §9) |
| **Word, while S4's pass was running** | *"When S4's results are out, go on through S5."* (given in Korean, rendered here) |
| **Mark** | **S5 is opened behind S4**, `[operator]`: S4's results file, its review and its landing are not waited on by a word. **CLA's reading, not the operator's word**: S5 ends at the order's own stop for Q6, which the word does not mark; the tag of the group {S3, S4} is **not** raised from `dev` on this word - `rule-dev-branch.md` rule 6 keeps tags off `dev`, and S2's `v3.6.5` was placed there on a word that named it (§9 above); it is asked |
| **Does not settle** | Q6, Q7, Q8; whether `main` takes S2, S3 or S4 |
| **Recorded at** | this file; the order's §9 |

## 12. WAL-AB-001-S5: Q6 and Q10 marked as CLA recommended; S5 to `dev`

| | |
|---|---|
| **Word** | *"merge into dev, mark additional works and recommendation"*, to CLA's completion report of S5 at `5b0891bc3`, which listed four matters for the operator: Q6 with a recommendation, Q10 (the cold body, a question CLA added at S5) with a recommendation, the tag of {S3, S4}, and S5's landing on `dev`, skipped for a conflict |
| **Mark** | **S5 lands on `dev`**, `[operator]`: the conflict in `instructions/v3.6.0/index.md` is resolved as S3's was, both sides kept |
| **Mark** | **Q6 is (a), read on S5's figures: C5, the hand-over, is not built in this order**, `[operator]`, as CLA recommended - the wait-out is 3.6 to 8.9 % of a commit's wait in every pooled cell at 4 and 8 cores, under the quarter (a) names; KG-511 is restated with S5's figures and left. S6 as the order wrote it (C5) is not run |
| **Mark** | **Q10 is as CLA proposed it**, `[operator]`: the pool hands over its newest file and not its oldest, and the body preparer reads a taken body in before the roll needs it, **built and measured**; P5's "oldest" is re-read against the proof before the take's order is changed |
| **CLA's reading, not the operator's word** | "The recommendation" is read as Q6's, the one item the report gave in the form of a recommendation, and "additional works" as Q10, the work the report added to the order; both are marked as proposed. **The word is not read as opening Q10's build**: it says mark, not proceed, and the stage is not opened until a word opens it. **It is not read as naming the tag** of {S3, S4}, which the report asked about and the word does not mention; none is raised. If either reading is wrong the operator's next word corrects it, and nothing built rests on it yet |
| **CLA's proposal, unmarked** | Q10's work is a stage of this order in S6's place - **S6: the pool's take from the newest and the preparer's read of a taken body, with its own cells and S5's grid again** - in the tag group {S5, S6} as §6 fixed it; S7 and the close as written |
| **What the marks were given on** | S5's results file and its review at `c7c27b20e`: two rounds, 16 cells, a rig's arm (W) and no engine build of Q10's form; the reclaim that empties the cache on the measuring host has no established cause |
| **Does not settle** | Q7, Q8; the tag of {S3, S4}; whether Q10's stage is opened; whether `main` takes S2 to S5 |
| **Recorded at** | this file; the order's §5 and §9; `docs/inflight/known-gaps.md` KG-511 and KG-514 |

## 13. WAL-AB-002 written; the measurement methods named

| | |
|---|---|
| **Word** | To CLA's reading of S5's device figures: *"This milestone has to be judged on a device that never delays a write, independently of the device's writes. The device's state is an independent variable."*; then *"Write the follow-up milestone's work order that carries the milestone on with this measurement method applied. And give the method a name, so that the operator decides the method each time."*; then *"Save the measurement methods' names in CLAUDE.md and push"* and *"Push the milestone too"* (all given in Korean in a claude.ai session, rendered here) |
| **Mark** | **The device's state is an independent variable of a measurement**, `[operator]`. **`WAL-AB-002` written, not opened** (`workorder-wal-ab-002-pool-read-on-a-fixed-device.md`), documents only, pushed to `dev`. **Four method names saved in `CLAUDE.md`, pushed to `main`**: `DEV-FIXED`, `DEV-GATED`, `DEV-ASIS`, `DEV-TMPFS`; **the operator names a measuring stage's method when the stage opens** |
| **CLA's, not the operator's word** | The four names, their definitions and `DEV-FIXED`'s levels (`L0`, `L100`, `L1000`); the rig (`null_blk`, memory-backed), `[assumed]` and unverified on the host; the order's restated purpose, its hypotheses and every proposal in its §5 |
| **Does not settle** | the order's opening (Q0); what becomes of WAL-AB-001 (Q1), its Q7 and Q8 and the tag of {S3, S4}; which method any stage runs under (Q2); whether `dev` takes `CLAUDE.md`'s paragraph before `main` is next merged |
| **Recorded at** | this file; the order; `index.md`; `instructions/milestones.md`; `CLAUDE.md` on `main` |

## 14. WAL-AB-002 opened under the standing go-ahead; S0's rig and S1's proof written

| | |
|---|---|
| **Word** | `/go-ahead-achieving-milestone WAL-AB-002`, whose standing word is *"go ahead until achieving milestone, I will follow CLA proposal if decision needed, keep going in this session."* |
| **Mark** | **WAL-AB-002 is opened**, `[operator]`, by the invocation that names it |
| **Adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone), CLA's proposals and not the operator's per-item marks** | **Q0 (a)**: S0 and S1, then a stop; **Q4 as revised**: (a)'s premise - a set-up once a session - fails R2's device made new for every cell, so the operator installs once a root-owned copy of the rig's script and one `sudoers` line for it (`bench/v3.6.5/archive/wal-ab-002-s0/rig/install-devfixed.sh`); **Q5 (a)**; **Q6 (a)**; **Q8 (a)**, added at S0: `DEV-FIXED` write-through; **Q9 (a), Q10 (a), Q11 (a)**, added at S1: the preparer reads a taken body, a failed read drops it, a count `read` |
| **Not adopted, and why** | **Q1**: it closes WAL-AB-001 and raises that milestone's tag - another milestone, and a tag, which the standing word does not reach. **Q2**: `CLAUDE.md` gives a measuring stage's method to the operator at the stage's opening. **Q3** `[quiet-wrong]`: its own proposal is the operator's mark on S1's document |
| **Does not settle** | Q1, Q2, Q3; whether the operator installs the rig (Q4's act); Q7's move of §2 to `bench/README.md` |
| **Recorded at** | this file; the order's header, §5 and §9; `index.md`; `instructions/milestones.md` |
