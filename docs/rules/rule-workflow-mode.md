# Workflow Mode — the automated task loop that wraps the base rules

**What this file is not**: a second rulebook, or a relaxation of anything
in `docs/rules/rules.md` or `CLAUDE.md`. Every Hard Invariant, every
coding rule, every step of the Session Workflow, Version Management, and
the worktree-and-commit-in-text convention apply exactly as written, with
no exception, to work done under workflow mode. This file describes an
**outer loop that wraps the existing rules** — where tasks come from and
how their outcome gets reported — never a set of exceptions to them.

## When it activates

**Explicit request only — never the default.** Absent that request, work
on ckdbs proceeds exactly as `CLAUDE.md` already describes: an
interactive session, no `cws` involvement, nothing about the Session
Workflow inferred as "probably fine to loop." Workflow mode starts only
when a user asks for it in those terms — "work the task queue", "run the
intermediary agent", "pick up pending tasks" (`intermediary-agent.md`'s
own trigger phrases) — or invokes it directly by name. A session that
has never been asked to run the loop is not in workflow mode, no matter
how automatable a task looks. Once active, it plans before it builds —
see "One task source" below.

## One task source — the milestone. Two ways to plan into it.

**A run is scoped to exactly one milestone, and the loop never fetches
outside it.** That is the whole task-source rule: `intermediary-agent`'s
first iteration settles a milestone and registers the run's tasks under
it, and from the second iteration on every fetch carries that
`milestone_id`. A pending task under a different milestone, or under
none, is not this run's work — not picked, not claimed, not reported
against, however urgent it looks. The scope does not widen mid-run.

**Iteration 1 plans; it does not build.** Its output is the milestone
(`POST {SERVER_URL}/milestones/`, or an existing one adopted — matched
on `directory` plus `version`, never duplicated) and one cws task per
planned unit of work (`POST {SERVER_URL}/tasks/`), each carrying
`milestone_id`, a `priority`, and `derived_from` where the plan makes one
task a subtask of another. Where the milestone already exists **with
tasks under it**, the plan was made by an earlier run: it is adopted, not
re-made.

Two things can supply that plan:

