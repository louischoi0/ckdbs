# TXN-AA-001-S4 - the hold, on paper: FS's cell proposed as C02, and the template's statement order as the driver's change

Candidate C4 of `workorder-txn-aa-001-what-a-contended-row-waits-for.md`
(§2, §6 S4). Written by CLA in workflow mode (runner run 1796544601730) on
worktree `wf-txn-aa-001` from `21f6cfdc5` (`v3.6.18-12-g21f6cfdc5`),
documents only. **Nothing was built, run or measured for this file.** The
driver is the perf archive's (`~/workspaces/db-perf-archive`), read at
`3f6307c`; this order does not change it (the order's §7), so every change
to it below is a `[design]` written for the archive's owner.

Tags: `[source-read]` read in the tree at `21f6cfdc5` or in the archive at
`3f6307c`, with `path:line`; `[measured]` quoted, with its file;
`[derived]` arithmetic over quoted figures; `[design]` CLA's, unbuilt;
`[assumed]` unverified.

## 0. The reading

1. **Q4 (b): FS's cell is C02**, run by the archive's harness on the
   measurement host - a proposal to FS's order, which stays unopened.
   CLA's proposal, adopted under auto gate (runner run 1796544601730).
2. **The driver's change is "the hot row last" in Payment**, in both of
   its forms and on every engine alike: the customer, the history row and
   the customer's read first, then the district's `d_ytd`, then the
   warehouse's `w_ytd` last. The warehouse and district names the history
   row needs, which today come back from the two `UPDATE`s, are passed in
   by the driver, which reads them once: no statement of the mix writes
   them.
3. **A second arm, NewOrder's stock first**, moves the stock updates ahead
   of the district bump; it shortens the district's hold by a line's
   `UPDATE` a line. FS-S5's "new order's district bump cannot move" holds
   for the bump's place before the inserts, not before the stock.
4. **Neither arm builds anything in the engine**, and neither is measured
   here (R2): each is a harness arm, opt-in by name (FS-R6), read at C02 by
   the archive's interleaved A/B.

## 1. Q4 - FS's cell

`[source-read]` FS (`workorder-fs-hot-row-hold.md`, written 2026-12-01, not
opened) reads the hold at scenario 5 of `tools/eqbench` (FS §0, FS-Q5): 8
and 32 warehouses, 8 and 32 terminals, `cores = 4` and 16, the hot rows the
8 `w_ytd` rows and the 80 district rows.

`[measured]` C02 (`scenarios/C02.json` in the archive; the census §1) is
one warehouse, 16 terminals, `cores = 8`, `group`, Payment 43 % and
NewOrder 45 % of the mix: **one warehouse row through which 1,422 Payments
a second pass** (`DBC-C02-ICR-KDS-0013` rep 1, the census §6), against
PostgreSQL about 95,000 NOPM `[operator]`.

**CLA's proposal: (b)**, for these reasons:

- **C02 is the cell with a reading of the hold.** The C02 lever record
  (`c02-engine-levers-2026-12-05.md` §4.2, HOT-1) already measured the
  warehouse row from the `lock_waits` rings of four runs: 4.56 parks and
  2.515 ms a Payment, two thirds of the wait in parks of 1 ms or more
  against 240 to 380 us of own work. Scenario 5 has no such reading.
- **C02 is the cell the operator compares against PostgreSQL** (the
  census §1); scenario 5's PostgreSQL floor is on 18.7 and 8 P-cores
  (FS §0), the archive's on 17.
- **The archive's harness already reads what FS-S1 asks**: `sys.meta`,
  `sys.wait_stats` and the statement statistics as deltas over the
  measured window (the census §1), and the `lock_waits` ring.

What (b) leaves of FS, for its opening (not decided here):

- FS-Q5's cells become C02 at `cores = 8` with the archive's repetitions;
  FS-Q1's 32-warehouse PostgreSQL cells fall away.
- FS-R7 (a round trip added) stands as written; at C02 the two write
  transactions run as `CALL`s (`harness/oltpc/src/tmpl.rs:63-71`,
  `Mode::Mixed`), so the client's part of the hold is one round trip a
  call, and FQ's lever is already in the cell.
- FS-S1's 19 fault-net waits were scenario 5's (rB4); at C02 the net's
  endings are read as they come.
- FS-S2's accounting (FS-Q2) is unchanged by the cell.

`[assumed]` That the measurement host runs FS's S1 line and S2's
accounting under the archive's harness without a harness change beyond
reading the new column: unverified until FS opens.

## 2. The hot row last - Payment

### 2.1 What the driver does today

`[source-read]` The template form (`harness/oltpc/src/tmpl.rs:115-121`),
the form C02 runs (`Mode::Mixed` covers `payment`, `:63-71`):

```
UPDATE oc_warehouse SET w_ytd = w_ytd + $amt WHERE w_id = $w RETURNING w_name INTO $w_name;
UPDATE oc_district SET d_ytd = d_ytd + $amt WHERE d_key = $dk RETURNING d_name INTO $d_name;
UPDATE oc_customer SET c_balance = ... WHERE c_key = $ck;
INSERT INTO oc_history VALUES ($hid, $ck, $dk, 2000000, $amt, SUBSTRING($w_name || '    ' || $d_name, 1, 24));
SELECT c_first, ..., c_balance FROM oc_customer WHERE c_key = $ck;
```

The explicit form (`harness/oltpc/src/oltpc.rs:770-797`) runs the same
order: `w_ytd`, `w_get`, `d_ytd`, `d_get`, the customer's read and
update, the history insert. The SQL Server form
(`harness/oltpc/src/tmpl.rs:186-197`) is the same order again.

`[source-read]` At `group` the claim on the warehouse row is released at
the commit record's append (`src/txn/manager.cpp`, `FinishCommitBody`; the
census §6), so the hold is from statement 1's claim to the call's end:
four more statements, and every park among them.

