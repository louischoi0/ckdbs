# TMPL-AA-001: the archive's whole-Delivery template, handed over (R6)

The perf archive's driver change is the archive's own commit (TMPL-AA-001
R6); this document hands it the body this order's tree runs as the suite
cell `TemplateCarriageRigTest.TheWholeDeliveryDeliversEachOrderOnceOnTwoCores`
(`tests/template_carriage_rig_test.cpp`, two cores). Nothing here is built
in the archive. Read against `db-perf-archive` at `01a29ad`
(`harness/oltpc/src/oltpc.rs`, `harness/oltpc/src/tmpl.rs`) `[source-read]`.

## 1. The template

Keys as the driver builds them: `d_key = w*100 + d`, `o_key =
d_key*10^7 + o`, `ol_key = o_key*100 + n`, so district `d`'s window of
`oc_new_order` is `[w*10^9 + d*10^7, w*10^9 + d*10^7 + 9999999]`. A
compared value that begins with `(` is a scalar subquery to the grammar,
so the bounds are written without one. Fifty statements and thirty
carried names, inside `template_catalog.hpp`'s 64 and 32.

```sql
CREATE TEMPLATE oc_dlw (w int64, car int64) AS
  SELECT no_key INTO $ok1 OPTIONAL FROM oc_new_order
    WHERE no_key >= $w * 1000000000 + 10000000 AND no_key <= $w * 1000000000 + 10000000 + 9999999
    ORDER BY no_key LIMIT 1 FOR UPDATE;
  DELETE FROM oc_new_order WHERE no_key = $ok1;
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok1 RETURNING o_c_key INTO $c1;
  UPDATE oc_order_line SET ol_delivery_d = 3000000
    WHERE ol_key >= $ok1 * 100 AND ol_key <= $ok1 * 100 + 99 RETURNING SUM(ol_amount) INTO $amt1;
  UPDATE oc_customer SET c_balance = c_balance + $amt1, c_delivery_cnt = c_delivery_cnt + 1
    WHERE c_key = $c1;
  SELECT no_key INTO $ok2 OPTIONAL FROM oc_new_order
    WHERE no_key >= $w * 1000000000 + 20000000 AND no_key <= $w * 1000000000 + 20000000 + 9999999
    ORDER BY no_key LIMIT 1 FOR UPDATE;
  DELETE FROM oc_new_order WHERE no_key = $ok2;
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok2 RETURNING o_c_key INTO $c2;
  UPDATE oc_order_line SET ol_delivery_d = 3000000
    WHERE ol_key >= $ok2 * 100 AND ol_key <= $ok2 * 100 + 99 RETURNING SUM(ol_amount) INTO $amt2;
  UPDATE oc_customer SET c_balance = c_balance + $amt2, c_delivery_cnt = c_delivery_cnt + 1
    WHERE c_key = $c2;
  SELECT no_key INTO $ok3 OPTIONAL FROM oc_new_order
    WHERE no_key >= $w * 1000000000 + 30000000 AND no_key <= $w * 1000000000 + 30000000 + 9999999
    ORDER BY no_key LIMIT 1 FOR UPDATE;
  DELETE FROM oc_new_order WHERE no_key = $ok3;
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok3 RETURNING o_c_key INTO $c3;
  UPDATE oc_order_line SET ol_delivery_d = 3000000
    WHERE ol_key >= $ok3 * 100 AND ol_key <= $ok3 * 100 + 99 RETURNING SUM(ol_amount) INTO $amt3;
  UPDATE oc_customer SET c_balance = c_balance + $amt3, c_delivery_cnt = c_delivery_cnt + 1
    WHERE c_key = $c3;
  SELECT no_key INTO $ok4 OPTIONAL FROM oc_new_order
    WHERE no_key >= $w * 1000000000 + 40000000 AND no_key <= $w * 1000000000 + 40000000 + 9999999
    ORDER BY no_key LIMIT 1 FOR UPDATE;
  DELETE FROM oc_new_order WHERE no_key = $ok4;
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok4 RETURNING o_c_key INTO $c4;
  UPDATE oc_order_line SET ol_delivery_d = 3000000
    WHERE ol_key >= $ok4 * 100 AND ol_key <= $ok4 * 100 + 99 RETURNING SUM(ol_amount) INTO $amt4;
  UPDATE oc_customer SET c_balance = c_balance + $amt4, c_delivery_cnt = c_delivery_cnt + 1
    WHERE c_key = $c4;
  SELECT no_key INTO $ok5 OPTIONAL FROM oc_new_order
    WHERE no_key >= $w * 1000000000 + 50000000 AND no_key <= $w * 1000000000 + 50000000 + 9999999
    ORDER BY no_key LIMIT 1 FOR UPDATE;
  DELETE FROM oc_new_order WHERE no_key = $ok5;
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok5 RETURNING o_c_key INTO $c5;
  UPDATE oc_order_line SET ol_delivery_d = 3000000
    WHERE ol_key >= $ok5 * 100 AND ol_key <= $ok5 * 100 + 99 RETURNING SUM(ol_amount) INTO $amt5;
  UPDATE oc_customer SET c_balance = c_balance + $amt5, c_delivery_cnt = c_delivery_cnt + 1
    WHERE c_key = $c5;
  SELECT no_key INTO $ok6 OPTIONAL FROM oc_new_order
    WHERE no_key >= $w * 1000000000 + 60000000 AND no_key <= $w * 1000000000 + 60000000 + 9999999
    ORDER BY no_key LIMIT 1 FOR UPDATE;
  DELETE FROM oc_new_order WHERE no_key = $ok6;
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok6 RETURNING o_c_key INTO $c6;
  UPDATE oc_order_line SET ol_delivery_d = 3000000
    WHERE ol_key >= $ok6 * 100 AND ol_key <= $ok6 * 100 + 99 RETURNING SUM(ol_amount) INTO $amt6;
  UPDATE oc_customer SET c_balance = c_balance + $amt6, c_delivery_cnt = c_delivery_cnt + 1
    WHERE c_key = $c6;
  SELECT no_key INTO $ok7 OPTIONAL FROM oc_new_order
    WHERE no_key >= $w * 1000000000 + 70000000 AND no_key <= $w * 1000000000 + 70000000 + 9999999
    ORDER BY no_key LIMIT 1 FOR UPDATE;
  DELETE FROM oc_new_order WHERE no_key = $ok7;
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok7 RETURNING o_c_key INTO $c7;
  UPDATE oc_order_line SET ol_delivery_d = 3000000
    WHERE ol_key >= $ok7 * 100 AND ol_key <= $ok7 * 100 + 99 RETURNING SUM(ol_amount) INTO $amt7;
  UPDATE oc_customer SET c_balance = c_balance + $amt7, c_delivery_cnt = c_delivery_cnt + 1
    WHERE c_key = $c7;
  SELECT no_key INTO $ok8 OPTIONAL FROM oc_new_order
    WHERE no_key >= $w * 1000000000 + 80000000 AND no_key <= $w * 1000000000 + 80000000 + 9999999
    ORDER BY no_key LIMIT 1 FOR UPDATE;
  DELETE FROM oc_new_order WHERE no_key = $ok8;
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok8 RETURNING o_c_key INTO $c8;
  UPDATE oc_order_line SET ol_delivery_d = 3000000
    WHERE ol_key >= $ok8 * 100 AND ol_key <= $ok8 * 100 + 99 RETURNING SUM(ol_amount) INTO $amt8;
  UPDATE oc_customer SET c_balance = c_balance + $amt8, c_delivery_cnt = c_delivery_cnt + 1
    WHERE c_key = $c8;
  SELECT no_key INTO $ok9 OPTIONAL FROM oc_new_order
    WHERE no_key >= $w * 1000000000 + 90000000 AND no_key <= $w * 1000000000 + 90000000 + 9999999
    ORDER BY no_key LIMIT 1 FOR UPDATE;
  DELETE FROM oc_new_order WHERE no_key = $ok9;
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok9 RETURNING o_c_key INTO $c9;
  UPDATE oc_order_line SET ol_delivery_d = 3000000
    WHERE ol_key >= $ok9 * 100 AND ol_key <= $ok9 * 100 + 99 RETURNING SUM(ol_amount) INTO $amt9;
  UPDATE oc_customer SET c_balance = c_balance + $amt9, c_delivery_cnt = c_delivery_cnt + 1
    WHERE c_key = $c9;
  SELECT no_key INTO $ok10 OPTIONAL FROM oc_new_order
    WHERE no_key >= $w * 1000000000 + 100000000 AND no_key <= $w * 1000000000 + 100000000 + 9999999
    ORDER BY no_key LIMIT 1 FOR UPDATE;
  DELETE FROM oc_new_order WHERE no_key = $ok10;
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok10 RETURNING o_c_key INTO $c10;
  UPDATE oc_order_line SET ol_delivery_d = 3000000
    WHERE ol_key >= $ok10 * 100 AND ol_key <= $ok10 * 100 + 99 RETURNING SUM(ol_amount) INTO $amt10;
  UPDATE oc_customer SET c_balance = c_balance + $amt10, c_delivery_cnt = c_delivery_cnt + 1
    WHERE c_key = $c10;
END
```

