//! Templated transactions on KDS (`CREATE TEMPLATE` / `CALL`, ckdbs `docs/spec/template.md`, built after v3.5.3).
//!
//! `--templates off|only|mixed` picks, per transaction type, whether a terminal sends the transaction as client
//! statements inside BEGIN/COMMIT (explicit) or as one `CALL` of a registered template:
//!
//! | mode  | NewOrder | Payment | OrderStatus | Delivery | StockLevel |
//! |-------|----------|---------|-------------|----------|------------|
//! | off   | explicit | explicit| explicit    | explicit | explicit   |
//! | only  | CALL     | CALL    | CALL        | CALL ×10 | CALL       |
//! | mixed | CALL     | CALL    | explicit    | explicit | explicit   |
//!
//! What the template forms cannot hold, and what the driver does instead (each is counted in driver.json):
//! - A template takes at most 16 parameters and an UPDATE's WHERE takes no expression, so every stock key is its own
//!   parameter: a NewOrder of 15 lines needs 17 (district key, packed line data, 15 stock keys) and runs explicit.
//! - A body's SELECT that is not its last must lock its row (`FOR UPDATE`), and a VALUES list takes no subquery. So
//!   values from rows the transaction does not write are read by the client before the CALL, outside it: the item
//!   prices (ITEM is never written), the customer by last name (names are never written), the oldest undelivered
//!   order with its customer and its lines' sum (rows no other transaction changes until it is delivered; the body
//!   locks the NEW-ORDER row and refuses the call if another Delivery took it), and the district's next order id
//!   and the customer's last order for the two read-only transactions (at read committed each statement of the
//!   explicit form reads its own snapshot too).
//! - Delivery is one CALL per district (TPC-C 2.7.4.2 lets the ten districts be up to ten database transactions;
//!   unverified against the clause text): a body is at most 16 parameters and the order-line window is two of them.
//!
//! A refused CALL rolls back whole; the server retries none, so a TxnConflict is retried here as an explicit
//! transaction is.

use crate::engine::*;
use std::collections::BTreeMap;

pub const DISTRICTS: i64 = 10;
/// The most lines a NewOrder template takes: 16 parameters = district key + packed data + one stock key a line.
pub const MAX_LINES: i64 = 14;
pub const MIN_LINES: i64 = 5;

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Mode {
    Off,
    Only,
    Mixed,
}

impl Mode {
    pub fn parse(s: &str) -> Mode {
        match s {
            "off" => Mode::Off,
            "only" => Mode::Only,
            "mixed" => Mode::Mixed,
            other => panic!("--templates {other}: off, only or mixed"),
        }
    }
    pub fn name(self) -> &'static str {
        match self {
            Mode::Off => "off",
            Mode::Only => "only",
            Mode::Mixed => "mixed",
        }
    }
    /// Mixed: the two write transactions (88 % of the mix), where a CALL removes the round trips a row lock is held
    /// across; the read-only two and Delivery stay explicit (Delivery's CALL form splits it into ten transactions).
    pub fn covers(self, tx: &str) -> bool {
        match self {
            Mode::Off => false,
            Mode::Only => true,
            Mode::Mixed => matches!(tx, "new_order" | "payment"),
        }
    }
}

// Packed NewOrder data, 1-based SUBSTRING positions: c_key (12), all_local (1), w_id (6), then per line in stock-key
// order qty (2), price (6), remote (1). A stored template is one value of at most 8,144 bytes (head and plans
// included), so the body is written short: the order key is carried from its INSERT, OL_NUMBER is the line's place
// in stock-key order (the explicit form numbers lines as generated; which line gets which number is arbitrary).
const HEAD: usize = 19;
const LINE: usize = 9;

fn field(at: usize, len: usize) -> String {
    format!("SUBSTRING($v,{at},{len})::int64")
}

pub fn pack_head(ck: i64, all_local: i64, w: i64) -> String {
    format!("{ck:012}{all_local:01}{w:06}")
}

pub fn pack_line(qty: i64, price: i64, remote: i64) -> String {
    format!("{qty:02}{price:06}{remote:01}")
}

fn new_order(lines: i64, d: i64) -> String {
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
        // 2.4.2.2: S_QUANTITY drops by the order's quantity, raised by 91 when fewer than 10 would be left.
        b.push(format!(
            "UPDATE oc_stock SET s_quantity=s_quantity-{q}+CASE WHEN s_quantity>={q}+10 THEN 0 ELSE 91 END,s_ytd=s_ytd+{q},\
             s_order_cnt=s_order_cnt+1,s_remote_cnt=s_remote_cnt+{r} WHERE s_key=$s{i} RETURNING s_dist_{d:02} INTO $d{i};"
        ));
        b.push(format!("INSERT INTO oc_order_line VALUES($o*100+{i},$o,$oi,{i},MOD($s{i},1000000),$s{i}/1000000,$s{i},0,{q},{q}*{p},$d{i});"));
    }
    format!("CREATE TEMPLATE oc_no_l{lines}_d{d} ({}) AS\n{}\nEND", params.join(", "), b.join("\n"))
}