### 2.2 The change `[design]`

The template form, one parameter added (`hd`, the history row's data,
`varchar(24)`), the two carried names gone:

```
CREATE TEMPLATE oc_pay (w int64, dk int64, ck int64, amt int64, hid int64, bc varchar(100), hd varchar(24)) AS
  UPDATE oc_customer SET c_balance = ... WHERE c_key = $ck;
  INSERT INTO oc_history VALUES ($hid, $ck, $dk, 2000000, $amt, $hd);
  SELECT c_first, ..., c_balance FROM oc_customer WHERE c_key = $ck;
  UPDATE oc_district SET d_ytd = d_ytd + $amt WHERE d_key = $dk;
  UPDATE oc_warehouse SET w_ytd = w_ytd + $amt WHERE w_id = $w;
END
```

- The driver's call site (`tmpl.rs:292`, `p("oc_pay", 6)`) takes 7
  parameters; `hd` is `SUBSTRING(w_name || '    ' || d_name, 1, 24)`
  built from names the driver reads once a warehouse and district at its
  start, as the explicit form builds `h_data` today (`oltpc.rs:794-795`).
- The explicit form moves `w_ytd` and `d_ytd` to just before `COMMIT`, in
  that same order (district, then warehouse), and reads `w_get` and
  `d_get` first, unlocked.
- The SQL Server form follows the template form (FS-R3: every engine
  alike).
- The arm is opt-in by name (FS-R6): a harness flag, the default order
  unchanged.

### 2.3 Why the results do not change

- **The names are never written.** `[source-read]` No statement of the
  archive's harness assigns `w_name` or `d_name`: every occurrence in
  `harness/oltpc/src/` is a `SELECT`, a `RETURNING` or the `@w_name =
  w_name` read in the SQL Server form's `SET` (`tmpl.rs:116-119`, `:189-194`,
  `oltpc.rs:343-345`, `:773-795`). A value read once at the driver's
  start is the value statement 1 returns today - the same argument the
  driver already makes for the customer's name (`oltpc.rs:756-757`).
  **This is why `hd` is a parameter and not a `SELECT ... INTO`**: a
  template refuses a carrying `SELECT` without `FOR UPDATE`
  (`docs/spec/template.md` GB-R1, `:320-327`), and with `FOR UPDATE` it
  would claim the warehouse row at the call's head again.
- **The two `UPDATE`s are increments**: `w_ytd + $amt` and `d_ytd + $amt`
  commute with every other statement of the call, which reads neither
  column. The consistency check `W_YTD = sum(D_YTD)`
  (`oltpc.rs:1424-1433`) holds after every committed Payment in either
  order.
- **No new deadlock class among the mix's transactions** `[derived]`, read
  from the statements of `tmpl.rs`: Payment then claims customer,
  district, warehouse, in that order, in every call; no other transaction
  of the mix writes `oc_warehouse`; NewOrder claims its district and then
  stock rows, and claims no customer; Delivery claims new-order, order,
  order-line and customer rows, and no district or warehouse. Two
  Payments take district and warehouse in the same order.
  **The one condition**: the two orders must not run side by side. A
  Payment of today's order (warehouse, then district) against one of the
  new order (district, then warehouse) is a deadlock cycle, the one the
  C02 lever record names for HOT-1's ordered variant. The arm switches
  both forms together, for the whole run.

