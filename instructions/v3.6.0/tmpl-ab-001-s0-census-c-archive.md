# TMPL-AB-001-S0 census, appendix C - the perf archive read first (R10): its templates by statement kind, and what it has measured

Appendix to `tmpl-ab-001-s0-census.md`, whose §1 carries the consumer set. Written
2026-12-09 by a reading agent of the S0 session and kept as it reported,
but for this header and for its sections 0 and 3 (the host's state and the
archive's queue while it was read), which are left out here: what of them
bears on S0's measurement is in the results file
(`bench/v3.6.28/results-tmpl-ab-001-s0-premise-v3.6.28-5-g55f069866.md`).

Read-only census of `/home/ukjin/workspaces/db-perf-archive`, in its main checkout at `c52b168`
(`git log`: "Queue: KDS-v3.6.22-AA then KDS-v3.6.28-AB in C02, 3 reps each, from 12:20 KST").
Nothing in that repository was edited, built or run; no fetch. Processes were listed with `ps` only.

Conventions in this file:

- `[source-read]` = read in a file, cited `path:line` (paths relative to the archive root unless absolute).
- `[measured]` = a figure another party measured, read from the archive's case or raw file. A JSON case file is
  cited by path and key (a line number in a 1 MB one-line-per-key JSON carries nothing); every such figure was
  extracted by a throwaway `python3 -I` reader over the file, not copied by hand.
- `[computed]` = arithmetic by CLA over cited figures. `[assumed]` / `unverified` = not checked.
- The host's clock is EST (UTC-5). Every time below is converted to KST.
- The archive's metric names: NOPM (NewOrders a minute) and TPM (all five types a minute); it does not use "tpmC"
  (`README.md:110`).

---

## 1. The templates (consumer bodies)

### 1.1 Modes and coverage

`--templates off|only|only-dlw|mixed` (`harness/oltpc/src/tmpl.rs:3-11`, parse at `:56-64`, default `off` at
`harness/oltpc/src/main.rs:94`). Coverage is `Mode::covers` (`tmpl.rs:75-81`):

| mode | NewOrder | Payment | OrderStatus | Delivery | StockLevel |
|---|---|---|---|---|---|
| `off` | explicit | explicit | explicit | explicit | explicit |
| `mixed` | CALL (5..14 lines; 15 lines explicit) | CALL | explicit | explicit | explicit |
| `only` | CALL (same) | CALL | CALL `oc_os` after 2-3 client pre-reads | 10 x CALL `oc_dl` (one a district), 3 client pre-reads each | CALL `oc_sl` after 1 pre-read |
| `only-dlw` | CALL (same) | CALL | as `only` | 1 x CALL `oc_dlw` | as `only` |

- Templates registered by `tmpl::ddl` (`tmpl.rs:251-275`), each `DROP TEMPLATE` then `CREATE` (`tmpl.rs:286-291`),
  once per run before the terminals connect (`harness/oltpc/src/oltpc.rs:1283`).
  `mixed` registers 101 (100 NewOrder + `oc_pay`) and `only` 104
  `[measured: cases/DBC02-KDS-v3.6.22-AA/r4/raw/1/driver.json key templates.registered = 101;
  cases/DBC02-KDS-v3.6.28-AA/r1/raw/1/driver.json = 104]`; `only-dlw` also 104 (`oc_dlw` in place of `oc_dl`)
  `[computed from tmpl.rs:251-275]`.
- A config names its mode in `"templates"` (`configs/KDS-v3.6.22-AA.json:124` `mixed`;
  `configs/KDS-v3.6.28-AA.json:130` `only`; `configs/KDS-v3.6.28-AB.json:130` `only-dlw`); `run.py` passes it to
  the driver as `--templates` (`harness/run.py:794-796`; modes at `:80`).
- A CALL commits at the session's durability, so with templates on every session first runs
  `SET DURABILITY GROUP` (for conn `host:port:2`) (`main.rs:98-102`, applied at `oltpc.rs:1285-1289`).
- Transaction mix: NewOrder 45, Payment 43, OrderStatus 4, Delivery 4, StockLevel 4 per 100
  (`oltpc.rs:414-421`; the same in every scenario file, e.g. `scenarios/C02.json:9-15`). No think or keying time
  (`scenarios/C02.json:16-17`). Delivery is deferred: the terminal queues it and goes on (`oltpc.rs:1208-1214`);
  `max(terminals/4, 2)` delivery workers run the queue (`oltpc.rs:1281`, `:1244-1271`) - 4 workers at 16
  terminals, 2 at 1 terminal.

### 1.2 How a CALL is sent

- **NewOrder: one CALL an order, sent as fresh unnamed text each time, parameters bound.**
  `tmpl.rs:297`: "NewOrder: CALL texts, sent unnamed (100 templates would exceed a session's 64 named statements)".
  The text is built once per connection as `CALL oc_no_l<L>_d<d>(?, ?, ...)` (`tmpl.rs:313-316`, `:321-326`) and
  sent by `oltpc.rs:734-735`:

  ```rust
  let sql = &cl.no[&(cnt, d)];
  call(e, rec, |e| match e.query_unnamed(sql, &params, rows) {
  ```

  `query_unnamed` (`harness/oltpc/src/kwp.rs:473-484`) writes `C_PARSE` with an empty statement name and the
  text, then `C_BIND` (typed int64/varchar parameters), `C_EXECUTE`, `C_CLOSE`, `C_SYNC` in one write
  (`kwp.rs:283-315`). So the server sees a PARSE of the CALL text on every NewOrder, over 100 distinct template
  names (L = 5..14, d = 1..10: `tmpl.rs:253-258`), with `2 + L` bound parameters.
- **Payment, `oc_dl`, `oc_dlw`, `oc_sl`, `oc_os`: named prepared statement, PARSE once, BIND/EXECUTE each time.**
  `tmpl.rs:317-320` (`e.prepare(&sql)`), `:328-341`; `prepare` is `C_PARSE` with a name `s<n>` + `C_SYNC`
  (`kwp.rs:433-444`); each execution is `bind_tail` (`kwp.rs:446-461`). Payment: `CALL oc_pay(?, ?, ?, ?, ?, ?)`.
- A refused CALL is retried by the client up to 5 times on a conflict (`oltpc.rs:571-595`).
- One NewOrder = one CALL when its line count is <= 14 (`oltpc.rs:630`, `tmpl::MAX_LINES = 14` at `tmpl.rs:44`);
  a 15-line order runs explicit (`oltpc.rs:631-635`, `:638-677`). Line count is uniform 5..15 (`oltpc.rs:612`),
  so 1/11 of NewOrders are explicit: measured 67,247 of 736,785 = 9.13 %
  `[measured: cases/DBC02-KDS-v3.6.22-AA/r4/raw/1/driver.json keys templates.counts.explicit_fallback, inputs.new_orders]`.

### 1.3 CREATE TEMPLATE texts

#### NewOrder: `oc_no_l<L>_d<d>`, 100 templates, generated (`tmpl.rs:103-123`)

The text is a format string, not a literal. The generator, verbatim (`tmpl.rs:104-122`; `field` at `:91-93`,
`HEAD = 19`, `LINE = 9` at `:88-89`):

```rust
fn field(at: usize, len: usize) -> String {
    format!("SUBSTRING($v,{at},{len})::int64")
}
...
    let mut params = vec!["dk int64".to_string(), "v varchar(200)".to_string()];
    params.extend((1..=lines).map(|i| format!("s{i} int64")));
    let mut b = vec![
        "UPDATE oc_district SET d_next_o_id=d_next_o_id+1 WHERE d_key=$dk RETURNING d_next_o_id INTO $nx;".to_string(),
        format!("INSERT INTO oc_orders VALUES($dk*10000000+$nx-1,$dk,$nx-1,{},2000000,0,{lines},{}) RETURNING o_key,o_id INTO $o,$oi;",
            field(1, 12), field(13, 1)),
        "INSERT INTO oc_new_order VALUES($o,$dk,$oi);".to_string(),
    ];
    for i in 1..=lines {
        let at = HEAD + 1 + (i as usize - 1) * LINE;
        let (q, p, r) = (field(at, 2), field(at + 2, 6), field(at + 8, 1));
        b.push(format!(
            "UPDATE oc_stock SET s_quantity=s_quantity-{q}+CASE WHEN s_quantity>={q}+10 THEN 0 ELSE 91 END,s_ytd=s_ytd+{q},\
             s_order_cnt=s_order_cnt+1,s_remote_cnt=s_remote_cnt+{r} WHERE s_key=$s{i} RETURNING s_dist_{d:02} INTO $d{i};"
        ));
        b.push(format!("INSERT INTO oc_order_line VALUES($o*100+{i},$o,$oi,{i},MOD($s{i},1000000),$s{i}/1000000,$s{i},0,{q},{q}*{p},$d{i});"));
    }
    format!("CREATE TEMPLATE oc_no_l{lines}_d{d} ({}) AS\n{}\nEND", params.join(", "), b.join("\n"))
```

Rendered for L = 5, d = 1 `[computed: a Python transcription of the format strings above; not captured from a
server or a driver log]` (first line pair shown; lines 2..5 repeat with `$s2..$s5`, `$d2..$d5`, `$o*100+2..5` and
SUBSTRING offsets 29/31/37, 38/40/46, 47/49/55, 56/58/64):

```sql
CREATE TEMPLATE oc_no_l5_d1 (dk int64, v varchar(200), s1 int64, s2 int64, s3 int64, s4 int64, s5 int64) AS
UPDATE oc_district SET d_next_o_id=d_next_o_id+1 WHERE d_key=$dk RETURNING d_next_o_id INTO $nx;
INSERT INTO oc_orders VALUES($dk*10000000+$nx-1,$dk,$nx-1,SUBSTRING($v,1,12)::int64,2000000,0,5,SUBSTRING($v,13,1)::int64) RETURNING o_key,o_id INTO $o,$oi;
INSERT INTO oc_new_order VALUES($o,$dk,$oi);
UPDATE oc_stock SET s_quantity=s_quantity-SUBSTRING($v,20,2)::int64+CASE WHEN s_quantity>=SUBSTRING($v,20,2)::int64+10 THEN 0 ELSE 91 END,s_ytd=s_ytd+SUBSTRING($v,20,2)::int64,s_order_cnt=s_order_cnt+1,s_remote_cnt=s_remote_cnt+SUBSTRING($v,28,1)::int64 WHERE s_key=$s1 RETURNING s_dist_01 INTO $d1;
INSERT INTO oc_order_line VALUES($o*100+1,$o,$oi,1,MOD($s1,1000000),$s1/1000000,$s1,0,SUBSTRING($v,20,2)::int64,SUBSTRING($v,20,2)::int64*SUBSTRING($v,22,6)::int64,$d1);
... (4 more UPDATE oc_stock / INSERT oc_order_line pairs)
END
```

Rendered length: 2,760 bytes at L = 5, 7,164 bytes at L = 14, d = 10 `[computed]` (the source comment gives the
stored-row bound as 8,144 bytes, `tmpl.rs:85-87`).

Packed parameter `$v` (`tmpl.rs:84-87`, `:95-101`): `c_key` (12 digits), `all_local` (1), `w_id` (6), then per
line in stock-key order `qty` (2), `price` (6), `remote` (1).

| # | statement | kind | notes |
|---|---|---|---|
| 1 | `UPDATE oc_district SET d_next_o_id=d_next_o_id+1 WHERE d_key=$dk RETURNING d_next_o_id INTO $nx` | keyed update + RETURNING ... INTO | key = parameter `$dk`; SET is `col + 1`; carries `$nx` (int64) |
| 2 | `INSERT INTO oc_orders VALUES($dk*10000000+$nx-1,$dk,$nx-1,SUBSTRING($v,1,12)::int64,2000000,0,<L>,SUBSTRING($v,13,1)::int64) RETURNING o_key,o_id INTO $o,$oi` | INSERT ... VALUES, btree, key named, **with** RETURNING INTO | key **computed** from parameter and carried name (`$dk*10000000+$nx-1`); two values are `SUBSTRING(varchar param)::int64` casts; carries two names `$o`, `$oi` |
| 3 | `INSERT INTO oc_new_order VALUES($o,$dk,$oi)` | INSERT ... VALUES, btree, key named, no RETURNING | key = carried `$o` |
| 3+2i-1 (i = 1..L) | `UPDATE oc_stock SET s_quantity=s_quantity-q+CASE WHEN s_quantity>=q+10 THEN 0 ELSE 91 END,s_ytd=s_ytd+q,s_order_cnt=s_order_cnt+1,s_remote_cnt=s_remote_cnt+r WHERE s_key=$s<i> RETURNING s_dist_<dd> INTO $d<i>` | keyed update + RETURNING ... INTO | key = parameter `$s<i>`; SET holds a `CASE WHEN` and `SUBSTRING($v,..)::int64` terms (q, r); the returned column is `varchar(24)`; carries `$d<i>` |
| 3+2i (i = 1..L) | `INSERT INTO oc_order_line VALUES($o*100+<i>,$o,$oi,<i>,MOD($s<i>,1000000),$s<i>/1000000,$s<i>,0,q,q*p,$d<i>)` | INSERT ... VALUES, btree, key named, no RETURNING | key **computed** from carried `$o` (`$o*100+i`); values use `MOD`, `/`, `*`, SUBSTRING casts and the carried `varchar(24)` `$d<i>` |

Statements a NewOrder body: `3 + 2L`, 13 (L = 5) to 31 (L = 14). No `OPTIONAL`, no SELECT, no CHECK.
A business rollback (1 % of orders, `oltpc.rs:613`, `:621-623`) is the stock UPDATE of an unused item finding no
row; the driver reads the refusal `KDS 1: ... found no row` (`oltpc.rs:735-738`, `tmpl.rs:347-349`).

#### Payment: `oc_pay` (`tmpl.rs:125-131`, verbatim)

```sql
CREATE TEMPLATE oc_pay (w int64, dk int64, ck int64, amt int64, hid int64, bc varchar(100)) AS
  UPDATE oc_warehouse SET w_ytd = w_ytd + $amt WHERE w_id = $w RETURNING w_name INTO $w_name;
  UPDATE oc_district SET d_ytd = d_ytd + $amt WHERE d_key = $dk RETURNING d_name INTO $d_name;
  UPDATE oc_customer SET c_balance = c_balance - $amt, c_ytd_payment = c_ytd_payment + $amt, c_payment_cnt = c_payment_cnt + 1, c_data = CASE WHEN c_credit = 'BC' THEN SUBSTRING($bc || c_data, 1, 500) ELSE c_data END WHERE c_key = $ck;
  INSERT INTO oc_history VALUES ($hid, $ck, $dk, 2000000, $amt, SUBSTRING($w_name || '    ' || $d_name, 1, 24));
  SELECT c_first, c_middle, c_last, c_street_1, c_street_2, c_city, c_state, c_zip, c_phone, c_since, c_credit, c_credit_lim, c_discount, c_balance FROM oc_customer WHERE c_key = $ck;
END
```

| # | statement (abbreviated) | kind | notes |
|---|---|---|---|
| 1 | `UPDATE oc_warehouse SET w_ytd = w_ytd + $amt WHERE w_id = $w RETURNING w_name INTO $w_name` | keyed update + RETURNING ... INTO | key = parameter; carries a `varchar` (`w_name`) |
| 2 | `UPDATE oc_district SET d_ytd = d_ytd + $amt WHERE d_key = $dk RETURNING d_name INTO $d_name` | keyed update + RETURNING ... INTO | key = parameter; carries a `varchar` (`d_name`) |
| 3 | `UPDATE oc_customer SET c_balance = ..., c_ytd_payment = ..., c_payment_cnt = ..., c_data = CASE WHEN c_credit = 'BC' THEN SUBSTRING($bc \|\| c_data, 1, 500) ELSE c_data END WHERE c_key = $ck` | keyed update | key = parameter; SET **compares a `varchar` column** (`c_credit = 'BC'`) and **assigns a `varchar(500)` column** (`c_data`) from `SUBSTRING(param \|\| column, 1, 500)` |
| 4 | `INSERT INTO oc_history VALUES ($hid, $ck, $dk, 2000000, $amt, SUBSTRING($w_name \|\| '    ' \|\| $d_name, 1, 24))` | INSERT ... VALUES, **heap**, key named, no RETURNING | key = parameter `$hid` (client-issued, `oltpc.rs:753-754`); the `varchar(24)` value is built from two carried names |
| 5 | `SELECT c_first, ..., c_balance FROM oc_customer WHERE c_key = $ck` | point read | the body's last statement, not locking; 14 columns returned to the client (10 `varchar`, 4 `int64`) |

Parameters only: `$w $dk $ck $amt $hid $bc`. Carried: `$w_name`, `$d_name`. No computed key, no `OPTIONAL`.
Client-side before the CALL: for 60 % of Payments one index read of the customer by last name (`oltpc.rs:749`,
`:758-763`).

#### Delivery, one district: `oc_dl` (mode `only`) (`tmpl.rs:135-142`, verbatim)

```sql
CREATE TEMPLATE oc_dl (ok int64, lo int64, hi int64, car int64, ck int64, amt int64) AS
  SELECT no_d_key INTO $g FROM oc_new_order WHERE no_key = $ok FOR UPDATE;
  DELETE FROM oc_new_order WHERE no_key = $ok;
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok RETURNING o_c_key INTO $c;
  CHECK ($c = $ck);
  UPDATE oc_order_line SET ol_delivery_d = 3000000 WHERE ol_key >= $lo AND ol_key <= $hi;
  UPDATE oc_customer SET c_balance = c_balance + $amt, c_delivery_cnt = c_delivery_cnt + 1 WHERE c_key = $ck;
END
```

| # | statement | kind | notes |
|---|---|---|---|
| 1 | `SELECT no_d_key INTO $g FROM oc_new_order WHERE no_key = $ok FOR UPDATE` | FOR UPDATE read by key | key = parameter; `$g` is carried and never read; not `OPTIONAL` (no row refuses the call: the lost race) |
| 2 | `DELETE FROM oc_new_order WHERE no_key = $ok` | keyed delete | key = parameter |
| 3 | `UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok RETURNING o_c_key INTO $c` | keyed update + RETURNING ... INTO | key = parameter; carries `$c` |
| 4 | `CHECK ($c = $ck)` | CHECK | carried name against a parameter |
| 5 | `UPDATE oc_order_line SET ol_delivery_d = 3000000 WHERE ol_key >= $lo AND ol_key <= $hi` | other: window update, no RETURNING | tuple key range, both bounds parameters |
| 6 | `UPDATE oc_customer SET c_balance = c_balance + $amt, c_delivery_cnt = c_delivery_cnt + 1 WHERE c_key = $ck` | keyed update | key = parameter |

Client-side before each `oc_dl` CALL: 3 reads (oldest NEW-ORDER key, the order's customer, the lines' sum)
(`oltpc.rs:1003-1031`).

#### Delivery, whole: `oc_dlw` (mode `only-dlw`), generated (`tmpl.rs:147-159`)

The generator, verbatim (`tmpl.rs:148-158`):

```rust
    let mut s = String::from("CREATE TEMPLATE oc_dlw (w int64, car int64) AS\n");
    for d in 1..=DISTRICTS {
        let lo = d * 10_000_000;
        s += &format!(
            "  SELECT no_key INTO $ok{d} OPTIONAL FROM oc_new_order WHERE no_key >= $w * 1000000000 + {lo} AND no_key <= $w * 1000000000 + {lo} + 9999999 ORDER BY no_key LIMIT 1 FOR UPDATE;\n\
  DELETE FROM oc_new_order WHERE no_key = $ok{d};\n\
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok{d} RETURNING o_c_key INTO $c{d};\n\
  UPDATE oc_order_line SET ol_delivery_d = 3000000 WHERE ol_key >= $ok{d} * 100 AND ol_key <= $ok{d} * 100 + 99 RETURNING SUM(ol_amount) INTO $amt{d};\n\
  UPDATE oc_customer SET c_balance = c_balance + $amt{d}, c_delivery_cnt = c_delivery_cnt + 1 WHERE c_key = $c{d};\n");
    }
    s + "END"
```

50 statements, 30 carried names (`tmpl.rs:144-146`; the unit test at `tmpl.rs:356-363` pins 50 `;` and the
district 1 and 10 windows). For district d (10 repetitions):

| # in group | statement | kind | notes |
|---|---|---|---|
| 1 | `SELECT no_key INTO $ok<d> OPTIONAL FROM oc_new_order WHERE no_key >= $w * 1000000000 + <d*10^7> AND no_key <= $w * 1000000000 + <d*10^7> + 9999999 ORDER BY no_key LIMIT 1 FOR UPDATE` | FOR UPDATE window first row | both bounds **computed** from parameter `$w`; **`INTO ... OPTIONAL`**: an empty district leaves `$ok<d>` unbound and the 4 statements below are skipped |
| 2 | `DELETE FROM oc_new_order WHERE no_key = $ok<d>` | keyed delete | key = carried name |
| 3 | `UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok<d> RETURNING o_c_key INTO $c<d>` | keyed update + RETURNING ... INTO | key = carried name; carries `$c<d>` |
| 4 | `UPDATE oc_order_line SET ol_delivery_d = 3000000 WHERE ol_key >= $ok<d> * 100 AND ol_key <= $ok<d> * 100 + 99 RETURNING SUM(ol_amount) INTO $amt<d>` | window update + RETURNING SUM INTO | both bounds **computed** from a carried name; carries `$amt<d>` |
| 5 | `UPDATE oc_customer SET c_balance = c_balance + $amt<d>, c_delivery_cnt = c_delivery_cnt + 1 WHERE c_key = $c<d>` | keyed update | key = carried name; SET reads a carried name |

No pre-read, sent as named `CALL oc_dlw(?, ?)`; skipped districts are read from the reply tag ` skipped=<k>`
as k / 4 (`tmpl.rs:161-165`, `oltpc.rs:989-998`). The source says it needs a KDS build at v3.6.27 or later
(`tmpl.rs:17`).

#### StockLevel: `oc_sl` (modes `only`, `only-dlw`) (`tmpl.rs:167-169`, verbatim)

```sql
CREATE TEMPLATE oc_sl (lo int64, hi int64, t int64) AS
  SELECT COUNT(DISTINCT oc_stock.s_i_id) FROM oc_order_line JOIN oc_stock ON oc_stock.s_key = oc_order_line.ol_s_key WHERE oc_order_line.ol_key >= $lo AND oc_order_line.ol_key <= $hi AND oc_stock.s_quantity < $t;
END
```

| # | kind | notes |
|---|---|---|
| 1 | join on a key | `COUNT(DISTINCT)` over an outer tuple key range (parameters), inner found by its tuple key (`s_key = ol_s_key`), residual `s_quantity < $t`; last statement, not locking |

#### OrderStatus: `oc_os` (modes `only`, `only-dlw`) (`tmpl.rs:171-173`, verbatim)

```sql
CREATE TEMPLATE oc_os (lo int64, hi int64) AS
  SELECT ol_i_id, ol_supply_w_id, ol_quantity, ol_amount, ol_delivery_d FROM oc_order_line WHERE ol_key >= $lo AND ol_key <= $hi;
END
```

| # | kind | notes |
|---|---|---|
| 1 | other: range read by tuple key | both bounds parameters; not locking; rows returned to the client |

No other `CREATE TEMPLATE` exists in the driver (`grep` of `tmpl.rs`; the `CREATE OR ALTER PROCEDURE` texts at
`tmpl.rs:189-230` are SQL Server's).

### 1.4 Schemas the templates touch

`CREATE TABLE` is generated, not literal: `create_table` (`harness/oltpc/src/dialect.rs:60-80`) emits
`<col> <type>` per column, ` PRIMARY KEY` on the first, ` REFERENCES` only where `refs` names one, then ` BTREE`
or ` HEAP`. On KDS `Ty::I64` is `int64` and `Ty::Str(n)` is `varchar(max(n,16))` (`dialect.rs:19-22`). The column
lists are at `oltpc.rs:109-137`; every table is created with `refs: &[]` (`oltpc.rs:140`), so **no foreign key**.
Texts below are rendered from those lists `[computed; not captured from a server]`.

```sql
CREATE TABLE oc_warehouse (w_id int64 PRIMARY KEY, w_name varchar(16), w_street_1 varchar(20), w_street_2 varchar(20), w_city varchar(20), w_state varchar(16), w_zip varchar(16), w_tax int64, w_ytd int64) BTREE
CREATE TABLE oc_district (d_key int64 PRIMARY KEY, d_w_id int64, d_id int64, d_name varchar(16), d_street_1 varchar(20), d_street_2 varchar(20), d_city varchar(20), d_state varchar(16), d_zip varchar(16), d_tax int64, d_ytd int64, d_next_o_id int64) BTREE
CREATE TABLE oc_customer (c_key int64 PRIMARY KEY, c_d_key int64, c_id int64, c_first varchar(16), c_middle varchar(16), c_last varchar(16), c_street_1 varchar(20), c_street_2 varchar(20), c_city varchar(20), c_state varchar(16), c_zip varchar(16), c_phone varchar(16), c_since int64, c_credit varchar(16), c_credit_lim int64, c_discount int64, c_balance int64, c_ytd_payment int64, c_payment_cnt int64, c_delivery_cnt int64, c_data varchar(500)) BTREE
CREATE TABLE oc_history (h_id int64 PRIMARY KEY, h_c_key int64, h_d_key int64, h_date int64, h_amount int64, h_data varchar(24)) HEAP
CREATE TABLE oc_new_order (no_key int64 PRIMARY KEY, no_d_key int64, no_o_id int64) BTREE
CREATE TABLE oc_orders (o_key int64 PRIMARY KEY, o_d_key int64, o_id int64, o_c_key int64, o_entry_d int64, o_carrier_id int64, o_ol_cnt int64, o_all_local int64) BTREE
CREATE TABLE oc_order_line (ol_key int64 PRIMARY KEY, ol_o_key int64, ol_o_id int64, ol_number int64, ol_i_id int64, ol_supply_w_id int64, ol_s_key int64, ol_delivery_d int64, ol_quantity int64, ol_amount int64, ol_dist_info varchar(24)) BTREE
CREATE TABLE oc_stock (s_key int64 PRIMARY KEY, s_w_id int64, s_i_id int64, s_quantity int64, s_dist_01 varchar(24), ..., s_dist_10 varchar(24), s_ytd int64, s_order_cnt int64, s_remote_cnt int64, s_data varchar(50)) BTREE
CREATE TABLE oc_item (i_id int64 PRIMARY KEY, i_im_id int64, i_name varchar(24), i_price int64, i_data varchar(50)) BTREE   -- read only by client pre-reads, never by a template
```

- **Storage kind:** all BTREE except `oc_history` HEAP (`oltpc.rs:124-137`); the config's layout repeats it
  (`configs/KDS-v3.6.28-AB.json:148-204`) and `run.py` passes it as `--kinds`
  (`/home/ukjin/bench-runs/dpa/smoke-c03-c04-kds0025.log:3`).
- **Primary key form:** every table's key is a single `int64` first column declared `PRIMARY KEY`
  (`dialect.rs:62-66`) - by ckdbs's rule the Keystone itself; no embedded key, no `$pkey_` index, no hidden
  Keystone. Keys are client-computed flat integers (`oltpc.rs:45-59`): `d_key = w*100 + d`,
  `c_key = d_key*100000 + c`, `s_key = w*1000000 + i`, `o_key = no_key = d_key*10^7 + o`, `ol_key = o_key*100 + n`,
  `h_id = (terminal+1)*10^12 + n` (`oltpc.rs:753-754`). Every INSERT names its key; none is engine-issued.
- **Column types:** only `int64` and `varchar(N)`. **No `decimal`, `date`, `timestamp` or `char` column exists**:
  money is integer cents, dates integers (`oltpc.rs:17-18`).
- **`varchar` columns a template statement compares or assigns:**
  - compared: `oc_customer.c_credit varchar(16)` with the literal `'BC'` inside a SET `CASE` (`oc_pay` #3);
  - assigned by UPDATE: `oc_customer.c_data varchar(500)` (`oc_pay` #3);
  - assigned by INSERT: `oc_history.h_data varchar(24)` (`oc_pay` #4), `oc_order_line.ol_dist_info varchar(24)`
    (NewOrder line INSERT, from a carried name);
  - returned INTO a carried name: `oc_warehouse.w_name varchar(16)`, `oc_district.d_name varchar(16)`,
    `oc_stock.s_dist_NN varchar(24)`;
  - projected to the client: ten `varchar` columns of `oc_customer` (`oc_pay` #5).
  - template parameters of type `varchar`: `v varchar(200)` (NewOrder, read only through
    `SUBSTRING(...)::int64`), `bc varchar(100)` (Payment).
- **Secondary indexes** (created after the load, `oltpc.rs:298-299`, verbatim):
  `CREATE INDEX oc_orders_cust ON oc_orders (o_c_key)` and
  `CREATE INDEX oc_customer_name ON oc_customer (c_d_key, c_last, c_first)`. Neither is unique. **No template
  statement finds its rows through either** (no `index update`, no `index read` inside any body); a template
  UPDATE of `oc_orders.o_carrier_id` or of `oc_customer` non-key columns does not assign an indexed column
  (`o_c_key`; `c_d_key`, `c_last`, `c_first`) `[source-read: the SET lists above]`.
- Isolation: read committed, the engine default (`configs/KDS-v3.6.28-AB.json:224`).

### 1.5 The explicit statements (not consumers; the rest of the mix)

Prepared once per connection, `?` parameters (`oltpc.rs:338-375`, verbatim texts):

```
w_get      SELECT w_name, w_street_1, w_street_2, w_city, w_state, w_zip, w_tax FROM oc_warehouse WHERE w_id = ?
w_ytd      UPDATE oc_warehouse SET w_ytd = w_ytd + ? WHERE w_id = ?
d_get      SELECT d_name, d_street_1, d_street_2, d_city, d_state, d_zip, d_tax, d_next_o_id FROM oc_district WHERE d_key = ?
d_bump     UPDATE oc_district SET d_next_o_id = d_next_o_id + 1 WHERE d_key = ?
d_ytd      UPDATE oc_district SET d_ytd = d_ytd + ? WHERE d_key = ?
c_no       SELECT c_discount, c_last, c_credit FROM oc_customer WHERE c_key = ?
c_by_name  SELECT c_key FROM oc_customer WHERE c_d_key = ? AND c_last = ? ORDER BY c_first
c_pay_get  SELECT c_first, c_middle, c_last, c_street_1, c_street_2, c_city, c_state, c_zip, c_phone, c_since, c_credit, c_credit_lim, c_discount, c_balance, c_data FROM oc_customer WHERE c_key = ?
c_pay      UPDATE oc_customer SET c_balance = c_balance - ?, c_ytd_payment = c_ytd_payment + ?, c_payment_cnt = c_payment_cnt + 1 WHERE c_key = ?
c_pay_bc   UPDATE oc_customer SET c_balance = c_balance - ?, c_ytd_payment = c_ytd_payment + ?, c_payment_cnt = c_payment_cnt + 1, c_data = ? WHERE c_key = ?
c_deliver  UPDATE oc_customer SET c_balance = c_balance + ?, c_delivery_cnt = c_delivery_cnt + 1 WHERE c_key = ?
c_status   SELECT c_balance, c_first, c_middle, c_last FROM oc_customer WHERE c_key = ?
i_get      SELECT i_price, i_name, i_data FROM oc_item WHERE i_id = ?
s_get[d]   SELECT s_quantity, s_dist_<dd>, s_data FROM oc_stock WHERE s_key = ?        (10 statements, one a district)
s_upd      UPDATE oc_stock SET s_quantity = ?, s_ytd = s_ytd + ?, s_order_cnt = s_order_cnt + 1, s_remote_cnt = s_remote_cnt + ? WHERE s_key = ?
o_ins      INSERT INTO oc_orders VALUES (?, ?, ?, ?, ?, ?, ?, ?)
no_ins     INSERT INTO oc_new_order VALUES (?, ?, ?)
ol_ins     INSERT INTO oc_order_line VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
h_ins      INSERT INTO oc_history VALUES (?, ?, ?, ?, ?, ?)
o_last     SELECT o_key, o_entry_d, o_carrier_id FROM oc_orders WHERE o_c_key = ? ORDER BY o_key DESC LIMIT 1
ol_of      SELECT ol_i_id, ol_supply_w_id, ol_quantity, ol_amount, ol_delivery_d FROM oc_order_line WHERE ol_key >= ? AND ol_key <= ?
no_oldest  SELECT no_key FROM oc_new_order WHERE no_key >= ? AND no_key <= ? ORDER BY no_key LIMIT 1
no_del     DELETE FROM oc_new_order WHERE no_key = ?
o_cust     SELECT o_c_key FROM oc_orders WHERE o_key = ?
o_carrier  UPDATE oc_orders SET o_carrier_id = ? WHERE o_key = ?
ol_deliver UPDATE oc_order_line SET ol_delivery_d = ? WHERE ol_key >= ? AND ol_key <= ?
ol_sum     SELECT SUM(ol_amount) FROM oc_order_line WHERE ol_key >= ? AND ol_key <= ?
stock_level SELECT COUNT(DISTINCT oc_stock.s_i_id) FROM oc_order_line JOIN oc_stock ON oc_stock.s_key = oc_order_line.ol_s_key WHERE oc_order_line.ol_key >= ? AND oc_order_line.ol_key <= ? AND oc_stock.s_quantity < ?
```

What runs explicit in mode `mixed`, in order:

- **Around a templated NewOrder (outside the CALL, autocommit pre-reads):** `i_get` once a line, then `w_get`,
  `c_no` - `L + 2` statements (`oltpc.rs:710-725`).
- **Before a Payment CALL:** `c_by_name` for the 60 % by last name (`oltpc.rs:758-763`).
- **15-line NewOrder** (`oltpc.rs:638-677`): BEGIN; `w_get`; `d_bump`; `d_get`; `c_no`; `o_ins`; `no_ins`;
  15 x (`i_get`, `s_get[d]`, `s_upd`, `ol_ins`); COMMIT (a missing item ends in ROLLBACK).
- **OrderStatus** (`oltpc.rs:836-845`): BEGIN; [`c_by_name` 60 %]; `c_status`; `o_last` (index read);
  `ol_of` (key range); COMMIT.
- **Delivery** (`oltpc.rs:945-982`), one transaction for the ten districts: BEGIN; per district `no_oldest`
  (non-locking window read; read again up to 5 times when `no_del` deletes 0 rows), `no_del`, `o_cust`,
  `o_carrier`, `ol_deliver`, `ol_sum`, `c_deliver`; COMMIT.
- **StockLevel** (`oltpc.rs:1075-1082`): BEGIN; `d_get`; `stock_level`; COMMIT.

### 1.6 Per-kind count, statements executed inside a CALL, per 100 transactions of the mix

`[computed]` Premises: mix 45/43/4/4/4 (`oltpc.rs:414-421`); line count uniform 5..15 (`oltpc.rs:612`); a
15-line order is explicit (`oltpc.rs:630`); rollbacks, conflict retries and Delivery lost races ignored.

- Templated NewOrders: 45 x 10/11 = **40.91**; mean lines of a templated order (5+...+14)/10 = **9.5**.
- CALLs: 40.91 + 43 = **83.91** per 100 transactions in `mixed`
  (check `[measured]`: 1,373,058 calls / 1,636,529 transactions = 83.90,
  `cases/DBC02-KDS-v3.6.22-AA/r4/raw/1/driver.json`).

**Mode `mixed`:**

| kind | from | arithmetic | per 100 tx | share |
|---|---|---|---|---|
| keyed update + RETURNING ... INTO | NewOrder #1 (district), NewOrder stock lines, Payment #1 #2 | 40.91 x (1 + 9.5) + 43 x 2 = 429.55 + 86 | **515.5** | 46.2 % |
| INSERT ... VALUES, btree, key named, no RETURNING | NewOrder #3 (new_order), NewOrder line inserts | 40.91 x (1 + 9.5) | **429.5** | 38.5 % |
| INSERT ... VALUES, btree, key named (computed), + RETURNING INTO | NewOrder #2 (orders) | 40.91 x 1 | **40.9** | 3.7 % |
| keyed update (no RETURNING) | Payment #3 (customer) | 43 x 1 | **43** | 3.9 % |
| INSERT ... VALUES, heap, key named, no RETURNING | Payment #4 (history) | 43 x 1 | **43** | 3.9 % |
| point read | Payment #5 | 43 x 1 | **43** | 3.9 % |
| total |  | 40.91 x 22 + 43 x 5 | **1,115** | 100 % |

`mixed` holds **no** FOR UPDATE read, delete, CHECK, window update, join, range read, index read or index update
inside a CALL. Of the 515.5 keyed updates with RETURNING, 388.6 are the `oc_stock` line updates and 388.6 of the
429.5 plain btree inserts are the `oc_order_line` line inserts: **the NewOrder line pair is 69.7 % of all
statements run inside CALLs** (777.3 of 1,115).

Outside the CALLs in `mixed`, per 100 transactions `[computed]`: 470.5 pre-reads for templated NewOrders
(40.91 x 11.5) + 25.8 `c_by_name` for Payments = 496.3 autocommit point/index reads
(check `[measured]`: 8,120,589 pre_reads / 1,636,529 tx = 496.2, same file), plus 4.09 explicit NewOrders of 66
statements, 4 OrderStatus, 4 Delivery (70 statements each before retries), 4 StockLevel.

**Mode `only`** adds, per 100 transactions: 4 `oc_os` (4 range reads), 4 `oc_sl` (4 joins), and 4 Deliveries x 10
districts = 40 `oc_dl` CALLs: 40 FOR UPDATE reads by key, 40 keyed deletes, 40 keyed updates + RETURNING INTO,
40 CHECKs, 40 window updates without RETURNING, 40 keyed updates. Total CALLs 131.9; statements in CALLs 1,363.
At C02 the lost race added 7.7 % more `oc_dl` CALLs that were refused
(`[measured]` 54,892 `delivery_lost_race` against 71,071 x 10 districts,
`cases/DBC02-KDS-v3.6.28-AA/r1/raw/1/driver.json`).

**Mode `only-dlw`** replaces those 40 CALLs by 4 `oc_dlw` CALLs of 50 statements: 40 FOR UPDATE window first
rows (OPTIONAL, computed bounds), 40 keyed deletes, 40 keyed updates + RETURNING INTO, 40 window updates +
RETURNING SUM INTO (computed bounds), 40 keyed updates (keys and SET values from carried names). Total CALLs
95.9; statements in CALLs 1,323.

---

## 2. What the archive has measured

### 2.1 Scenarios

All four share: OLTP-C, mix 45/43/4/4/4, no think time, no keying time, ramp-up 120 s, measure 600 s, 3 reps
interleaved across cases, CPU package limit 220 W (`scenarios/C01.json:8-24`; identical lines in C02..C04).

| id | title (the file's is Korean; gloss) | warehouses | terminals | file:line |
|---|---|---|---|---|
| C01 | baseline mix | 10 | 16 | `scenarios/C01.json:3-5` |
| C02 | high contention | 1 | 16 | `scenarios/C02.json:3-5` |
| C03 | memory exceeded (data above the 8 GiB memory limit) | 100 | 16 | `scenarios/C03.json:3-6` |
| C04 | single terminal | 10 | 1 | `scenarios/C04.json:3-5` |

- Durability is not a scenario field; it is the config's: KDS `durability = group`
  (`configs/KDS-v3.6.22-AA.json:34-35`), PostgreSQL `synchronous_commit = on`
  (`configs/PGS-17.12-AD.json:39-40`).
- "templates mixed" in a config is the string field `"templates": "mixed"` (`configs/KDS-v3.6.22-AA.json:124`),
  handed to the driver as `--templates mixed` (`harness/run.py:794-796`): NewOrder and Payment as CALLs, the
  other three explicit (`tmpl.rs:73-81`).
- Server: 8 reactors on P cores 0-7, memory limit 8 GiB, `buffer_pool_frames` 131072 (1 GiB); driver on E cores
  8-11, collector on E core 12 (`configs/KDS-v3.6.28-AB.json:14-25`, `:27-50`).

### 2.2 Method (device state)

- **The archive names no device method.** `grep -rn 'DEV-GATED\|DEV-ASIS\|DEV-FIXED\|DEV-TMPFS'` over the
  archive: no hit `[measured]`. No case carries a `Method` row.
- What a rep does instead (`harness/run.py:744-776`): restore the base by reflink copy, idle `--idle` seconds
  (120 in the queues read and in every published KDS revision's note), an optional quiet gate (`--max-quiet-wait 0` = off), a lone-syncer
  device probe of 2 s recorded as `host_load.device_probe` (not gated on), start the engine, run under the guard.
  The host's NVMe, as it is. `README.md:93-98` states the device's state is part of a rep and that a per-rep
  fstrim and a 90 % probe gate are "proposed, not adopted".
- Reading `[assumed]`: in ckdbs's vocabulary this is **closest to `DEV-ASIS` with a recorded probe** (no gate at
  90 % of a rested reading, so not `DEV-GATED`). The archive does not say so; the operator names the method.
- The archive's own reports show why it matters: PGS-0004 fell 21.6 % between 2026-12-04 and 2026-12-08 with no
  engine change, and KDS-0025 17-24 % (`reports/ckdbs-v3.6.23/2026-12-08-c02-kds0027-kds0028/report.md:113-119`).

### 2.3 `PGS-0004` and its figures

- `PGS-0004` was renamed `PGS-17.12-AD` on 2026-12-09 (`lib/core.mjs:15-18`; `README.md:18`). PostgreSQL 17.12,
  `shared_buffers` 1 GB, `max_wal_size` 1 GB, `synchronous_commit` on, P cores 0-7, memory limit 8 GiB, explicit
  statements (no stored procedure) `[source-read: configs/PGS-17.12-AD.json, keys container and parameters]`.
- Cases: `cases/DBC02-PGS-17.12-AD/r3` (published; r1 and r2 rejected), `cases/DBC03-PGS-17.12-AD/r1`,
  `cases/DBC04-PGS-17.12-AD/r1`. **There is no `DBC01-PGS-17.12-AD`** (`ls cases/`); C01 holds PGS-17.12-AA/AB/AC
  only (the former PGS-0001..0003: server on P cores 0-3, another client placement).

`[measured: each case.json, keys reps[].throughput and reps[].tx.<type>.p50_ms / p99_ms; rep order 1/2/3]`

| case | started (KST) | NOPM reps | NOPM median | TPM reps | server CPU us/tx (usr+sys) |
|---|---|---|---|---|---|
| DBC02-PGS-17.12-AD r3 | 2026-12-08 15:28, 16:52, 17:20 | 70,552 / 71,907 / 67,058 | **70,552** | 156,774 / 159,839 / 149,065 | 450 / 447 / 451 |
| DBC03-PGS-17.12-AD r1 | 2026-12-07 22:06, 22:34; 2026-12-08 06:18 | 108,489 / 105,204 / 96,511 | **105,204** | 240,899 / 233,906 / 214,511 | 429 / 429 / 430 |
| DBC04-PGS-17.12-AD r1 | 2026-12-07 22:20; 2026-12-08 06:04, 06:41 | 38,951 / 39,082 / 37,556 | **38,951** | 86,468 / 86,806 / 83,521 | 290 / 288 / 290 |

Per transaction type, p50 / p99 in ms, rep 1 / rep 2 / rep 3:

| case | NewOrder | Payment | OrderStatus | Delivery | StockLevel |
|---|---|---|---|---|---|
| C02 r3 p50 | 1.183 / 1.184 / 1.189 | 6.638 / 6.479 / 6.832 | 0.183 / 0.184 / 0.184 | 2.601 / 2.588 / 2.634 | 0.453 / 0.451 / 0.456 |
| C02 r3 p99 | 14.754 / 14.611 / 15.722 | 59.161 / 58.911 / 65.119 | 55.881 / 55.213 / 54.737 | 22.526 / 21.708 / 23.731 | 1.021 / 0.995 / 1.049 |
| C03 r1 p50 | 2.050 / 2.063 / 2.176 | 0.657 / 0.660 / 0.677 | 0.269 / 0.268 / 0.265 | 8.209 / 8.122 / 9.494 | 0.616 / 0.617 / 0.615 |
| C03 r1 p99 | 44.336 / 45.296 / 45.865 | 38.679 / 40.660 / 43.221 | 4.228 / 4.148 / 4.163 | 67.397 / 68.979 / 71.249 | 1.186 / 1.210 / 1.209 |
| C04 r1 p50 | 0.934 / 0.933 / 0.937 | 0.290 / 0.290 / 0.291 | 0.134 / 0.135 / 0.134 | 2.808 / 2.821 / 2.867 | 0.316 / 0.315 / 0.318 |
| C04 r1 p99 | 5.496 / 4.896 / 11.295 | 3.115 / 3.199 / 4.542 | 0.714 / 0.702 / 0.766 | 16.444 / 16.718 / 16.860 | 0.711 / 0.743 / 0.779 |

The C03 and C04 reps carry no device probe (measured before 2026-12-08's probe; `host_load.device_probe` absent).

The ceiling target, +50 % over `PGS-0004` `[computed]`: C02 105,828 NOPM; C03 157,806; C04 58,427
(129,702 TPM). TPM counts Deliveries, which the workers run beside the terminal; the one terminal's own
transactions (96 % of the mix) would then average about 0.48 ms each against PostgreSQL's 0.72 ms
(60,000 ms / (TPM x 0.96)). **C01 has no `PGS-0004` case to take +50 % of.**

Where PostgreSQL's time goes `[measured: reps[0].engine.waits; 100 ms session-state samples, not exact counters]`:

| case | DB time a tx | largest classes (ms a tx, share) |
|---|---|---|
| C04 rep 1 | 0.816 ms | `Client:ClientRead` 0.286 (35.0 %), `IO:WalSync` 0.253 (31.0 %), `CPU:protocol` 0.173 (21.2 %), `CPU` 0.058 (7.1 %), `LWLock:WALWrite` 0.027 (3.3 %) |
| C02 rep 1 | 6.304 ms | `Lock:transactionid` 4.056 (64.3 %), `Lock:tuple` 0.804 (12.8 %), `LWLock:WALWrite` 0.417 (6.6 %), `Client:ClientRead` 0.304 (4.8 %), `IO:WalSync` 0.275 (4.4 %), `CPU` 0.245 (3.9 %) |
| C03 rep 1 | 4.382 ms | `LWLock:WALWrite` 3.162 (72.2 %), `Client:ClientRead` 0.524 (12.0 %), `IO:WalSync` 0.229 (5.2 %) |

### 2.4 Every KDS case that ran with templates

**In the tree at `c52b168`: C02 only.** No KDS case exists for C01, C03 or C04 (`ls cases/`).

`[measured: each case.json; rep order 1/2/3(/4)]`

| case / revision | status | engine | mode | reps | started (KST) | NOPM | NOPM median | TPM | run id (raw outside the tree) |
|---|---|---|---|---|---|---|---|---|---|
| DBC02-KDS-v3.6.22-AA r1 | rejected (device state differs from later runs) | v3.6.22 `522fd8c4a` | mixed | 3 | 2026-12-07 18:04-18:33 | 125,015 / 120,732 / 114,050 | 120,732 | 277,615 / 268,324 / 253,791 | `20261207-040041` |
| ... r2 | rejected, draft | same | mixed | 4 (r1 + 1) | rep 4: 2026-12-08 10:18 | rep 4: 94,622 | - | rep 4: 210,362 | `20261207-201406` |
| ... r3 | published | same | mixed | 3 | 2026-12-08 15:42, 17:06, 17:35 | 75,728 / 78,553 / 85,735 | 78,553 | 168,165 / 174,600 / 190,671 | `20261208-011011-pgs0004-kds0025` |
| ... **r4** | published, replaces r3 | same | mixed | 3 | 2026-12-09 08:06, 08:34, 09:03 | 73,677 / 76,499 / 72,605 | **73,677** | 163,653 / 170,055 / 161,436 | `20261208-174734-kds0025` |
| DBC02-KDS-v3.6.28-AA **r1** | published | v3.6.28 `1ac95b5ce` | **only** | 3 | 2026-12-09 07:51, 08:20, 08:49 | 79,846 / 77,206 / 73,542 | **77,206** | 177,351 / 171,598 / 163,532 | `20261208-174734-kds0030` |

Raw files: `cases/<ID>/r<N>/raw/{1,2,3}/` hold `driver.json`, `collect.json`, `host_load.json`, `checks.json`,
`syscalls.json`, `engine.log`, and in `raw/1/` `settings.json` and `version.txt` (`raw_files` key of each
case.json). The full runs are in `/home/ukjin/bench-runs/dpa/runs/<run id>/`, outside the repository
(`reports/README.md:15`).

Per transaction type, p50 / p99 in ms:

| case | rep | NewOrder | Payment | OrderStatus | Delivery | StockLevel | server CPU us/tx usr+sys |
|---|---|---|---|---|---|---|---|
| v3.6.22-AA r4 (mixed) | 1 | 2.690 / 26.374 | 3.024 / 24.564 | 0.754 / 19.759 | 13.810 / 46.184 | 1.317 / 16.556 | 612 + 90 |
|  | 2 | 2.496 / 21.005 | 2.961 / 21.532 | 0.721 / 17.689 | 14.000 / 44.079 | 1.179 / 16.331 | 584 + 90 |
|  | 3 | 2.571 / 26.649 | 2.919 / 25.249 | 0.751 / 18.502 | 13.651 / 54.518 | 1.155 / 16.898 | 568 + 92 |
| v3.6.22-AA r3 (mixed) | 1 | 2.604 / 21.493 | 2.995 / 21.505 | 0.731 / 17.838 | 13.940 / 43.103 | 1.301 / 16.342 | 611 + 88 |
|  | 2 | 2.466 / 23.187 | 2.881 / 22.062 | 0.696 / 17.991 | 13.340 / 46.209 | 1.162 / 16.096 | 577 + 87 |
|  | 3 | 2.395 / 21.310 | 2.850 / 21.401 | 0.669 / 17.316 | 12.031 / 52.470 | 1.158 / 14.217 | 579 + 84 |
| v3.6.28-AA r1 (only) | 1 | 3.133 / 24.725 | 3.280 / 23.467 | 0.475 / 20.847 | 22.269 / 1,128.968 | 1.598 / 13.592 | 751 + 89 |
|  | 2 | 2.908 / 22.006 | 3.133 / 21.759 | 0.469 / 16.286 | 23.387 / 669.400 | 1.413 / 15.604 | 701 + 90 |
|  | 3 | 3.184 / 22.713 | 3.308 / 22.218 | 0.485 / 16.862 | 24.626 / 1,064.175 | 1.596 / 15.636 | 757 + 86 |

- Aborts, v3.6.22-AA r4: serialization 15 / 19 / 12, deadlocks 0 / 0 / 20, failed 0; v3.6.28-AA r1:
  serialization 12 / 11 / 21, failed 0 / 0 / 1 (`reps[].aborts`).
- Device probe before each rep (syncs in 2 s): r4 15,518 / 27,272 / 24,703; v3.6.28-AA r1 22,301 / 27,144 /
  27,347 (`reps[].host_load.device_probe.syncs`). Guard clean in every rep.
- Against PostgreSQL at C02 `[computed]`: KDS mixed r4 median 73,677 against PGS-17.12-AD r3 median 70,552 =
  **+4.4 %** (measured about 16 h apart, so the comparison crosses device states: weak); KDS mixed r3 median 78,553
  against the same PostgreSQL revision measured interleaved in one session = **+11.3 %**. The target is +50 %.

**Template cases deleted from the tree** (commits `7d1763a`, `f546ff7`, "Delete configs KDS-0001 to KDS-0024 /
KDS-0026 to KDS-0029 and their cases on the operator's word"; `git log --diff-filter=D -- cases configs`).
Their case files were **not read**; the figures below are those the archive's reports quote:

| config | scenario | engine | mode | NOPM | source |
|---|---|---|---|---|---|
| KDS-0008 / 0009 / 0010 (2 / 4 / 8 reactors) | C01 | v3.6.3 `eebfbbc62` | mixed | medians 33,382 / 21,343 / 14,115 (off: 30,623 / 18,279 / 15,985) | `reports/ckdbs-v3.6.3/2026-12-03-c01-template-ab-reactors/report.md:22-27`; unpublished exploration; raw under `raw/` there |
| KDS-0010 | C01 | v3.6.3 | mixed | 25,907 (1 rep) | `reports/ckdbs-v3.6.3/2026-12-03-c01-kds0010-1rep-vs-pg/report.md:19` |
| KDS-0011 / KDS-0012 | C02 | v3.6.4 `34c316050` | mixed / off | 48,611 / 42,021 medians (PGS-0001 53,871) | `reports/ckdbs-v3.6.4/2026-12-03-c02-pg-vs-kds-templates/report.md:28-33` |
| KDS-0026 (4 cores) | C02 | v3.6.22 | mixed (KDS-0025's settings) | 123,261 / 123,505 / 133,619 | `reports/ckdbs-v3.6.23/.../report.md:17` |
| KDS-0027 | C02 | v3.6.23 `8272997da` | mixed (KDS-0025's settings) | 99,078 / 97,978 / 96,211; rep 4 85,244 | same file `:18`, `:104` |
| KDS-0028 (spread 90) | C02 | v3.6.23 | mixed | 100,879 / 90,047 / 90,437; rep 4 86,872 | same file `:79-80`, `:105` |
| KDS-0013..0024, KDS-0029 | C02 | v3.6.10 .. v3.6.24 | not read | not read | deleted cases, in git history only |

That KDS-0026..0028 ran `mixed` is inferred from "KDS-0025's settings" (`report.md:16-18`); their config files
are deleted and were not read - `unverified`.

**KDS in C03 and C04: never measured.** The two queues that tried
(`harness/queues/queue-c03-c04-kds0025.sh:2-4`, `harness/queues/queue-c02-c03-c04-kds0027.sh:2-4`) stopped at
the 100-warehouse load: on v3.6.22 the loader was refused
(`/home/ukjin/bench-runs/dpa/smoke-c03-c04-kds0025.log:5-6`, "btree insert of key 1000017 would grow a level over
page 159, which is no longer the root"), and on v3.6.23 the load was stopped by hand; the report says so:
"C03 and C04 for KDS-0025 and KDS-0027 are **not measured**"
(`reports/ckdbs-v3.6.23/2026-12-08-c02-kds0027-kds0028/report.md:53-58`). No KDS base exists for 10 or 100
warehouses (`ls /home/ukjin/bench-runs/dpa/base/`: KDS bases are `-W1` only; PostgreSQL has W1, W10, W100).

**KDS in C01 at a current version: not measured.** The only C01 template runs are v3.6.3's exploration above,
whose own conclusion is that the template effect "cannot be judged" (pair ratios -33 % to +65 %) because the
device's write latency moved from 7.7 ms to 47 ms over the session (`report.md:15-16`, `:35-42`).

### 2.5 Where a templated call's time goes

**No file in the archive breaks a CALL down by the statements of its body, and none breaks waits down by
transaction type.** The KDS collector takes cumulative snapshots at the window's two marks - `sys.wait_stats`,
`sys.statement_stats`, `sys.lock_waits`, `sys.commit_wait_spans` and others (`harness/oltpc/src/collect.rs:247-261`)
- and samples nothing (`collect.json` keys `sample_ms` 0, `samples` 0). `sys.ash` is not read by the harness
(`grep` of `collect.rs`). Every CALL, of any template, lands in **one** `sys.statement_stats` row (one shape):
its `calls` delta (1,373,092) matches the driver's CALL count (1,373,058) to within 0.003 %.

What exists, for C02 only:

**(a) Wait classes, mode `mixed`, v3.6.22** `[measured: cases/DBC02-KDS-v3.6.22-AA/r4/case.json,
reps[].engine.waits and db_time_ms; exact counters; per-tx values computed]`

| rep | DB time a tx | `commit.wal_flush` | `app.lock_wait` | `cpu.on_cpu` | `sched.run_queue` | everything else |
|---|---|---|---|---|---|---|
| 1 | 6.00 ms | 4.35 ms (72.5 %) | 0.93 ms (15.5 %) | 0.59 ms (9.8 %) | 0.078 ms (1.3 %) | 0.9 % |
| 2 | 5.79 ms | 4.18 ms (72.2 %) | 0.92 ms (15.9 %) | 0.56 ms (9.7 %) | 0.071 ms (1.2 %) | 1.0 % |
| 3 | 6.10 ms | 4.53 ms (74.3 %) | 0.89 ms (14.6 %) | 0.54 ms (8.9 %) | 0.072 ms (1.2 %) | 1.0 % |

- Commit wait by span, rep 1 (`reps[0].engine.commit_wait.spans`): `w3_sync_wait` 5,147 s and `w4_sync` 1,861 s
  of 7,112 s - 72 % of the commit wait is spent waiting behind a sync already in flight, 26 % in the commit's
  own sync; 84.5 % of commits waited through 2 syncs (`syncs_waited`: 218,141 / 1,310,851 / 22,084 for 1 / 2 / 3).
  Mean commits a sync 1.46 (`engine.extra`, group commit batch).
- Lock: 1,016,417 lock waits, 1.50 ms each on average (1,519,927 ms / count); 0 deadlocks in reps 1-2.
- Mode `only`, v3.6.28 (`cases/DBC02-KDS-v3.6.28-AA/r1/case.json`), rep 1: `commit.wal_flush` 68.7 %,
  `app.lock_wait` 16.0 %, `cpu.on_cpu` 12.4 %, `sched.run_queue` 2.3 % of a 5.90 ms DB time a transaction.

**(b) Per statement shape, window deltas** `[computed by CLA from the raw snapshots:
cases/DBC02-KDS-v3.6.22-AA/r4/raw/{1,2}/collect.json and cases/DBC02-KDS-v3.6.28-AA/r1/raw/{1,2}/collect.json,
keys engine_end.statement_stats minus engine_start.statement_stats; columns shape_text, calls, refused,
total_us, max_us, rows_examined, pages, page_reads, cpu_us per collect.rs:257]`

| case, rep | shape | calls | refused | mean elapsed | **CPU a call** | share of all statement CPU |
|---|---|---|---|---|---|---|
| v3.6.22 mixed, rep 1 | every `CALL` (NewOrder L<=14 + Payment) | 1,373,092 | 6,821 | 5,838 us | **451 us** | 64.7 % |
| v3.6.22 mixed, rep 2 | every `CALL` | 1,427,072 | 6,963 | 5,638 us | **432 us** | 65.1 % |
| v3.6.28 only, rep 1 | every `CALL` (all five types; `oc_dl` x10) | 2,395,081 | 62,291 | 3,983 us | **425 us** | 78.9 % |
| v3.6.28 only, rep 2 | every `CALL` | 2,316,838 | 58,899 | 4,142 us | **397 us** | 79.0 % |

So at C02 in `mixed`, a CALL's 5.84 ms is 0.45 ms of CPU (7.7 %) and 5.39 ms of waiting (commit and lock).
The split of the 451 us between a NewOrder CALL (13 to 31 statements) and a Payment CALL (5 statements) is
**not in the archive** (one shape row) - `unverified`.

The same snapshot gives the CPU of the explicit prepared statements of the same run (mixed, rep 1), which is
what one statement costs through the named-statement path at C02:

| explicit statement (kind) | calls | CPU a call | mean elapsed |
|---|---|---|---|
| `UPDATE oc_stock ... WHERE s_key = ?` (keyed update) | 1,008,099 | 14.3 us | 14.9 us |
| `INSERT INTO oc_order_line VALUES (...)` (btree insert) | 1,008,099 | 17.7 us | 17.2 us |
| `SELECT s_quantity, s_dist_NN, s_data FROM oc_stock WHERE s_key = ?` (point read) | 1,008,099 | 9.4 us | 9.0 us |
| `SELECT i_price, i_name, i_data FROM oc_item WHERE i_id = ?` (point read, the pre-read) | 7,368,493 | 10.8 us | 10.3 us |
| `UPDATE oc_district SET d_next_o_id = d_next_o_id + 1 WHERE d_key = ?` | 67,247 | 21.3 us | 259.6 us (lock wait) |
| `INSERT INTO oc_orders VALUES (...)` | 67,247 | 31.0 us | 30.5 us |
| `INSERT INTO oc_new_order VALUES (...)` | 67,247 | 14.3 us | 13.8 us |
| `DELETE FROM oc_new_order WHERE no_key = ?` | 724,624 | 11.2 us | 242.6 us (lock wait) |
| `UPDATE oc_order_line ... WHERE ol_key >= ? AND ol_key <= ?` (window update) | 656,039 | 43.1 us | 43.5 us |
| `UPDATE oc_customer SET c_balance = c_balance + ?, ... WHERE c_key = ?` | 656,039 | 17.3 us | 17.5 us |
| `SELECT c_key FROM oc_customer WHERE c_d_key = ? AND c_last = ? ORDER BY c_first` (index read) | 461,025 | 49.1 us | 48.6 us |
| `SELECT ... FROM oc_orders WHERE o_c_key = ? ORDER BY o_key DESC LIMIT 1` (index read) | 65,260 | 345.8 us | 348.1 us |
| StockLevel join | 65,294 | 984.5 us | 984.0 us |
| `COMMIT` | 262,884 | 5.7 us | 4,030 us (commit wait) |

`[computed]` An explicit 15-line NewOrder sums to about 0.90 ms of statement CPU from these rows
(15.5 + 21.3 + 12.8 + 11.5 + 31.0 + 14.3 + 15 x (10.8 + 9.4 + 14.3 + 17.7) + 2.0 + 5.7). No per-call CPU for a
14-line NewOrder CALL exists to set beside it.

**(c) Whole-server CPU a transaction** (cgroup `cpu.stat`, `reps[].os.server_cpu_us_per_tx`): mixed v3.6.22
702 / 674 / 660 us; only v3.6.28 840 / 791 / 843 us; PostgreSQL at C02 450 us. Statement CPU summed over shapes
is 957 s of a 600 s window in mixed rep 1 (1.6 cores) against 1,149 s of cgroup CPU `[computed]`.

**(d) Older reports on what templates cost and buy:**

- C01, v3.6.3, off against mixed: server CPU a transaction +6 to +12 % with templates (387 -> 427, 525 -> 557,
  757 -> 846 us at 2 / 4 / 8 reactors), lock wait more than halved (0.15 -> 0.07, 0.15 -> 0.06, 0.13 -> 0.05 ms);
  the cause of the CPU rise is put on "the pre-reads before the CALL and the re-parse of the CALL text" and
  marked unverified (`reports/ckdbs-v3.6.3/2026-12-03-c01-template-ab-reactors/report.md:17`, `:51-57`).
- C02, v3.6.4, mixed against off: NOPM +16 % at the median (+4 % over the two reps with equal rest); commit wait
  7.45-8.56 ms against 6.97-10.69 ms a transaction; lock wait 1.22-1.35 against 1.76-2.06 ms; server CPU
  819-850 against 666-711 us (about +20 %); serialization aborts 16-26 a rep with templates, 0 without
  (`reports/ckdbs-v3.6.4/2026-12-03-c02-pg-vs-kds-templates/report.md:17-24`, `:37-48`, `:75`).
- C02, v3.6.22: 4 cores read the same as 8 (123,505 against 120,732, inside both CVs), "C02 being bound by row
  locks and the log, not by cores; unverified"
  (`reports/ckdbs-v3.6.23/2026-12-08-c02-kds0027-kds0028/report.md:50-52`).
- Five improvement proposals from writing the templates are indexed in `kdbs-imp/README.md:43-49` (IMP-001
  template bounds, IMP-002 no expression in a DML WHERE, IMP-003 "A CALL over KWP is a literal re-parse, and a
  session holds 64 named statements", IMP-004 a body cannot read a row it does not lock, IMP-005 computed key
  bounds). The proposal files themselves were **not read**.

**(e) C04 (single terminal) for KDS with templates: nothing.** No case, no report, no raw file. The only C04
breakdown in the archive is PostgreSQL's (section 2.3): 0.816 ms a transaction, 35 % client round-trip wait,
31 % WAL sync, 28 % CPU.

---

## 4. Not read, and unverified

- Not read: `harness/oltpc/src/collect.rs` beyond its KDS query list (`:247-261`); `pg.rs`, `mss.rs`;
  `harness/assemble.py`; `lib/insights.mjs`; `registry/*.json`; `hosts/`; `schema/`; the two v3.5.3 reports and
  the v3.6.1 report (all three are template-off runs by date; that is inferred from `kdbs-imp/README.md:53-55`,
  which dates `--templates` to 2026-12-02 - `unverified` for the v3.6.1 report); the `kdbs-imp/IMP-00x/`
  proposal files; every deleted case's `case.json`; the per-rep `engine.log` files; `syscalls.json` beyond one
  rep's keys.
- `unverified`: that the template texts as rendered in 1.3 (NewOrder) and the `CREATE TABLE` texts in 1.4 are
  byte-identical to what the server receives - they are transcriptions of the Rust format strings, not captures.
- `unverified`: the comparability of any KDS figure with a PostgreSQL figure of another session (the archive's
  own reports withdraw such comparisons, `reports/ckdbs-v3.6.23/.../report.md:113-119`).
- `unverified`: whether the 451 us of CPU a CALL at C02 holds at C04, where no lock conflict and no latch spin
  occurs (1,016,416 immediate lock conflicts in the C02 rep, `engine.locks.conflicts`).

---

## 5. Recommendations for TMPL-AB-001 (CLA's proposals, undecided)

1. **Recommendation:** take the consumer set from the mode the target names. `templates mixed` holds six kinds
   only: keyed update + RETURNING INTO (46.2 % of statements run in CALLs), btree INSERT with a named key and no
   RETURNING (38.5 %), btree INSERT + RETURNING INTO (3.7 %), plain keyed update (3.9 %), heap INSERT with a named
   key (3.9 %), point read (3.9 %). **Basis:** section 1.6. **Trade-off:** FOR UPDATE reads, keyed delete, CHECK,
   window updates, the join and the range read have a consumer only in `only` / `only-dlw`
   (configs KDS-v3.6.28-AA and -AB); building their forms serves those two cases and not the +50 % target's mode.
2. **Recommendation:** key a kept form by the template, not by the session's named statement. **Basis:** 48.8 %
   of `mixed`'s CALLs (40.91 of 83.91) are NewOrders sent as unnamed text parsed on every call, across 100
   template names (`tmpl.rs:297`, `oltpc.rs:734-735`, `kwp.rs:473-484`). **Trade-off:** the CALL text's own parse
   (name lookup, `2 + L` parameter marks) still runs per call unless that is kept too; what it costs is not in
   the archive.
3. **Recommendation:** the forms the consumers need must admit, in a keyed UPDATE's SET, `CASE WHEN`,
   `SUBSTRING(varchar param, a, b)::int64`, `varchar || varchar` and a `varchar(500)` assignment; in an INSERT's
   VALUES, arithmetic over carried names, `MOD`, and a carried `varchar(24)`; a key computed from a parameter and
   a carried name. **Basis:** section 1.3. **Trade-off:** a form that covers only bare-parameter SET and VALUES
   lists would miss all 777 of the NewOrder line statements per 100 transactions.
4. **Recommendation:** measure C04 for KDS before setting any bar on it. **Basis:** the archive holds no KDS
   measurement in C04, C03 or (at a current version) C01, and no 10- or 100-warehouse KDS base; C04 carries
   weight 0.3 and PostgreSQL's terminal transaction there averages 0.72 ms, so a CALL's 0.40-0.45 ms of CPU (read
   at C02, unverified at C04) would be most of the 0.48 ms a transaction the +50 % target allows there. **Trade-off:** a 10-warehouse load and
   3 reps cost about 45 min of the host under the archive's method, and the method is the operator's to name.
5. **Constraint:** at C02 CPU on core is 9-10 % of DB time against 72-74 % commit wait and 15-16 % lock wait
   (section 2.5 (a)). **Effect:** a form that only removes CPU is not expected to move C02 throughput by more
   than a few percent (estimate; basis: the wait shares; confidence low), and by the project's rule a change
   that gains neither throughput nor p50/p99 is rejected - the gain, if any, would show at C04 and in whatever
   shortening of lock hold time the CPU saving buys at C02.
