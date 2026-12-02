"""GB's three business bodies: one source for every GB driver and results file.

instructions/v3.2.0/workorder-gb-template-read-modify-write.md §3.1, §5.1.

Each body is held in three forms:

  target    the template GB builds toward: carriage (`INTO $name`) and
            `CHECK`. `CREATE TEMPLATE` admits it since GB-S2
            (docs/spec/template.md §4a); `tests/template_test.cpp`'s
            `TemplateCarriageTest` registers and calls the same three texts.
  explicit  the transaction a client runs today: `BEGIN`, the statements
            prepared by name, the client's own checks between them, `COMMIT`.
            A step is (sql with `?` holes, the arguments' names, what the
            client does with the reply).
  today     what `CREATE TEMPLATE` admits today: the writes only, every value
            the target carries passed in as a parameter. It is the lossy form
            (the client computed the carried values, under no hold) and exists
            for one purpose: a call's CPU beside the explicit transaction's.

The schemas are the scenarios' (tools/eqbench/src/scenarios/s0_stockmarket.rs,
s5_orderentry.rs) under GB's own names, and a ledger the scenarios do not hold.
Amounts are int64 minor units in the trade and the order entry, as the
scenarios keep them, and decimal(18,2) in the ledger, as the order's §3.1
writes it.
"""

SCHEMA = [
    # the ledger transfer
    "CREATE TABLE gb_accounts (id int64 PRIMARY KEY, owner int64, balance decimal(18,2)) BTREE",
    "CREATE TABLE gb_ledger (id int64 PRIMARY KEY, account int64, delta decimal(18,2), "
    "balance_after decimal(18,2)) HEAP",
    # the stock trade (s0_accounts, s0_trades)
    "CREATE TABLE gb_positions (id int64 PRIMARY KEY, user_id int64, balance int64, asset_qty int64, "
    "trade_count int64, opened_day int32) BTREE",
    "CREATE TABLE gb_trades (id int64 PRIMARY KEY, account_id int64, asset_id int64, side int32, "
    "qty int64, price int64, balance_after int64) HEAP",
    # the order entry's head (s5_districts, s5_stock, s5_orders)
    "CREATE TABLE gb_districts (d_key int64 PRIMARY KEY, d_w_id int64, d_name char(16), d_tax int64, "
    "d_ytd int64, d_next_o_id int64) BTREE",
    "CREATE TABLE gb_stock (s_key int64 PRIMARY KEY, s_w_id int64, s_i_id int64, s_quantity int64, "
    "s_ytd int64, s_order_cnt int64, s_remote_cnt int64, s_dist_info char(24)) BTREE",
    "CREATE TABLE gb_orders (o_key int64 PRIMARY KEY, o_d_key int64, o_id int64, o_c_key int64, "
    "o_entry_d int64, o_carrier_id int64, o_ol_cnt int64, o_all_local int64) BTREE",
]

TRANSFER = {
    "name": "gb_transfer",
    "target": """CREATE TEMPLATE gb_transfer (src int64, dst int64, amt decimal(18,2)) AS
  SELECT balance INTO $bal FROM gb_accounts WHERE id = $src FOR UPDATE;
  CHECK ($bal >= $amt);
  UPDATE gb_accounts SET balance = balance - $amt WHERE id = $src
    RETURNING balance INTO $src_after;
  UPDATE gb_accounts SET balance = balance + $amt WHERE id = $dst
    RETURNING balance INTO $dst_after;
  INSERT INTO gb_ledger (account, delta, balance_after) VALUES ($src, 0 - $amt, $src_after);
  INSERT INTO gb_ledger (account, delta, balance_after) VALUES ($dst, $amt, $dst_after);
END""",
    "explicit": [
        ("SELECT balance FROM gb_accounts WHERE id = ? FOR UPDATE", ("src",), "bal; the client refuses bal < amt"),
        ("UPDATE gb_accounts SET balance = balance - ? WHERE id = ? RETURNING balance", ("amt", "src"), "src_after"),
        ("UPDATE gb_accounts SET balance = balance + ? WHERE id = ? RETURNING balance", ("amt", "dst"), "dst_after"),
        ("INSERT INTO gb_ledger (account, delta, balance_after) VALUES (?, 0 - ?, ?)", ("src", "amt", "src_after"), ""),
        ("INSERT INTO gb_ledger (account, delta, balance_after) VALUES (?, ?, ?)", ("dst", "amt", "dst_after"), ""),
    ],
    "today": """CREATE TEMPLATE gb_transfer_today (src int64, dst int64, amt decimal(18,2),
                                   src_after decimal(18,2), dst_after decimal(18,2)) AS
  UPDATE gb_accounts SET balance = balance - $amt WHERE id = $src;
  UPDATE gb_accounts SET balance = balance + $amt WHERE id = $dst;
  INSERT INTO gb_ledger (account, delta, balance_after) VALUES ($src, 0 - $amt, $src_after);
  INSERT INTO gb_ledger (account, delta, balance_after) VALUES ($dst, $amt, $dst_after);
END""",
}

