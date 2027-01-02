# The rules of TXN-AC-001-S5's runs, written before the timed runs and after a smoke of one short round

2026-12-31. `A`: `93590eb3e`, the commit the milestone was cut from. `A2`: the same file again, the noise floor. `B`: `9243e9461`, S4, whose
build inputs are the closing commit's. The driver is `tools/txn_ac_001_close.py`; C01 and C02 are `tools/key_ab_001_close.py`'s cells.

**Method**: `DEV-TMPFS` for every cell, CLA's proposal, adopted under auto gate (runner run 1798737023713), not the operator's. What the milestone
adds to a statement that asks for no advisory lock is CPU, and `bench/README.md` reads such a cost where CPU binds. No sync cost is read here.

**H4** (`oltpc`). C01 and C02, templates `mixed`, 6 rounds; and both again with `--templates off`, 4 rounds, where each statement passes the
dispatcher by itself. The unit is a load, one server process; both commits open one loaded volume. A cell is **refuted** where `B`'s median over
its loads lies outside the spread, minimum to maximum, of the `A` and `A2` loads together, on the losing side, in throughput or in a transaction type's
p50 or p99: the order's words, "leaves the spread". Delivery is left out, its latency a deferred queue's. Under that, a one-sided permutation below 0.01
is a **stated cost** and refutes nothing. There are 36 such figures over the four cells (9 each), so one chance reading is expected in few of them and
none is waved off as chance: a refuted figure is a red gate, looked into and run again under a rule written before that run.

**H4, second half** (`quiet`): 2,000 transactions of one session a line. Refuted where one that locks and reads leaves a group commit, or moves the
log's end further than one that only reads.

**One key** (`contend`), `B` alone, 2 rounds and the sampled one: a description, no gate, but for one figure: **a lost update in any cell under
the lock is a red gate** (H1). Q4 asks whether 1,000 ms stands: read from the refusals and the time of a whole transaction at 200, 1,000 and
10,000 ms with 50 ms of work under the lock.

**ASH**: one more round of each part, last, at 10 Hz, reported apart and in no median.

**Budget**: 80 minutes for the close, builds and smoke (about 10 minutes) inside it.

**Amendment after the review of the driver, written while `oltpc` ran and before `contend` began; no figure of either had been read but the smoke's.** `contend` now keeps
the age of each transaction still refused when its cell ended, since the time of the finished ones alone flatters a short bound: Q4 is read from the finished
count, the fewest a session finished and the dropped, beside the time. `sys.lock_waits` is read by core. Under `REPEATABLE READ` a stale view would be refused
first-updater-wins and not lose an update, so **a refusal in an `advisory-rr` cell that is not the lock's bound is a red gate too**. `row`'s wait ends at the 1 s
fault net, no setting of this order, and it sends one statement fewer than the lock's shapes.