## 2. What the driver does with it

- **One `CALL oc_dlw(w, carrier)` a Delivery**, in place of
  `delivery_call`'s pre-reads (`oldest_timed`, `o_cust`, `ol_sum`) and
  its ten `oc_dl` calls: no snapshot pre-read, and no lost race to read
  again - a second Delivery of the same district waits for the first's
  decide and takes the next order (H2; `txn.md` §5).
- **Skipped districts** (TPC-C 2.7.4.2) are read from the reply's
  ` skipped=<k>` token: each empty district skips its four writes, so the
  districts skipped are `k / 4`.
- **A refusal** is the whole Delivery's, rolled back: `TXN_CONFLICT` (the
  claim-first re-run's second loss, `txn.md` §5) is retryable and re-run
  whole; nothing else is expected.
- **The mode** is a new one beside `mixed` (Q7 (b), adopted on the
  operator's standing go-ahead of 2026-12-09): `mixed` keeps its present
  Delivery, so the ceiling target's figure against `PGS-0004` keeps its
  meaning until the operator says otherwise.
- **Other engines** keep their explicit Delivery: the form is this
  engine's grammar (`OPTIONAL`, `RETURNING SUM ... INTO`), and the archive
  does not change one engine's schema or transaction for another.

## 3. What it measures (H3, H4)

H3 and H4 are read in that mode against `mixed`, both arms in one window,
at C02 and C01 (Q6 (a)); `sys.lock_stats` hold time by transaction type
and `call_yields_to_durable_commit`'s yields beside them (H4).