const PAYMENT: &str = "CREATE TEMPLATE oc_pay (w int64, dk int64, ck int64, amt int64, hid int64, bc varchar(100)) AS
  UPDATE oc_warehouse SET w_ytd = w_ytd + $amt WHERE w_id = $w RETURNING w_name INTO $w_name;
  UPDATE oc_district SET d_ytd = d_ytd + $amt WHERE d_key = $dk RETURNING d_name INTO $d_name;
  UPDATE oc_customer SET c_balance = c_balance - $amt, c_ytd_payment = c_ytd_payment + $amt, c_payment_cnt = c_payment_cnt + 1, c_data = CASE WHEN c_credit = 'BC' THEN SUBSTRING($bc || c_data, 1, 500) ELSE c_data END WHERE c_key = $ck;
  INSERT INTO oc_history VALUES ($hid, $ck, $dk, 2000000, $amt, SUBSTRING($w_name || '    ' || $d_name, 1, 24));
  SELECT c_first, c_middle, c_last, c_street_1, c_street_2, c_city, c_state, c_zip, c_phone, c_since, c_credit, c_credit_lim, c_discount, c_balance FROM oc_customer WHERE c_key = $ck;
END";

// One district's delivery. The NEW-ORDER row is locked first: a call whose order another Delivery took is refused
// (no row) and rolled back; the CHECK holds the client's read of the customer to the order's own.
const DELIVERY: &str = "CREATE TEMPLATE oc_dl (ok int64, lo int64, hi int64, car int64, ck int64, amt int64) AS
  SELECT no_d_key INTO $g FROM oc_new_order WHERE no_key = $ok FOR UPDATE;
  DELETE FROM oc_new_order WHERE no_key = $ok;
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok RETURNING o_c_key INTO $c;
  CHECK ($c = $ck);
  UPDATE oc_order_line SET ol_delivery_d = 3000000 WHERE ol_key >= $lo AND ol_key <= $hi;
  UPDATE oc_customer SET c_balance = c_balance + $amt, c_delivery_cnt = c_delivery_cnt + 1 WHERE c_key = $ck;
END";

const STOCK_LEVEL: &str = "CREATE TEMPLATE oc_sl (lo int64, hi int64, t int64) AS
  SELECT COUNT(DISTINCT oc_stock.s_i_id) FROM oc_order_line JOIN oc_stock ON oc_stock.s_key = oc_order_line.ol_s_key WHERE oc_order_line.ol_key >= $lo AND oc_order_line.ol_key <= $hi AND oc_stock.s_quantity < $t;
END";

const ORDER_STATUS: &str = "CREATE TEMPLATE oc_os (lo int64, hi int64) AS
  SELECT ol_i_id, ol_supply_w_id, ol_quantity, ol_amount, ol_delivery_d FROM oc_order_line WHERE ol_key >= $lo AND ol_key <= $hi;
END";

/// Every template a mode calls, (name, CREATE TEMPLATE text).
pub fn ddl(mode: Mode) -> Vec<(String, String)> {
    let mut v = Vec::new();
    if mode.covers("new_order") {
        for lines in MIN_LINES..=MAX_LINES {
            for d in 1..=DISTRICTS {
                v.push((format!("oc_no_l{lines}_d{d}"), new_order(lines, d)));
            }
        }
    }
    if mode.covers("payment") {
        v.push(("oc_pay".into(), PAYMENT.into()));
    }
    if mode.covers("delivery") {
        v.push(("oc_dl".into(), DELIVERY.into()));
    }
    if mode.covers("stock_level") {
        v.push(("oc_sl".into(), STOCK_LEVEL.into()));
    }
    if mode.covers("order_status") {
        v.push(("oc_os".into(), ORDER_STATUS.into()));
    }
    v
}

/// Drops and registers the mode's templates (admin, autocommit); returns how many.
pub fn register(e: &mut dyn Engine, mode: Mode) -> usize {
    let all = ddl(mode);
    for (name, sql) in &all {
        let _ = e.run(&format!("DROP TEMPLATE {name}"));
        e.run(sql).unwrap_or_else(|err| panic!("CREATE TEMPLATE {name}: {err}\n(templates need a KDBS build after v3.5.3)\n{sql}"));
    }
    all.len()
}

/// One connection's prepared CALL statements.
pub struct Calls {
    pub mode: Mode,
    /// NewOrder: CALL texts, sent unnamed (100 templates would exceed a session's 64 named statements).
    pub no: BTreeMap<(i64, i64), String>,
    pub pay: Option<Stmt>,
    pub dl: Option<Stmt>,
    pub sl: Option<Stmt>,
    pub os: Option<Stmt>,
}

pub fn prepare(e: &mut dyn Engine, mode: Mode) -> Calls {
    let mut c = Calls { mode, no: BTreeMap::new(), pay: None, dl: None, sl: None, os: None };
    if mode == Mode::Off {
        return c;
    }
    let mut p = |name: &str, n: usize| {
        let sql = format!("CALL {name}({})", vec!["?"; n].join(", "));
        e.prepare(&sql).unwrap_or_else(|err| panic!("{sql}: {err}"))
    };
    if mode.covers("new_order") {
        for lines in MIN_LINES..=MAX_LINES {
            for d in 1..=DISTRICTS {
                c.no.insert((lines, d), format!("CALL oc_no_l{lines}_d{d}({})", vec!["?"; 2 + lines as usize].join(", ")));
            }
        }
    }
    if mode.covers("payment") {
        c.pay = Some(p("oc_pay", 6));
    }
    if mode.covers("delivery") {
        c.dl = Some(p("oc_dl", 6));
    }
    if mode.covers("stock_level") {
        c.sl = Some(p("oc_sl", 3));
    }
    if mode.covers("order_status") {
        c.os = Some(p("oc_os", 2));
    }
    c
}

/// A carrying statement found no row: KDS answers NotFound (category 1) naming the template.
pub fn found_no_row(err: &DbError) -> bool {
    err.msg.starts_with("KDS 1:") && err.msg.contains("found no row")
}
