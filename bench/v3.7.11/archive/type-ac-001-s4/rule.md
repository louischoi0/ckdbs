# The rule of TYPE-AC-001-S4's run, written before any timed run

One binary, `server-s4`: `211d3401d` with S4's engine change (an `UPDATE` reads no vector its SET list does not).
The driver is `tools/type_ac_001_s4.py`.

**Method**: `DEV-TMPFS`, CLA's proposal, adopted under auto gate (runner run 1798811016021), not the operator's. The data file is on the NVMe, so the
cold cells read it. No sync cost is read; the log's bytes an operation are kept beside each cell, since a real device would price them.

**The bar** (Q10 (a)). The ratio is in-row throughput over out-of-row, a pair a round, the median over the timed rounds. An N **holds** where the ratio is 0.90 or more in all
four gate cells: `get` and `other`, each warm and cold. The boundary is the largest N that holds with every smaller N tested. `get` names every column but the vector: it is the keyed read the row's place can cost.

**Cold** means a leaf in the pool in neither place, so that each operation reads one. **`tight`** is the state between, a pool that holds one place's leaves and not the other's. It is
what the in-row place costs in memory, its size set by the pool chosen, so it is described beside the verdict and is not in the bar.

**Rounds**: two timed and one under ASH at 10 Hz, the last, in no median. **Where a gate cell's two pairs stand on both sides of 0.90, or its median is within 0.02 of it**, that cell is run again for four
more timed rounds at that N, and the median of all its timed pairs is the figure. Nothing else is run twice.

**Cuts, to fit the stage's 25 minutes**: `other` warm runs 10 s at a 10 s checkpoint interval where the default is 15 s, after 3 s untimed that pay each page's first image since the mount, so page images are 1.5 times as dense as by default, which counts against the row;
two timed rounds; `range` and the spilling update are not run cold.

**What the smoke showed before this** (40,000 rows, N 384, the engine before the change): `get` warm 200,962 tps in the row against 215,343; `other` warm 119,693 against 156,848, where the
out-of-row form also read its vector. So the change can only move the bar against the row.

**`before`**: `211d3401d`'s own binary beside `server-s4`, `other` out of row, for what the change gives. No gate.

**After the review and before any timed run.** The cold keys were one ring that all sessions walked, and a session that came upon another's leaves hit the pool, in the out-of-row place alone: a model of it
read in/out at 0.47 to 0.65 with nothing of the engine in it. Each session has its own blocks now. The states' two places run next to each other, and `other` warm has its untimed 3 s. A cold gate cell is **read only where
its device reads an operation are 0.9 or more in both places**; one that is not is no reading, and is said to be.