### 2.4 Why the district before the warehouse

`[derived]` The Payment that parks on the warehouse row with the district
held keeps the district from that district's NewOrders for the park; one
that parks on the district with the warehouse held (warehouse last but
one) keeps the warehouse from every Payment of the instance, behind a
NewOrder that holds its district for its whole call (22 statements at
9.5 lines, the C02 lever record's HOT-2). At C02 the warehouse is the one
row every Payment passes and a district is a tenth of the traffic, so the
warehouse goes last: its hold becomes one `UPDATE` and the commit's
append, and the wait for it, the short one, is the one taken with
something held.

### 2.5 What it would gain - estimate only

`[measured]` The warehouse row today: 4.56 parks and 2.515 ms of wait a
Payment, 64.8 to 68.7 % of it in parks of 1 ms or more, 240 to 380 us of
own work against a hold of 477 to 669 us (`c02-engine-levers-2026-12-05.md`
§4.2, HOT-1).

Estimate: the warehouse hold falls from the call's four last statements
and their parks to one `UPDATE` and the commit's append, toward HOT-1's
240 to 380 us (basis: HOT-1's composition, which removes the parks under
the warehouse `U` as this order does for the statements before it;
confidence: low - the last `UPDATE` can still park on the warehouse with
the district held, which HOT-1's all-or-nothing claim does not, and the
district's wait rises by an amount not modelled).

### 2.6 Beside the engine's own levers

- **TXN-AB-001** (written, not opened) builds HOT-1, a `CALL` claiming its
  parameter-keyed rows at its head, all or nothing. With it, the order
  inside the body no longer decides what is held across a park; without
  it, the statement order is the only lever that shortens the hold and
  needs no engine change. The two are read separately: the driver arm on
  today's engine, then TXN-AB-001's switch with the default order.
- **S2's `lock_wake = first`** changes whom a release wakes, not how long
  the row is held; with the hot row last there are fewer waiters to wake
  at the warehouse row. The C02 A/B of S2 is read with the driver's
  default order, so the two readings do not mix.

## 3. NewOrder's stock first - a second arm `[design]`

`[source-read]` The template (`tmpl.rs:93-113`): the district bump
`d_next_o_id + 1 ... RETURNING d_next_o_id INTO $nx`, the order and
new-order inserts, then per line a stock `UPDATE ... RETURNING s_dist_NN
INTO $dI` and the order-line insert. The district's `U` is held across
3 + 2 x lines statements.

The change: the `lines` stock `UPDATE`s first, in their stock-key order as
today, then the district bump and the inserts. The stock updates carry
`$dI` forward and need neither `$nx` nor `$o`; the order-line inserts keep
their numbers.

- The district's hold falls by `lines` statements of 3 + 2 x lines (10 of
  23 at 10 lines) `[derived]`.
- **No new deadlock class** `[derived]`: stock rows are claimed in
  stock-key order by every NewOrder, and no other transaction of the mix
  writes `oc_stock`.
- `[assumed]` The unused item of TPC-C 2.4.1.5 (a stock key with no row,
  the business rollback) is refused as today, earlier in the call, with
  nothing of the district written; the KDS form's refusal path was not
  read for this file.
- Cost: the stock rows are held for the district's wait. At one warehouse
  the stock table is 100,000 rows; a stock row's contention is
  `[assumed]` small and is read at the A/B (`sys.lock_waits` by relation).

## 4. What the measurement host is asked to read

Each arm against the default order, interleaved, at C02 under the
archive's method, by `bench/README.md`'s bar (R3): NOPM; each transaction
type's p50 and p99; `app.lock_wait` a transaction and `sys.lock_waits` by
relation (warehouse, district, stock); the abort and fault-net counters;
the consistency checks of the run. Server CPU beside it, a diagnostic.
Until it is run: **"C02 A/B not executed"** (R2).

## 5. What is not verified

1. Every gain above; nothing was built or run.
2. That the archive's owner takes the arms (the order's §7: the driver is
   the archive's).
3. NewOrder's unused-item path under the stock-first order (§3).
4. FS's cells under (b), until FS opens (§1).
