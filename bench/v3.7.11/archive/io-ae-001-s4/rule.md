# IO-AE-001-S4's reading rule, written 2027-01-01 05:23 (KST), after a smoke run of 0.7 s slices and before the first measured slice

From the order's §4a (S2's marks). A pair is two arms of one round at one K.
A pair is **valid** when neither side has a batch unsent (the writer's), an
error or a wrong reply. Reads on a core are `reads_on_a_core`: `io.page_read` +
`io.var_heap_read` less both kinds of park, divided by the writer's batches.

1. **The first bar** (the verb stays): W10 against O10 at K = 64. The first
   three valid pairs in round order decide: in each, W10's writer p50 is at most
   0.95 of O10's, and its reads on a core a batch at most half. The other valid
   pairs are listed and, where one disagrees, named beside the verdict. Fewer
   than three valid pairs: no verdict, the cell is run again.
2. **The neighbours**: the point readers' p50 at K = 8, W10 against A (paced)
   and TW against TA (back to back), pair by pair. A pair whose base stalled is
   void and named: a base point p50 above 3 times the median of its arm's.
   Worse means above 1.05. **Worse in any valid paced pair** is the verb's cost,
   and the default budget goes below it. Whether a lower budget removes it is
   read in the probe mount.
3. W100 against O100 at K = 64 says whether the verb's gain outlasts a lead in
   which one `SELECT` has the time to read the keys in turn. It decides nothing.
4. **The budget** (probe build): the smallest whose W10 at K = 64 gives a
   writer's p50 within 5 % of the largest's by the median of the rounds, and TW
   at K = 8 the same in batches a second. Above 64 is read only at TW.
5. **The heat** (probe build): usage 0 is taken only if it is no worse in
   `warm_pages_untouched` and the writer's p50 and better in the point readers'
   p50, by the medians; else 1 stays (Q6 (a)).
6. `/g` (a commit that waits for its sync) is a diagnostic: reported, no bar.
7. p99 is reported and decides nothing: S1 showed stalls on every arm.

## Amended 2027-01-01 05:40 (KST), after the main mount and three rounds of the probe mount, before the gated mount

The main mount's probe read 88.8 us, the probe mount's 46.4, S1's 47.5 to 49.1:
the rig takes its first probe as the rested one, so the main mount was not gated
at all, and every lead in it, 10 device reads, was twice as long. Rules 1 and 2
(paced) are therefore read from a third mount, clean binary, gated on 48 us, of
O10 and W10 at K = 64 and A and W10 at K = 8, four rounds, whatever it shows. The
main mount's figures are printed beside it as `DEV-ASIS`. In the probe mount
W10's reads on a core at K = 64 are about half of what S1's O10 left, so
rule 1's second half is open and may fail.
