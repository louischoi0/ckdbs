# Raft marks - 2027-01-01

The operator's words of 2027-01-01 (KST), recorded in English. Sections are
appended as words arrive.

## 1. IO-AE-001: `WARM` provided as an option, whether or not it shows an effect

| | |
|---|---|
| **Context** | IO-AE-001 had closed narrow on 2026-12-31: `WARM` built at `55edb2139`, short of the bar S2 had set for it to stay, and withdrawn by S5. The order's §4a left its return to the operator |
| **Words** | Given in Korean and rendered here, as the milestone runner's operator note carried them: *"IO-AE-001 provides an optimisation option, so even if it shows no effect, as long as there is no performance regression and no error it must be provided for use, optionally."* |
| **Mark** | `[operator]` **`WARM` is provided, optionally.** The two conditions are the operator's: no performance regression, and no error. This overrules S5's withdrawal, and S4's bar as the ground for it: no gain has to be shown |
| **CLA's reading** | `[design]` (i) *optionally* is two things: nothing happens unless a client sends a `WARM`, and the instance has a setting that is off until someone turns it on; (ii) the setting is `warm_keys_per_second`, 0 by default, up to 2,000: a rate, because a rate is what bounds a wrong ask's cost (S6's first gate); (iii) *no regression* is H7 and H4 at C01 and C02 against the opening commit; (iv) *no error* is the full suite, the simulator's corpus and a review; (v) what S1 and S4 measured is stated in the manual, the neighbours' worse p50 included |
| **Does not settle** | the setting's name, default and ceiling, each CLA's (the order's §4a, S6); the constants the warm is bounded by; IO-AE-002, not written |
| **Recorded at** | this file; the order (status, §4a, §5, S6's log); `instructions/milestones.md`; `index.md`; CN-1 §7 |
