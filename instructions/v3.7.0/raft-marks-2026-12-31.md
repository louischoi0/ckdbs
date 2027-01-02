# Raft marks - 2026-12-31

The operator's words of 2026-12-31 (KST), recorded in English. Sections are
appended as words arrive.

## 1. HA-AA-001: Q0 and Q5 marked, and the standby made a replica with two options

| | |
|---|---|
| **Context** | In a Claude Code session beside the milestone runner. The operator asked why HA-AA-001 had stopped, then what it is for. CLA answered from the order and its S0 census on `wf-ha-aa-001` at `1d1e956f1`, and proposed Q0 and Q5 as the order's §4a has them |
| **Words** | Given in Korean and rendered here: *"How about making the standby server a read replica, so that read queries are possible, and setting whether the standby goes up to be the main one or not by a separate option?"*; then, to CLA's question whether to approve Q0 and Q5 as proposed and to add the replica and the sequence HA-AB, HA-AD to the order, *"Yes, approve it, and add the replica concept and the sequence to the order"* |
| **Mark** | `[operator]` **Q0**: S1 to S3 are opened. **Q5** `[quiet-wrong]`: (a) as amended, page 0's anchor computed from the standby's own state. **The standby is a replica**, reads and promotion each an option of its own. **The sequence**: HA-AA-001, HA-AB (the log's tail shipped), HA-AD (reads) |
| **CLA's reading** | `[design]` (i) the promotion option is an eligibility: `PROMOTE` stays the operator's act, and nothing promotes itself; (ii) reads are refused by name in HA-AA-001, whose rules are otherwise unchanged; (iii) what HA-AD must answer is listed in the order's §0.1 and none of it is proven |
| **Does not settle** | HA-AA-001-Q1 to Q4, Q6, Q7 and Q9; the two questions under §4a's table; the options' names and defaults; when the runner starts S1; HA-AB and HA-AD, neither written |
| **Not done** | nothing built; no suite executed; nothing measured; no `critics-developer` review |
| **Recorded at** | this file; the order (status, §0.1, §2.1, §2.3, §4a, §6, its log); `instructions/milestones.md`; `index.md` |
