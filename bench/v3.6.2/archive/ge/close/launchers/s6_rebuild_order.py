#!/usr/bin/env python3
"""GE-S6 stopped: the order rebuilt from HEAD's text - the Status line, section 5a's block, section 6's
note and the Stage log entry - and the two register rows set back to open. Reads before it writes."""
import subprocess
R = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge/"
B = "/home/ukjin/bench-runs/ge/bin/"


def head(path):
    return subprocess.run(["git", "-C", R, "show", "HEAD:" + path], capture_output=True, text=True, check=True).stdout


def rep(s, a, b):
    assert s.count(a) == 1, (s.count(a), a[:70])
    return s.replace(a, b)


path = "instructions/v3.2.0/workorder-ge-commit-wait-two-syncs.md"
s = head(path)
s = rep(s, """Status: **OPEN since 2026-12-02** on `wf-ge` from `5168f2ee3`
(`v3.6.2-16-g5168f2ee3`), in workflow mode under auto gate (runner runs
1796205396278, 1796205518960, 1796207403726 and 1796211050634): GE-Q0 resolved as the run's instruction,""",
        """Status: **OPEN since 2026-12-02, GE-S6 stopped 2026-12-02** (§9's Stage
log, "GE-S6 stopped"): the close's A/B reads a cost of GE-S1's counter at
4 cores by the rule written before it ran (server CPU an operation +2.3
and +2.9 %; `known-gaps.md` KG-510), the fix to try did not fit the
milestone's budget, and the stage waits for the operator's word (§5a,
"What CLA proposes"). GE-S0 to GE-S3 landed; GE-S4 and GE-S5 are not run. On `wf-ge` from `5168f2ee3`
(`v3.6.2-16-g5168f2ee3`), in workflow mode under auto gate (runner runs
1796205396278, 1796205518960, 1796207403726, 1796211050634 and 1796214805209): GE-Q0 resolved as the run's instruction,""")
s = rep(s, "## 6. Stages\n", open(B + "s6_block.md").read() + "## 6. Stages\n")
s = rep(s, """`relaxed`, and the one-core rate is down 26 %. **GE-S4 and GE-S5 are not
run; GE-S6 follows.**
""", """`relaxed`, and the one-core rate is down 26 %. **GE-S4 and GE-S5 are not
run; GE-S6 follows.**

After GE-S6's stop (§5a): GE-S6 is not landed. It is run again on the
operator's word - with the counter's layout changed, or as it is with the
cost accepted - and the close follows it.
""")
s = s.rstrip("\n") + "\n" + open(B + "s6_stagelog.md").read()
open(R + path, "w").write(s)

path = "instructions/milestones.md"
s = head(path)
a = "| GE | open | 2026-12-02 | 2026-12-02 | 2026-12-02 | - | n/a | - |"
assert s.count(a) == 1  # the row stays open; `last` is already the day
open(R + path, "w").write(s)

path = "instructions/v3.2.0/index.md"
s = head(path)
s = rep(s, "and CLA recommends an order of its own for the recycled-segment form, `[quiet-wrong]` at recovery. **Written 2026-12-02**",
        "and CLA recommends an order of its own for the recycled-segment form, `[quiet-wrong]` at recovery. **GE-S6 stopped** (the close; `bench/v3.6.2/results-ge-close-counter-overhead-v3.6.2-18-g3ddad5856.md`): GE-S1's counter against the opening commit reads +2.9 and +2.3 % of server CPU an operation at 4 cores in the two pairs planned, which the rule written before the run reads as a cost; three pairs added after it read -3.0, -3.1 and +4.5 % and do not clear it, one core shows none, and a layout candidate is read and not measured (KG-510). The fix did not fit the milestone's budget; **GE is not closed and waits for the operator's word** (the order's §5a). KG-498 and KG-499 restated, KG-506 to KG-510 added. **Written 2026-12-02**")
open(R + path, "w").write(s)
print("ok")