TRADE = {
    "name": "gb_trade",
    "target": """CREATE TEMPLATE gb_trade (buyer int64, seller int64, asset int64, qty int64, price int64) AS
  UPDATE gb_positions SET balance = balance - $qty * $price, asset_qty = asset_qty + $qty,
                          trade_count = trade_count + 1 WHERE id = $buyer
    RETURNING balance INTO $buyer_after;
  CHECK ($buyer_after >= 0);
  UPDATE gb_positions SET balance = balance + $qty * $price, asset_qty = asset_qty - $qty,
                          trade_count = trade_count + 1 WHERE id = $seller
    RETURNING balance, asset_qty INTO $seller_after, $seller_qty;
  CHECK ($seller_qty >= 0);
  INSERT INTO gb_trades (account_id, asset_id, side, qty, price, balance_after)
    VALUES ($buyer, $asset, 1, $qty, $price, $buyer_after);
  INSERT INTO gb_trades (account_id, asset_id, side, qty, price, balance_after)
    VALUES ($seller, $asset, 2, $qty, $price, $seller_after);
END""",
    "explicit": [
        ("UPDATE gb_positions SET balance = balance - ? * ?, asset_qty = asset_qty + ?, "
         "trade_count = trade_count + 1 WHERE id = ? RETURNING balance",
         ("qty", "price", "qty", "buyer"), "buyer_after; the client rolls back below 0"),
        ("UPDATE gb_positions SET balance = balance + ? * ?, asset_qty = asset_qty - ?, "
         "trade_count = trade_count + 1 WHERE id = ? RETURNING balance, asset_qty",
         ("qty", "price", "qty", "seller"), "seller_after, seller_qty; the client rolls back below 0"),
        ("INSERT INTO gb_trades (account_id, asset_id, side, qty, price, balance_after) VALUES (?, ?, 1, ?, ?, ?)",
         ("buyer", "asset", "qty", "price", "buyer_after"), ""),
        ("INSERT INTO gb_trades (account_id, asset_id, side, qty, price, balance_after) VALUES (?, ?, 2, ?, ?, ?)",
         ("seller", "asset", "qty", "price", "seller_after"), ""),
    ],
    "today": """CREATE TEMPLATE gb_trade_today (buyer int64, seller int64, asset int64, qty int64, price int64,
                                buyer_after int64, seller_after int64) AS
  UPDATE gb_positions SET balance = balance - $qty * $price, asset_qty = asset_qty + $qty,
                          trade_count = trade_count + 1 WHERE id = $buyer;
  UPDATE gb_positions SET balance = balance + $qty * $price, asset_qty = asset_qty - $qty,
                          trade_count = trade_count + 1 WHERE id = $seller;
  INSERT INTO gb_trades (account_id, asset_id, side, qty, price, balance_after)
    VALUES ($buyer, $asset, 1, $qty, $price, $buyer_after);
  INSERT INTO gb_trades (account_id, asset_id, side, qty, price, balance_after)
    VALUES ($seller, $asset, 2, $qty, $price, $seller_after);
END""",
}

# The order entry's head: the order's number is the district row's, and the
# stock left decides the call. An order's lines are a repeated part (GB-Q9)
# and are not in the body; one line's stock stands for them here.
ORDER_ENTRY = {
    "name": "gb_order_entry",
    "target": """CREATE TEMPLATE gb_order_entry (d int64, c int64, s int64, qty int64, now int64) AS
  UPDATE gb_districts SET d_next_o_id = d_next_o_id + 1 WHERE d_key = $d
    RETURNING d_next_o_id INTO $next;
  INSERT INTO gb_orders (o_key, o_d_key, o_id, o_c_key, o_entry_d, o_carrier_id, o_ol_cnt, o_all_local)
    VALUES ($d * 10000000 + $next - 1, $d, $next - 1, $c, $now, 0, 1, 1);
  UPDATE gb_stock SET s_quantity = s_quantity - $qty, s_ytd = s_ytd + $qty,
                      s_order_cnt = s_order_cnt + 1 WHERE s_key = $s
    RETURNING s_quantity INTO $left;
  CHECK ($left >= 0);
END""",
    "explicit": [
        ("UPDATE gb_districts SET d_next_o_id = d_next_o_id + 1 WHERE d_key = ? RETURNING d_next_o_id", ("d",), "next"),
        ("INSERT INTO gb_orders (o_key, o_d_key, o_id, o_c_key, o_entry_d, o_carrier_id, o_ol_cnt, o_all_local) "
         "VALUES (?, ?, ?, ?, ?, 0, 1, 1)", ("o_key", "d", "o_id", "c", "now"),
         "o_key = d * 10000000 + next - 1 and o_id = next - 1, computed by the client"),
        ("UPDATE gb_stock SET s_quantity = s_quantity - ?, s_ytd = s_ytd + ?, s_order_cnt = s_order_cnt + 1 "
         "WHERE s_key = ? RETURNING s_quantity", ("qty", "qty", "s"), "left; the client rolls back below 0"),
    ],
    "today": """CREATE TEMPLATE gb_order_entry_today (d int64, c int64, s int64, qty int64, now int64, next int64) AS
  UPDATE gb_districts SET d_next_o_id = d_next_o_id + 1 WHERE d_key = $d;
  INSERT INTO gb_orders (o_key, o_d_key, o_id, o_c_key, o_entry_d, o_carrier_id, o_ol_cnt, o_all_local)
    VALUES ($d * 10000000 + $next - 1, $d, $next - 1, $c, $now, 0, 1, 1);
  UPDATE gb_stock SET s_quantity = s_quantity - $qty, s_ytd = s_ytd + $qty,
                      s_order_cnt = s_order_cnt + 1 WHERE s_key = $s;
END""",
}

BODIES = [TRANSFER, TRADE, ORDER_ENTRY]