- **A named instruction file** — open the session in a git worktree
  (`CLAUDE.md`'s Session Workflow step 1), activate workflow mode, and name a file under
  `instructions/`, ckdbs's own convention for a work order.
  `intermediary-agent` reads it once, sets the run's **goal** from what
  the file states it delivers, and registers the file's own task table —
  its gates/build rows, **ids kept verbatim** (`G1`, `SS1`) as the first
  token of each task's `title` — as the milestone's tasks. Those ids
  feed the issue-alias rule under "Documentation" below. Because the
  rows are real cws tasks, they report through
  `POST /tasks/{id}/results/` like any other task.
- **No instruction file** — the goal is whatever the invocation states,
  and the plan is `intermediary-agent`'s own breakdown of it into tasks
  under the new milestone. Nothing already sitting in the queue is
  adopted by this route: an unrelated pending task is not part of this
  run's plan and is never fetched by it.

Either way the milestone's criteria are the goal's completion condition,
checked the same way `reporter-agent` already checks milestone progress —
not a task count kept locally. **`priority` is an integer the server
fixes no direction for; this loop reads it lower-runs-first** (`1` before
`10`), a convention chosen without operator input and reversible by
saying so. The mechanics live in `intermediary-agent.md`'s own two-phase
loop — this file states the policy, that one states the procedure.

## What it is

Workflow mode is the process that drives ckdbs development from `cws`'s
external task/result queue instead of from an interactive session, using
two agents:

- **`intermediary-agent`** plans the run's milestone and tasks on its
  first iteration, then pulls one pending task **from that milestone**,
  works inside ckdbs on it, and reports a result back. It has no working
  style of its own inside ckdbs — it reads and follows `CLAUDE.md` and
  this project's own subagents (`critics-developer`, `ck-tester`) exactly
  as an interactive session would. Wrapping, not replacing: the loop
  decides *which task*, never *how ckdbs work gets done*.
- **`reporter-agent`** runs after each `intermediary-agent` iteration —
  a completed task, a failed one, or none pending — and syncs ckdbs's
  local state, **`docs/` included**, back to cws's issue/task records.
  It does no development work and makes no engineering decision.

`intermediary-agent` may also **direct `reporter-agent` to enqueue
follow-up subtasks** for a later iteration — when working a task
surfaces unexpected additional work or a measurement that the current
task did not scope for, that follow-up does not get done inline; it
becomes a subtask handed to `reporter-agent`, which is the only one of
the two that talks to cws about task state going forward in time. This
keeps the split intact: `intermediary-agent` decides *what future work
exists*, `reporter-agent` is the one that *tells cws about it*. **Such a
subtask is created under this run's own `milestone_id`, always** — the
loop fetches nothing else, so a subtask filed anywhere else is a subtask
the loop that raised it can never pick up.

## What the loop optimizes for

Five standing emphases. They are not extra steps bolted onto the
iteration above — they are what makes an unattended loop worth running
instead of a queue of scripted edits, and each one is checkable in the
task's report.

**Self-enhancement — the loop improves the machinery it runs on.** An
iteration that hits friction fixes it where it lives rather than working
around it silently: an ambiguous rule in `docs/rules/`, a missing step in
`.claude/agents/intermediary-agent.md` or `reporter-agent.md`, a doc that
sent the task to the wrong file, a stale claim in `CLAUDE.md`'s milestone
table. That fix is part of the iteration's output and is reported as
such. **Bounded, and the bound is the point**: self-enhancement never
edits a Hard Invariant, never relaxes a gate in the Session Workflow,
never widens its own authority — in particular it cannot grant itself the
go-ahead the push gate withholds. It sharpens the process; it does not
rewrite what the process is allowed to do. A change to this file or to an
agent file is a change like any other: reviewed, and named in the report.

**Reasoning — done before the edit, and written down.** The loop's value
is that thinking happens where the work does, not that edits arrive
quickly. A task begins by reading the owning spec, the tests and the git
history, and the reasoning is recorded before the first edit rather than
reconstructed after it. `CLAUDE.md`'s standing rule applies unchanged and
hardest here — **re-measure a premise before building the fix**, because
no reviewer is watching the guess. A task whose report cannot state *why*
this approach and *what was ruled out* is not finished, however green its
suite; and the long form of that reasoning lands in the owning doc under
"Documentation" below, not in the cws result field.

**Hypothesis, verification, and the plan that follows from it.** Most
non-trivial tasks start from a guess — where the cost is, why the test
fails, which layer owns the bug. Workflow mode requires that guess be
**stated as a hypothesis with the check that would falsify it**, and the
check run before anything is built on it. Verification is evidence, not
assent: a measurement in `build-release` carrying its `git describe
--tags`, a test that fails before and passes after, a spec section that
says it. **A refuted hypothesis is a result, not a wasted iteration** —
it is written down with the same care as a confirmed one, because the
next iteration has no memory and would otherwise pay for the same guess
twice.

Then the plan is re-formed on what the check returned, in the same
iteration, before the loop moves on. Confirmed: the dependent tasks stand
and the next one proceeds. Refuted: every task that rested on that
premise is rewritten, re-prioritized, or replaced with new tasks under
the same `milestone_id` — **a plan is never left standing on a premise
this iteration just disproved**, and "the queue still says so" is not a
reason to build the next task. Hypothesis, check, verdict and the plan
change it forced all land in the owning doc under "Documentation" below;
the cws report names them and points there.

**Achieving the milestone — the milestone is the unit of success, not the
task count.** Tasks are one decomposition of the goal, made at planning
time with the least information the run will ever have. When working a
task shows the decomposition wrong, `intermediary-agent` re-plans inside
the milestone — re-prioritizing, splitting a task, filing new ones under
the same `milestone_id` — rather than following a plan it has already
disproved. Two things it may not do: widen into a second milestone (the
scope rule under "One task source" is absolute), or call a milestone met
because its task list emptied. Completion is the milestone's criteria
checked against the tree. **Partial is reported as partial**, with what
is missing named and pointed at its doc.

**Review in various aspects — one pass is not a review.** Every step
takes `critics-developer` (Session Workflow §2) and every feature takes
`ck-tester` (§3); beyond that floor, the loop reviews the change from the
aspects it actually touches, because a single reviewer reading for
correctness will not notice a broken durability claim or a doc left
stale. The aspects, applied where they apply: correctness against the
Hard Invariants; conformance to the spec the change claims to implement;
crash, recovery and restart behaviour; concurrency and cross-core
behaviour; performance read in throughput, p50 and p99, with per-statement overhead
as a diagnostic (`bench/README.md`, "What a change is judged by"); and the doc trail the
task owes. **An aspect that does not apply is named as not applying** —
"no on-disk format touched, so no recovery aspect" — never dropped in
silence, since silence and unexamined read identically in a report. Where
an aspect wants a different reader, use the agent that owns it —
`kdbs-architect` for structure, `ck-tester` for measurement — rather than
folding every aspect into one pass.

## Autonomy — research and decide, never ask

Workflow mode has no user to answer a clarifying question mid-loop —
`intermediary-agent` runs unattended toward a milestone, and a task
paused for input is a stalled milestone, not a paused one. So where an
interactive session would use `AskUserQuestion` or otherwise stop and
ask, workflow mode does neither, on any task, for any reason short of
the go-ahead gate below:

- **An `Open Decision` (`CLAUDE.md`'s own list) does not stop the task.**
  `CLAUDE.md` already states a non-blocking path for exactly this case —
  "stop and ask, **or** implement behind an interface that keeps every
  listed option viable" — and workflow mode always takes the second
  branch. Never the first: there is nobody to ask.
- **Genuine ambiguity gets researched, not guessed.** Read the owning
  spec, git history and existing tests before deciding anything
  non-obvious — the same standing rule that governs every other claim in
  this project ("measure, don't argue"). A decision reached this way is
  not a shortcut around research; it is research substituting for a
  conversation that cannot happen here.
- **A decision workflow mode had to make on its own is never silent.**
  Where neither an interface nor further research removes the fork —
  the task genuinely requires picking one road — `intermediary-agent`
  picks the one it can best defend, states the choice and the
  alternatives it passed over in the task's report to cws, and marks it
  as made without operator input so a human reviewing later can reverse
  it. Undocumented is not allowed; undecided is not an option workflow
  mode has.
- **This does not reach the go-ahead gate.** Deciding an open technical
  question is not pushing to `origin main`: **that push is the user's
  decision, always** (step 3 below).

## Documentation — where the reasoning has to live

A ~1.2 KB cws result field cannot hold why a decision was made or what a
measurement found — `intermediary-agent.md` already says as much ("put
anything longer in the target project's own tree... and reference it
rather than pasting it here"). Workflow mode makes that mandatory,
never optional, wherever one task's output feeds the next: **research,
a follow-up fix, or a revision that continues inside one milestone must
land its background, its reasoning and any measured metrics in the doc
that owns the subsystem** — `docs/spec/` if the thing is decided and
built, the milestone's work order under `instructions/` if it is planned,
and otherwise `docs/inflight/` — never only in the cws report. The next
iteration that picks up where this one left off has no memory but what
is written there.

`reporter-agent`'s sync scope widens to match: beyond new issues and
milestone criteria, it confirms the doc trail a task claimed to leave
behind actually exists in `docs/` before treating that claim as synced,
and it points cws at the doc (file and section) rather than copying its
content into the server. A task reported `done` with no corresponding
doc update, where one was owed, is a reporting defect —
`reporter-agent` says so rather than passing the claim through
unchecked.

**Issue aliases reuse this project's own task-row ids, never a freshly
invented slug.** ckdbs already names its units of work — `SS1`, `SS5`,
`BM1`, `PW1c-6c`, `RC04`, and the like, scattered through `CLAUDE.md`'s
milestone table and the specs. When `reporter-agent` creates a cws issue
(`POST {SERVER_URL}/issue/{project}/`) for something a task surfaced, its
`alias` is that id, so the cws-side record and the doc-side record key
off the same identifier. Where none exists yet because the work is new,
`intermediary-agent` mints one in the owning doc first, in that doc's own
lettering scheme, and the alias follows it. **`CLAUDE.md` already warns
these ids collide across documents** — "three `P`-schemes, two `R1`s:
cite the file, never the bare number" — and an alias inherits that risk:
where the bare id is ambiguous, qualify it with the owning doc or scheme
(e.g. `pw1c-6c`, not an unqualified second `r1`) rather than let cws hold
a collision it has no file to disambiguate with.

## Note tags — what kind of progress a note records

Every note a session writes about a milestone's progress (`msync <id> note`,
a Stage log line, a result file's headline) **starts with one tag in square
brackets, in the way `[quiet-wrong]` marks a risk**. The runner's milestone
page reads the tag to sort the history and to count it; a note without one is
shown as a plain memo, and the page then has to guess from the words.

| Tag | The note records |
|---|---|
| `[implemented]` | something built or changed in the tree (a stage's code, a fix) |
| `[improved]` | a change that made a measured thing better, with the number it moved |
| `[measured]` | a measurement taken: what, how, the figure (the file that holds it) |
| `[benchmark]` | a benchmark run, against a baseline or another build: the workload, both figures, the file |
| `[experiment]` | an experiment or a piece of research run to learn something: the question, what was tried, what it showed |
| `[poc]` | a proof of concept: the smallest build that shows an idea works or does not, and what it left open |
| `[error]` | something that failed or broke: the exact error and where |
| `[hypothesis]` | a premise or expectation the next steps depend on, before it is tested |
| `[verified]` | a hypothesis or a stage's bar checked and held, with the evidence |
| `[refuted]` | a hypothesis or bar checked and missed, with the figure that missed |
| `[discarded]` | work or an approach dropped or left unlanded, and why |
| `[opened]` | the milestone or a stage taken up: from which commit, under which mark |
| `[paused]` | work set aside to be continued: where it stands and what it waits on |
| `[stopped]` | work ended before its close: why, and what is left where |

**The tag is always written in English, exactly as in the table** (lower case, one of
the fourteen words), whatever language the rest of the note is in; a translated or
re-spelled tag is not read.

`[quiet-wrong]` keeps its own meaning and may follow the tag. One tag, the
one that fits the note's main point; a note that carries two facts is two
notes. The tag changes nothing about what the note must contain: the figure,
the file, the reason. A `[verified]` or `[refuted]` note names the
`[hypothesis]` it answers by that note's id or its first words.

## The loop, one iteration

**Iteration 1 is the planning iteration** and runs steps 0 and 6 only:
`intermediary-agent` settles the milestone, registers the run's tasks
under it with their priorities, builds nothing, and hands the plan to
`reporter-agent`. Every iteration after it runs the steps below.

0. **(iteration 1 only)** `intermediary-agent` derives the goal, finds or
   creates the milestone, and creates one task per planned unit of work
   under it — `milestone_id` on every one, `priority` in dependency order
   (lower first), `derived_from` where a task is another's subtask, and a
   task-row id kept verbatim in the title where the plan came from an
   instruction file.
1. `intermediary-agent` asks cws for the next pending task **under this
   run's milestone** — `GET {SERVER_URL}/tasks/?milestone_id={id}&pending=true`
   — and takes the lowest `priority`, oldest `raised_at` breaking ties.
   The unfiltered pending query is not used, and no other milestone's
   tasks are fetched.
2. It works the task inside `CLAUDE.md`'s ordinary Session Workflow,
   **unmodified**: a worktree named for the work (§1) — carrying the cws
   task id is recommended, so `reporter-agent` can trace state back to
   it — `critics-developer` review per step (§2), `ck-tester` per feature
   (§3), sync-and-report at land time (§4). Inside that, the emphases of
   "What the loop optimizes for" apply: the task's hypothesis and its
   falsifier are stated before the first edit, the falsifier is run
   before anything is built on the guess, and the review is read from
   every aspect the change touches, not one.
3. **The push gate does not move, and it is not a task outcome.**
   `CLAUDE.md`'s Session Workflow step 4 requires an explicit go-ahead
   before anything pushes to `origin main`, and workflow mode grants none
   of its own. **Workflow mode does not land on `main` at all**: since
   2026-11-30 it may push any ref but `main` without a go-ahead, merges and
   pushes `dev` at every milestone's close once the close gates pass, and
   `main` is merged from `dev` by the operator
   (`docs/rules/rule-dev-branch.md`). **But nothing in the loop waits on it**: work finished,
   gated and committed on its branch is `done`, and there is no
   `awaiting go-ahead` outcome. Unpushed branches accumulate; the loop
   keeps moving.
4. `intermediary-agent` reports the task's outcome — done, blocked,
   failed, or no task found — back to the loop driver.
5. **If the task turned up unscoped work** — a fix that needs its own
   review cycle, a measurement `ck-tester` should run separately, a
   question that names an `Open Decision` — `intermediary-agent` does
   not absorb it into the current task. It writes what it found and why
   into the owning doc under `docs/` (per "Documentation" above), states
   the follow-up as one or more subtasks pointing at that doc, and hands
   them to `reporter-agent` along with the iteration's other output.
5b. **If verification refuted the premise the plan rested on**,
   `intermediary-agent` states the re-plan in the same iteration — which
   tasks are now wrong, and what replaces them — and hands it to
   `reporter-agent` with the rest of the iteration's output. It does not
   leave a disproved task standing for a later iteration to build.
6. `reporter-agent` syncs the task outcome, checks that any doc update
   the task claimed is actually there, enqueues the handed-off subtasks
   into cws **under the same `milestone_id`**, and applies any handed-off
   re-plan with `PATCH {SERVER_URL}/tasks/{id}/`, then the loop returns to
   step 1. A subtask waits its turn like any other pending
   task — its `priority` places it, and it does not jump the queue or run
   inline in the iteration that raised it.
7. **The run ends when the milestone-scoped pending list is empty**, not
   when the global queue is. `intermediary-agent` then checks the
   milestone's criteria and reports what landed and what didn't; it does
   not fall back to the unfiltered queue looking for more work.

## What never changes

Identical to interactive use: Hard Invariants, `docs/rules/rules.md`,
the Session Workflow's four steps and their gates, the go-ahead
requirement before any push to `origin main`, Version Management, and the
worktree-and-commit-in-text convention. A task worked under workflow
mode that cannot pass `critics-developer` or `ck-tester` stops at
exactly the point an interactive session would stop, and says so in its
report to cws — it is never waved through because no human was
watching.

## The cws surface the loop uses

`GET {SERVER_URL}/help` describes the server; the endpoints and
conventions the loop rests on are these.

- **Creating tasks.** `POST {SERVER_URL}/tasks/` takes `version`,
  `title`, `content`, `type`, and optionally `derived_from` (a parent
  task id, checked app-side — KDS has no self-referencing FK),
  `milestone_id` (an engine-enforced FK — 400 if it doesn't exist) and
  `priority` (an integer with **no server-fixed direction**, hence this
  file's lower-runs-first convention). That is what both the planning
  iteration and `reporter-agent`'s subtask enqueue call.
- **Updating a milestone.** `PATCH {SERVER_URL}/milestones/{id}/` writes
  only the fields present, so advancing `state` alone restates nothing
  else.
- **The instruction-file tasks have real `/tasks/{id}` rows**, because
  iteration 1 registers them, so recording their outcome is the ordinary
  `POST /tasks/{id}/results/` — not an issue-shaped workaround. Issues
  (`POST /issue/{project}/`) mean what `reporter-agent` always used them
  for: problems the work surfaced.
- **Editing a task in place.** `PATCH {SERVER_URL}/tasks/{id}/` writes
  only the keys present (an explicit `null` clears a nullable column, and
  `raised_at`/`last_shipped_at`/`claimed_by`/`claimed_at` are refused by
  name). That is what makes the re-plan under "What the loop optimizes
  for" an operation and not an intention: a task whose premise this
  iteration disproved gets its `content` and `priority` rewritten rather
  than left to be built as planned. `reporter-agent` makes the call, per
  the split — `intermediary-agent` decides the re-plan, the reporter
  tells cws.

**Phases.** `intermediary-agent` cuts a milestone into phases before
tasks, and **the phase — not the task — is the unit the target project's
own development process wraps**: one working context per phase, the
per-step gates per task, the landing gates at the phase's last task.
**The phase's work is committed on its branch at the end of every
iteration and the loop moves straight on**: only the push to
`origin main` waits for the operator (and workflow mode never makes it:
its milestones land on `dev`, `docs/rules/rule-dev-branch.md`), and waiting for it is not something
the loop does — an uncommitted phase left behind while the next iteration
opens a different working context is stranded work, which is the failure
this rule exists to prevent. cws has no phase entity, so a phase is a
convention carried in `priority` — phase N owns the band
`N*100`…`N*100+99`, which composes with the loop's existing lower-runs-
first order and needs no second field. A phase may be a single task.
`intermediary-agent.md` states the procedure; this file states that the
base process is applied at phase granularity rather than per task.

**The `state` column.** A task carries a workflow state — `init`,
`pending`, `inprogress`, `done`, `blocked`, `cancelled` — moved only by
`POST /tasks/{id}/state/`, since a transition is not a field edit and
`POST /tasks/` and `PATCH` both refuse it. The loop's contract: **claim
first, then `inprogress`, before any work** (the claim can lose a race
and the state call cannot, so setting the label first would mislabel
another session's task), and a **terminal state in the same breath as the
result**, never a finished task left at `inprogress`. Note that
`GET /tasks/?pending=true` is the *timestamp* derivation and
`state=pending` is this column — two different things that read alike.

**The claim lease.** `POST /tasks/{id}/claim/` and `/release/`, an
exclusive 30-minute lease so two sessions can't work one task at once,
with `GET /tasks/?claimable=true` as its advisory filter.
`intermediary-agent` claims at the moment work starts, not at pick
time, and then sets `inprogress` (the `state` column above); a result is
a finished signal that drops the task out of the pending list, so it is
never posted mid-work. Re-claiming refreshes the lease, which a task outrunning
30 minutes must do or be stolen; reporting a result releases the lease on
its own.

## Stopping and resuming a run

Workflow mode is meant to run unattended, not irreversibly. A run is
**halted, never abandoned**: an abandoned loop leaves a task at
`inprogress` that nothing clears, a claim lease held by a dead session,
and possibly uncommitted work in a phase worktree that is on no branch.
A halt stops the driver first (so no wakeup lands on top of the
wrap-up), settles the task in flight to a terminal state and releases its
lease, verifies every phase worktree is committed, syncs through
`reporter-agent` with the milestone id and the fact that this is a halt —
so a stopped run and a finished one do not read alike — and **prints the
whole run's work log into the main session**, which is the one place it
would otherwise be lost, since a subagent's report is never shown to the
user. It does not push and does not delete worktrees; those stay separate
decisions, and the second belongs to `worktree-safe-exit`.

A stopped run is resumed by **adopting the existing milestone** rather
than planning a second one — **a duplicate milestone is permanent, since
cws has no delete endpoint, and it splits the queue so neither half ever
reads as finished.** Resumption repairs what the stop left: an
`inprogress` task whose lease has expired goes back to `pending`, while
one whose lease is still live belongs to another session and is not
touched at all. One gap the queue cannot see on its own is surfaced
rather than retried: **a `blocked` task is excluded from every
`pending=true` fetch**, because it was reported against, so a milestone
can read as finished with blocked work still in it. Those are listed and
asked about; a task blocked for a real reason and retried automatically
is a loop.

## Open

The decisions here are unrecorded in this file: the doc-trail check's
depth (today it reads as file-and-section), who pushes the accumulated
branches and on what cadence, whether loop-driven worktrees carry a
marker beyond "name it for the work", and how a task that names an
`Open Decision` is reported.
