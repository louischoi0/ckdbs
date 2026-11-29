## s1c1: BASE=old TEST=new (cpu_us per call by shape, calls >= 50, top 14 by total CPU)
SELECT  calls=    1336 cpu old= 116.747 new= 115.217   -1.3% floor=  2.2% comp old=3.33 new=3.31 | SELECT t.symbol_id t.ret_bp t.mom5_bp t.mom20_bp t.mom60_bp t.mom120_bp t.vol10_bp t.vol20_bp t
SELECT  calls=     189 cpu old= 361.365 new= 393.683   +8.9% floor=  3.1% comp old=1.74 new=1.94 | SELECT * FROM s1_daily_stats WHERE symbol_id = 1
SELECT  calls=     472 cpu old= 105.263 new= 106.767   +1.4% floor=  2.7% comp old=1.02 new=1.13 | SELECT * FROM s1_daily_stats WHERE session_no = 305
INSERT  calls=    8006 cpu old=   5.253 new=   5.430   +3.4% floor= 17.7% comp old=0.00 new=0.00 | INSERT INTO s1_write_probe VALUES (1099511627776 0 0 0 0)
INSERT  calls=   10086 cpu old=   4.046 new=   4.081   +0.8% floor=  0.5% comp old=0.00 new=0.00 | INSERT INTO s1_daily_stats VALUES (1099511627776 1 1 0 0 0 0 0 0 0 0 0)
SELECT  calls=      69 cpu old= 365.754 new= 363.812   -0.5% floor=  0.2% comp old=1.09 new=1.07 | SELECT COUNT(*) MIN(close) MAX(close) SUM(volume) FROM s1_daily_bars
SELECT  calls=     224 cpu old= 104.821 new= 105.692   +0.8% floor=  2.7% comp old=1.24 new=1.26 | SELECT symbol_id COUNT(*) SUM(ret_bp) FROM s1_daily_stats WHERE session_no = 305 GROUP BY symbo
INSERT  calls=   10086 cpu old=   2.022 new=   2.069   +2.3% floor=  0.7% comp old=0.00 new=0.00 | INSERT INTO s1_daily_bars VALUES (1099511627776 1 1 0 457584 458662 456889 457584 48673515)
SELECT  calls=     472 cpu old=  35.778 new=  45.911  +28.3% floor=  2.4% comp old=1.00 new=1.03 | SELECT * FROM s1_daily_bars WHERE id BETWEEN 890 AND 1090
INSERT  calls=    1266 cpu old=   3.776 new=   3.660   -3.1% floor= 15.3% comp old=0.00 new=0.00 | INSERT INTO s1_sessions VALUES (1099511627776 0 1995 1 0)
INSERT  calls=     478 cpu old=   8.006 new=   6.657  -16.9% floor= 15.2% comp old=0.00 new=0.00 | INSERT INTO s1_model_results VALUES (1099511627776 1 0 21 0 0 0 0)
SELECT  calls=     211 cpu old=  16.806 new=  16.943   +0.8% floor=  3.9% comp old=3.10 new=3.27 | SELECT r.period_no r.pnl_bp r.equity_bp r.trades m.name FROM s1_model_results AS r JOIN s1_mode
SELECT  calls=     472 cpu old=   4.123 new=   3.008  -27.0% floor=  0.9% comp old=1.84 new=0.74 | SELECT b.close s.ticker e.code FROM s1_daily_bars AS b JOIN s1_symbols AS s ON b.symbol_id = s.
COMMIT  calls=     331 cpu old=   3.459 new=   3.429   -0.9% floor= 13.1% comp old=0.00 new=0.00 | COMMIT

## bs1c1: BASE=old TEST=new (cpu_us per call by shape, calls >= 50, top 14 by total CPU)
SELECT  calls=    1336 cpu old= 114.927 new= 115.594   +0.6% floor=  0.9% comp old=3.40 new=3.47 | SELECT t.symbol_id t.ret_bp t.mom5_bp t.mom20_bp t.mom60_bp t.mom120_bp t.vol10_bp t.vol20_bp t
SELECT  calls=     189 cpu old= 352.751 new= 394.228  +11.8% floor=  5.0% comp old=1.84 new=1.70 | SELECT * FROM s1_daily_stats WHERE symbol_id = 1
SELECT  calls=     472 cpu old= 105.515 new= 106.504   +0.9% floor=  0.4% comp old=1.01 new=1.10 | SELECT * FROM s1_daily_stats WHERE session_no = 305
INSERT  calls=    8006 cpu old=   5.305 new=   5.779   +9.0% floor= 24.3% comp old=0.00 new=0.00 | INSERT INTO s1_write_probe VALUES (1099511627776 0 0 0 0)
INSERT  calls=   10086 cpu old=   4.066 new=   4.090   +0.6% floor=  0.3% comp old=0.00 new=0.00 | INSERT INTO s1_daily_stats VALUES (1099511627776 1 1 0 0 0 0 0 0 0 0 0)
SELECT  calls=      69 cpu old= 366.159 new= 363.348   -0.8% floor=  0.4% comp old=1.13 new=1.10 | SELECT COUNT(*) MIN(close) MAX(close) SUM(volume) FROM s1_daily_bars
SELECT  calls=     224 cpu old= 105.183 new= 105.683   +0.5% floor=  0.4% comp old=1.22 new=1.25 | SELECT symbol_id COUNT(*) SUM(ret_bp) FROM s1_daily_stats WHERE session_no = 305 GROUP BY symbo
INSERT  calls=   10086 cpu old=   2.037 new=   2.063   +1.3% floor=  3.6% comp old=0.00 new=0.00 | INSERT INTO s1_daily_bars VALUES (1099511627776 1 1 0 457584 458662 456889 457584 48673515)
SELECT  calls=     472 cpu old=  35.004 new=  46.011  +31.4% floor=  2.5% comp old=0.99 new=1.02 | SELECT * FROM s1_daily_bars WHERE id BETWEEN 890 AND 1090
INSERT  calls=    1266 cpu old=   3.700 new=   3.881   +4.9% floor=  6.4% comp old=0.00 new=0.00 | INSERT INTO s1_sessions VALUES (1099511627776 0 1995 1 0)
INSERT  calls=     478 cpu old=   8.322 new=   8.791   +5.6% floor= 52.5% comp old=0.00 new=0.00 | INSERT INTO s1_model_results VALUES (1099511627776 1 0 21 0 0 0 0)
SELECT  calls=     211 cpu old=  17.123 new=  17.171   +0.3% floor=  2.3% comp old=3.27 new=3.35 | SELECT r.period_no r.pnl_bp r.equity_bp r.trades m.name FROM s1_model_results AS r JOIN s1_mode
SELECT  calls=     472 cpu old=   4.144 new=   3.011  -27.4% floor=  0.4% comp old=1.87 new=0.74 | SELECT b.close s.ticker e.code FROM s1_daily_bars AS b JOIN s1_symbols AS s ON b.symbol_id = s.
COMMIT  calls=     331 cpu old=   3.450 new=   3.426   -0.7% floor=  5.1% comp old=0.00 new=0.00 | COMMIT

## bs1c1: BASE=oldr TEST=new (cpu_us per call by shape, calls >= 50, top 14 by total CPU)
SELECT  calls=    1336 cpu old= 115.862 new= 115.594   -0.2% floor=  0.9% comp old=3.60 new=3.47 | SELECT t.symbol_id t.ret_bp t.mom5_bp t.mom20_bp t.mom60_bp t.mom120_bp t.vol10_bp t.vol20_bp t
SELECT  calls=     189 cpu old= 350.804 new= 394.228  +12.4% floor=  2.4% comp old=2.20 new=1.70 | SELECT * FROM s1_daily_stats WHERE symbol_id = 1
SELECT  calls=     472 cpu old= 105.364 new= 106.504   +1.1% floor=  0.7% comp old=1.18 new=1.10 | SELECT * FROM s1_daily_stats WHERE session_no = 305
INSERT  calls=    8006 cpu old=   5.836 new=   5.779   -1.0% floor=  5.6% comp old=0.00 new=0.00 | INSERT INTO s1_write_probe VALUES (1099511627776 0 0 0 0)
INSERT  calls=   10086 cpu old=   4.244 new=   4.090   -3.6% floor=  1.8% comp old=0.00 new=0.00 | INSERT INTO s1_daily_stats VALUES (1099511627776 1 1 0 0 0 0 0 0 0 0 0)
SELECT  calls=      69 cpu old= 367.333 new= 363.348   -1.1% floor=  0.7% comp old=1.16 new=1.10 | SELECT COUNT(*) MIN(close) MAX(close) SUM(volume) FROM s1_daily_bars
SELECT  calls=     224 cpu old= 105.223 new= 105.683   +0.4% floor=  0.2% comp old=1.30 new=1.25 | SELECT symbol_id COUNT(*) SUM(ret_bp) FROM s1_daily_stats WHERE session_no = 305 GROUP BY symbo
INSERT  calls=   10086 cpu old=   2.181 new=   2.063   -5.4% floor=  0.7% comp old=0.00 new=0.00 | INSERT INTO s1_daily_bars VALUES (1099511627776 1 1 0 457584 458662 456889 457584 48673515)
SELECT  calls=     472 cpu old=  35.595 new=  46.011  +29.3% floor=  1.3% comp old=1.04 new=1.02 | SELECT * FROM s1_daily_bars WHERE id BETWEEN 890 AND 1090
INSERT  calls=    1266 cpu old=   3.912 new=   3.881   -0.8% floor= 15.2% comp old=0.00 new=0.00 | INSERT INTO s1_sessions VALUES (1099511627776 0 1995 1 0)
INSERT  calls=     478 cpu old=   9.944 new=   8.791  -11.6% floor= 22.0% comp old=0.00 new=0.00 | INSERT INTO s1_model_results VALUES (1099511627776 1 0 21 0 0 0 0)
SELECT  calls=     211 cpu old=  16.981 new=  17.171   +1.1% floor=  2.0% comp old=3.28 new=3.35 | SELECT r.period_no r.pnl_bp r.equity_bp r.trades m.name FROM s1_model_results AS r JOIN s1_mode
SELECT  calls=     472 cpu old=   4.286 new=   3.011  -29.8% floor=  1.3% comp old=1.97 new=0.74 | SELECT b.close s.ticker e.code FROM s1_daily_bars AS b JOIN s1_symbols AS s ON b.symbol_id = s.
SELECT  calls=     472 cpu old=   2.485 new=   2.006  -19.3% floor=  1.8% comp old=0.92 new=0.50 | SELECT * FROM s1_daily_bars WHERE id = 890

## s1c4: BASE=old TEST=new (cpu_us per call by shape, calls >= 50, top 14 by total CPU)
SELECT  calls=    1336 cpu old= 132.209 new= 131.504   -0.5% floor= 23.5% comp old=4.33 new=4.29 | SELECT t.symbol_id t.ret_bp t.mom5_bp t.mom20_bp t.mom60_bp t.mom120_bp t.vol10_bp t.vol20_bp t
SELECT  calls=     189 cpu old= 351.931 new= 396.693  +12.7% floor=  1.0% comp old=1.61 new=1.89 | SELECT * FROM s1_daily_stats WHERE symbol_id = 1
SELECT  calls=     472 cpu old= 108.424 new= 108.956   +0.5% floor=  2.0% comp old=1.05 new=1.14 | SELECT * FROM s1_daily_stats WHERE session_no = 305
INSERT  calls=    8006 cpu old=   5.694 new=   5.633   -1.1% floor= 28.5% comp old=0.00 new=0.00 | INSERT INTO s1_write_probe VALUES (1099511627776 0 0 0 0)
INSERT  calls=   10086 cpu old=   4.320 new=   4.363   +1.0% floor=  1.5% comp old=0.00 new=0.00 | INSERT INTO s1_daily_stats VALUES (1099511627776 1 1 0 0 0 0 0 0 0 0 0)
SELECT  calls=      69 cpu old= 366.812 new= 368.478   +0.5% floor=  1.9% comp old=1.07 new=1.13 | SELECT COUNT(*) MIN(close) MAX(close) SUM(volume) FROM s1_daily_bars
SELECT  calls=     224 cpu old= 109.473 new= 108.531   -0.9% floor=  3.0% comp old=1.32 new=1.29 | SELECT symbol_id COUNT(*) SUM(ret_bp) FROM s1_daily_stats WHERE session_no = 305 GROUP BY symbo
INSERT  calls=   10086 cpu old=   2.196 new=   2.225   +1.3% floor=  0.7% comp old=0.00 new=0.00 | INSERT INTO s1_daily_bars VALUES (1099511627776 1 1 0 457584 458662 456889 457584 48673515)
SELECT  calls=     472 cpu old=  35.956 new=  46.072  +28.1% floor=  1.8% comp old=0.99 new=1.10 | SELECT * FROM s1_daily_bars WHERE id BETWEEN 890 AND 1090
INSERT  calls=    1266 cpu old=   4.192 new=   4.871  +16.2% floor=  9.4% comp old=0.00 new=0.00 | INSERT INTO s1_sessions VALUES (1099511627776 0 1995 1 0)
SELECT  calls=     211 cpu old=  21.626 new=  21.905   +1.3% floor=  1.2% comp old=3.11 new=3.41 | SELECT r.period_no r.pnl_bp r.equity_bp r.trades m.name FROM s1_model_results AS r JOIN s1_mode
INSERT  calls=     478 cpu old=   8.276 new=  10.517  +27.1% floor= 57.9% comp old=0.00 new=0.00 | INSERT INTO s1_model_results VALUES (1099511627776 1 0 21 0 0 0 0)
SELECT  calls=     472 cpu old=   4.470 new=   3.275  -26.7% floor=  2.6% comp old=1.89 new=0.76 | SELECT b.close s.ticker e.code FROM s1_daily_bars AS b JOIN s1_symbols AS s ON b.symbol_id = s.
COMMIT  calls=     331 cpu old=   4.429 new=   4.408   -0.5% floor=  5.7% comp old=0.00 new=0.00 | COMMIT

## bs1c4: BASE=old TEST=new (cpu_us per call by shape, calls >= 50, top 14 by total CPU)
SELECT  calls=    1336 cpu old= 131.669 new= 135.462   +2.9% floor=  7.7% comp old=4.22 new=4.44 | SELECT t.symbol_id t.ret_bp t.mom5_bp t.mom20_bp t.mom60_bp t.mom120_bp t.vol10_bp t.vol20_bp t
SELECT  calls=     189 cpu old= 355.101 new= 388.090   +9.3% floor=  4.1% comp old=2.32 new=2.24 | SELECT * FROM s1_daily_stats WHERE symbol_id = 1
SELECT  calls=     472 cpu old= 107.684 new= 108.883   +1.1% floor=  3.4% comp old=1.08 new=1.11 | SELECT * FROM s1_daily_stats WHERE session_no = 305
INSERT  calls=    8006 cpu old=   6.120 new=   6.162   +0.7% floor= 22.3% comp old=0.00 new=0.00 | INSERT INTO s1_write_probe VALUES (1099511627776 0 0 0 0)
INSERT  calls=   10086 cpu old=   4.359 new=   4.382   +0.5% floor=  3.2% comp old=0.00 new=0.00 | INSERT INTO s1_daily_stats VALUES (1099511627776 1 1 0 0 0 0 0 0 0 0 0)
SELECT  calls=      69 cpu old= 369.362 new= 369.406   +0.0% floor=  5.4% comp old=1.09 new=1.14 | SELECT COUNT(*) MIN(close) MAX(close) SUM(volume) FROM s1_daily_bars
SELECT  calls=     224 cpu old= 108.754 new= 108.634   -0.1% floor=  1.5% comp old=1.24 new=1.29 | SELECT symbol_id COUNT(*) SUM(ret_bp) FROM s1_daily_stats WHERE session_no = 305 GROUP BY symbo
INSERT  calls=   10086 cpu old=   2.198 new=   2.221   +1.0% floor=  3.2% comp old=0.00 new=0.00 | INSERT INTO s1_daily_bars VALUES (1099511627776 1 1 0 457584 458662 456889 457584 48673515)
SELECT  calls=     472 cpu old=  35.896 new=  46.081  +28.4% floor=  4.1% comp old=1.04 new=1.04 | SELECT * FROM s1_daily_bars WHERE id BETWEEN 890 AND 1090
INSERT  calls=    1266 cpu old=   4.372 new=   4.355   -0.4% floor= 10.9% comp old=0.00 new=0.00 | INSERT INTO s1_sessions VALUES (1099511627776 0 1995 1 0)
SELECT  calls=     211 cpu old=  21.801 new=  22.218   +1.9% floor=  3.5% comp old=3.27 new=3.45 | SELECT r.period_no r.pnl_bp r.equity_bp r.trades m.name FROM s1_model_results AS r JOIN s1_mode
INSERT  calls=     478 cpu old=   9.326 new=   9.192   -1.4% floor= 48.1% comp old=0.00 new=0.00 | INSERT INTO s1_model_results VALUES (1099511627776 1 0 21 0 0 0 0)
SELECT  calls=     472 cpu old=   4.439 new=   3.284  -26.0% floor=  1.6% comp old=1.87 new=0.77 | SELECT b.close s.ticker e.code FROM s1_daily_bars AS b JOIN s1_symbols AS s ON b.symbol_id = s.
COMMIT  calls=     331 cpu old=   4.489 new=   4.535   +1.0% floor=  5.0% comp old=0.00 new=0.00 | COMMIT

## bs1c4: BASE=oldr TEST=new (cpu_us per call by shape, calls >= 50, top 14 by total CPU)
SELECT  calls=    1336 cpu old= 131.325 new= 135.462   +3.2% floor=  1.8% comp old=4.59 new=4.44 | SELECT t.symbol_id t.ret_bp t.mom5_bp t.mom20_bp t.mom60_bp t.mom120_bp t.vol10_bp t.vol20_bp t
SELECT  calls=     189 cpu old= 353.937 new= 388.090   +9.6% floor=  3.9% comp old=2.20 new=2.24 | SELECT * FROM s1_daily_stats WHERE symbol_id = 1
SELECT  calls=     472 cpu old= 108.091 new= 108.883   +0.7% floor=  1.4% comp old=1.12 new=1.11 | SELECT * FROM s1_daily_stats WHERE session_no = 305
INSERT  calls=    8006 cpu old=   6.097 new=   6.162   +1.1% floor= 32.8% comp old=0.00 new=0.00 | INSERT INTO s1_write_probe VALUES (1099511627776 0 0 0 0)
INSERT  calls=   10086 cpu old=   4.499 new=   4.382   -2.6% floor=  5.1% comp old=0.00 new=0.00 | INSERT INTO s1_daily_stats VALUES (1099511627776 1 1 0 0 0 0 0 0 0 0 0)
SELECT  calls=      69 cpu old= 365.725 new= 369.406   +1.0% floor=  2.2% comp old=1.17 new=1.14 | SELECT COUNT(*) MIN(close) MAX(close) SUM(volume) FROM s1_daily_bars
SELECT  calls=     224 cpu old= 108.473 new= 108.634   +0.1% floor=  2.2% comp old=1.32 new=1.29 | SELECT symbol_id COUNT(*) SUM(ret_bp) FROM s1_daily_stats WHERE session_no = 305 GROUP BY symbo
INSERT  calls=   10086 cpu old=   2.335 new=   2.221   -4.9% floor=  1.9% comp old=0.00 new=0.00 | INSERT INTO s1_daily_bars VALUES (1099511627776 1 1 0 457584 458662 456889 457584 48673515)
SELECT  calls=     472 cpu old=  36.013 new=  46.081  +28.0% floor=  1.7% comp old=1.04 new=1.04 | SELECT * FROM s1_daily_bars WHERE id BETWEEN 890 AND 1090
INSERT  calls=    1266 cpu old=   4.671 new=   4.355   -6.7% floor= 10.1% comp old=0.00 new=0.00 | INSERT INTO s1_sessions VALUES (1099511627776 0 1995 1 0)
SELECT  calls=     211 cpu old=  22.047 new=  22.218   +0.8% floor=  5.0% comp old=3.32 new=3.45 | SELECT r.period_no r.pnl_bp r.equity_bp r.trades m.name FROM s1_model_results AS r JOIN s1_mode
INSERT  calls=     478 cpu old=   8.720 new=   9.192   +5.4% floor= 65.9% comp old=0.00 new=0.00 | INSERT INTO s1_model_results VALUES (1099511627776 1 0 21 0 0 0 0)
SELECT  calls=     472 cpu old=   4.627 new=   3.284  -29.0% floor=  2.2% comp old=2.02 new=0.77 | SELECT b.close s.ticker e.code FROM s1_daily_bars AS b JOIN s1_symbols AS s ON b.symbol_id = s.
COMMIT  calls=     331 cpu old=   4.511 new=   4.535   +0.5% floor=  3.3% comp old=0.00 new=0.00 | COMMIT

## bs1c1: BASE=old TEST=oldr (cpu_us per call by shape, calls >= 50, top 14 by total CPU)
SELECT  calls=    1336 cpu old= 114.927 new= 115.862   +0.8% floor=  0.9% comp old=3.40 new=3.60 | SELECT t.symbol_id t.ret_bp t.mom5_bp t.mom20_bp t.mom60_bp t.mom120_bp t.vol10_bp t.vol20_bp t
SELECT  calls=     189 cpu old= 352.751 new= 350.804   -0.6% floor=  5.0% comp old=1.84 new=2.20 | SELECT * FROM s1_daily_stats WHERE symbol_id = 1
SELECT  calls=     472 cpu old= 105.515 new= 105.364   -0.1% floor=  0.4% comp old=1.01 new=1.18 | SELECT * FROM s1_daily_stats WHERE session_no = 305
INSERT  calls=    8006 cpu old=   5.305 new=   5.836  +10.0% floor= 24.3% comp old=0.00 new=0.00 | INSERT INTO s1_write_probe VALUES (1099511627776 0 0 0 0)
INSERT  calls=   10086 cpu old=   4.066 new=   4.244   +4.4% floor=  0.3% comp old=0.00 new=0.00 | INSERT INTO s1_daily_stats VALUES (1099511627776 1 1 0 0 0 0 0 0 0 0 0)
SELECT  calls=      69 cpu old= 366.159 new= 367.333   +0.3% floor=  0.4% comp old=1.13 new=1.16 | SELECT COUNT(*) MIN(close) MAX(close) SUM(volume) FROM s1_daily_bars
SELECT  calls=     224 cpu old= 105.183 new= 105.223   +0.0% floor=  0.4% comp old=1.22 new=1.30 | SELECT symbol_id COUNT(*) SUM(ret_bp) FROM s1_daily_stats WHERE session_no = 305 GROUP BY symbo
INSERT  calls=   10086 cpu old=   2.037 new=   2.181   +7.1% floor=  3.6% comp old=0.00 new=0.00 | INSERT INTO s1_daily_bars VALUES (1099511627776 1 1 0 457584 458662 456889 457584 48673515)
SELECT  calls=     472 cpu old=  35.004 new=  35.595   +1.7% floor=  2.5% comp old=0.99 new=1.04 | SELECT * FROM s1_daily_bars WHERE id BETWEEN 890 AND 1090
INSERT  calls=    1266 cpu old=   3.700 new=   3.912   +5.7% floor=  6.4% comp old=0.00 new=0.00 | INSERT INTO s1_sessions VALUES (1099511627776 0 1995 1 0)
INSERT  calls=     478 cpu old=   8.322 new=   9.944  +19.5% floor= 52.5% comp old=0.00 new=0.00 | INSERT INTO s1_model_results VALUES (1099511627776 1 0 21 0 0 0 0)
SELECT  calls=     211 cpu old=  17.123 new=  16.981   -0.8% floor=  2.3% comp old=3.27 new=3.28 | SELECT r.period_no r.pnl_bp r.equity_bp r.trades m.name FROM s1_model_results AS r JOIN s1_mode
SELECT  calls=     472 cpu old=   4.144 new=   4.286   +3.4% floor=  0.4% comp old=1.87 new=1.97 | SELECT b.close s.ticker e.code FROM s1_daily_bars AS b JOIN s1_symbols AS s ON b.symbol_id = s.
COMMIT  calls=     331 cpu old=   3.450 new=   3.526   +2.2% floor=  5.1% comp old=0.00 new=0.00 | COMMIT

## bs1c4: BASE=old TEST=oldr (cpu_us per call by shape, calls >= 50, top 14 by total CPU)
SELECT  calls=    1336 cpu old= 131.669 new= 131.325   -0.3% floor=  7.7% comp old=4.22 new=4.59 | SELECT t.symbol_id t.ret_bp t.mom5_bp t.mom20_bp t.mom60_bp t.mom120_bp t.vol10_bp t.vol20_bp t
SELECT  calls=     189 cpu old= 355.101 new= 353.937   -0.3% floor=  4.1% comp old=2.32 new=2.20 | SELECT * FROM s1_daily_stats WHERE symbol_id = 1
SELECT  calls=     472 cpu old= 107.684 new= 108.091   +0.4% floor=  3.4% comp old=1.08 new=1.12 | SELECT * FROM s1_daily_stats WHERE session_no = 305
INSERT  calls=    8006 cpu old=   6.120 new=   6.097   -0.4% floor= 22.3% comp old=0.00 new=0.00 | INSERT INTO s1_write_probe VALUES (1099511627776 0 0 0 0)
INSERT  calls=   10086 cpu old=   4.359 new=   4.499   +3.2% floor=  3.2% comp old=0.00 new=0.00 | INSERT INTO s1_daily_stats VALUES (1099511627776 1 1 0 0 0 0 0 0 0 0 0)
SELECT  calls=      69 cpu old= 369.362 new= 365.725   -1.0% floor=  5.4% comp old=1.09 new=1.17 | SELECT COUNT(*) MIN(close) MAX(close) SUM(volume) FROM s1_daily_bars
SELECT  calls=     224 cpu old= 108.754 new= 108.473   -0.3% floor=  1.5% comp old=1.24 new=1.32 | SELECT symbol_id COUNT(*) SUM(ret_bp) FROM s1_daily_stats WHERE session_no = 305 GROUP BY symbo
INSERT  calls=   10086 cpu old=   2.198 new=   2.335   +6.2% floor=  3.2% comp old=0.00 new=0.00 | INSERT INTO s1_daily_bars VALUES (1099511627776 1 1 0 457584 458662 456889 457584 48673515)
SELECT  calls=     472 cpu old=  35.896 new=  36.013   +0.3% floor=  4.1% comp old=1.04 new=1.04 | SELECT * FROM s1_daily_bars WHERE id BETWEEN 890 AND 1090
INSERT  calls=    1266 cpu old=   4.372 new=   4.671   +6.8% floor= 10.9% comp old=0.00 new=0.00 | INSERT INTO s1_sessions VALUES (1099511627776 0 1995 1 0)
SELECT  calls=     211 cpu old=  21.801 new=  22.047   +1.1% floor=  3.5% comp old=3.27 new=3.32 | SELECT r.period_no r.pnl_bp r.equity_bp r.trades m.name FROM s1_model_results AS r JOIN s1_mode
INSERT  calls=     478 cpu old=   9.326 new=   8.720   -6.5% floor= 48.1% comp old=0.00 new=0.00 | INSERT INTO s1_model_results VALUES (1099511627776 1 0 21 0 0 0 0)
SELECT  calls=     472 cpu old=   4.439 new=   4.627   +4.2% floor=  1.6% comp old=1.87 new=2.02 | SELECT b.close s.ticker e.code FROM s1_daily_bars AS b JOIN s1_symbols AS s ON b.symbol_id = s.
COMMIT  calls=     331 cpu old=   4.489 new=   4.511   +0.5% floor=  5.0% comp old=0.00 new=0.00 | COMMIT

## cs4c1: BASE=old TEST=new (cpu_us per call by shape, calls >= 50, top 14 by total CPU)
SELECT  calls=    2430 cpu old= 110.276 new= 114.514   +3.8% floor=  2.6% comp old=1.04 new=1.08 | SELECT id symbol qty price FROM s4_off_board_a WHERE symbol = 'ZZZZ99'
SELECT  calls=    2430 cpu old=  49.327 new=  50.858   +3.1% floor=  1.2% comp old=0.99 new=1.06 | SELECT id symbol qty price FROM s4_declared_board_a WHERE symbol = 'ZZZZ99'
SELECT  calls=     418 cpu old= 104.986 new= 108.581   +3.4% floor=  6.3% comp old=1.09 new=1.08 | SELECT id symbol qty price FROM s4_off_tape_10k WHERE symbol = 'ZZZZ99'
INSERT  calls=   10260 cpu old=   2.204 new=   2.155   -2.2% floor=  7.1% comp old=0.00 new=0.00 | INSERT INTO s4_off_board_a VALUES (1 'A0000' 220 27087)
INSERT  calls=   10260 cpu old=   2.201 new=   2.279   +3.5% floor=  2.9% comp old=0.00 new=0.00 | INSERT INTO s4_declared_board_a VALUES (1 'A0000' 220 27087)
INSERT  calls=   10000 cpu old=   2.103 new=   2.129   +1.3% floor=  0.4% comp old=0.00 new=0.00 | INSERT INTO s4_declared_tape_10k VALUES (1 'T0000' 269 25074)
INSERT  calls=   10000 cpu old=   2.084 new=   2.120   +1.7% floor=  0.5% comp old=0.00 new=0.00 | INSERT INTO s4_declared_board_b VALUES (1 'B0000' 975 56664)
INSERT  calls=   10000 cpu old=   2.006 new=   2.035   +1.4% floor=  0.6% comp old=0.00 new=0.00 | INSERT INTO s4_off_tape_10k VALUES (1 'T0000' 269 25074)
INSERT  calls=   10000 cpu old=   2.005 new=   2.041   +1.8% floor=  0.1% comp old=0.00 new=0.00 | INSERT INTO s4_off_board_b VALUES (1 'B0000' 975 56664)
SELECT  calls=     418 cpu old=  46.713 new=  47.770   +2.3% floor=  1.2% comp old=1.07 new=1.03 | SELECT id symbol qty price FROM s4_declared_tape_10k WHERE symbol = 'ZZZZ99'
SELECT  calls=     418 cpu old=  13.376 new=  13.967   +4.4% floor=  2.2% comp old=0.99 new=1.05 | SELECT id symbol qty price FROM s4_off_tape_1k WHERE symbol = 'ZZZZ99'
SELECT  calls=     418 cpu old=   7.459 new=   7.526   +0.9% floor=  1.5% comp old=0.99 new=1.03 | SELECT id symbol qty price FROM s4_declared_tape_1k WHERE symbol = 'ZZZZ99'
COMMIT  calls=     134 cpu old=  17.575 new=  17.627   +0.3% floor=  0.6% comp old=0.00 new=0.00 | COMMIT
SELECT  calls=     418 cpu old=   5.285 new=   5.483   +3.8% floor=  1.7% comp old=0.99 new=1.11 | SELECT id symbol qty price FROM s4_off_tape_200 WHERE symbol = 'ZZZZ99'

## cs4c1: BASE=oldr TEST=new (cpu_us per call by shape, calls >= 50, top 14 by total CPU)
SELECT  calls=    2430 cpu old= 118.600 new= 114.514   -3.4% floor=  8.6% comp old=1.12 new=1.08 | SELECT id symbol qty price FROM s4_off_board_a WHERE symbol = 'ZZZZ99'
SELECT  calls=    2430 cpu old=  49.378 new=  50.858   +3.0% floor=  1.4% comp old=1.09 new=1.06 | SELECT id symbol qty price FROM s4_declared_board_a WHERE symbol = 'ZZZZ99'
SELECT  calls=     418 cpu old= 107.794 new= 108.581   +0.7% floor=  5.1% comp old=1.12 new=1.08 | SELECT id symbol qty price FROM s4_off_tape_10k WHERE symbol = 'ZZZZ99'
INSERT  calls=   10260 cpu old=   2.475 new=   2.155  -12.9% floor=  7.9% comp old=0.00 new=0.00 | INSERT INTO s4_off_board_a VALUES (1 'A0000' 220 27087)
INSERT  calls=   10260 cpu old=   2.443 new=   2.279   -6.7% floor=  4.2% comp old=0.00 new=0.00 | INSERT INTO s4_declared_board_a VALUES (1 'A0000' 220 27087)
INSERT  calls=   10000 cpu old=   2.298 new=   2.129   -7.3% floor=  0.8% comp old=0.00 new=0.00 | INSERT INTO s4_declared_tape_10k VALUES (1 'T0000' 269 25074)
INSERT  calls=   10000 cpu old=   2.296 new=   2.120   -7.7% floor=  0.9% comp old=0.00 new=0.00 | INSERT INTO s4_declared_board_b VALUES (1 'B0000' 975 56664)
INSERT  calls=   10000 cpu old=   2.197 new=   2.035   -7.4% floor=  0.7% comp old=0.00 new=0.00 | INSERT INTO s4_off_tape_10k VALUES (1 'T0000' 269 25074)
INSERT  calls=   10000 cpu old=   2.188 new=   2.041   -6.7% floor=  0.2% comp old=0.00 new=0.00 | INSERT INTO s4_off_board_b VALUES (1 'B0000' 975 56664)
SELECT  calls=     418 cpu old=  46.486 new=  47.770   +2.8% floor=  1.0% comp old=1.09 new=1.03 | SELECT id symbol qty price FROM s4_declared_tape_10k WHERE symbol = 'ZZZZ99'
SELECT  calls=     418 cpu old=  13.756 new=  13.967   +1.5% floor=  2.2% comp old=1.08 new=1.05 | SELECT id symbol qty price FROM s4_off_tape_1k WHERE symbol = 'ZZZZ99'
SELECT  calls=     418 cpu old=   7.507 new=   7.526   +0.3% floor=  1.2% comp old=1.07 new=1.03 | SELECT id symbol qty price FROM s4_declared_tape_1k WHERE symbol = 'ZZZZ99'
COMMIT  calls=     134 cpu old=  17.806 new=  17.627   -1.0% floor=  0.8% comp old=0.00 new=0.00 | COMMIT
INSERT  calls=    1000 cpu old=   2.304 new=   2.117   -8.1% floor=  2.4% comp old=0.00 new=0.00 | INSERT INTO s4_declared_tape_1k VALUES (1 'T0000' 212 90498)

## cs4c1: BASE=old TEST=oldr (cpu_us per call by shape, calls >= 50, top 14 by total CPU)
SELECT  calls=    2430 cpu old= 110.276 new= 118.600   +7.5% floor=  2.6% comp old=1.04 new=1.12 | SELECT id symbol qty price FROM s4_off_board_a WHERE symbol = 'ZZZZ99'
SELECT  calls=    2430 cpu old=  49.327 new=  49.378   +0.1% floor=  1.2% comp old=0.99 new=1.09 | SELECT id symbol qty price FROM s4_declared_board_a WHERE symbol = 'ZZZZ99'
SELECT  calls=     418 cpu old= 104.986 new= 107.794   +2.7% floor=  6.3% comp old=1.09 new=1.12 | SELECT id symbol qty price FROM s4_off_tape_10k WHERE symbol = 'ZZZZ99'
INSERT  calls=   10260 cpu old=   2.204 new=   2.475  +12.3% floor=  7.1% comp old=0.00 new=0.00 | INSERT INTO s4_off_board_a VALUES (1 'A0000' 220 27087)
INSERT  calls=   10260 cpu old=   2.201 new=   2.443  +11.0% floor=  2.9% comp old=0.00 new=0.00 | INSERT INTO s4_declared_board_a VALUES (1 'A0000' 220 27087)
INSERT  calls=   10000 cpu old=   2.103 new=   2.298   +9.3% floor=  0.4% comp old=0.00 new=0.00 | INSERT INTO s4_declared_tape_10k VALUES (1 'T0000' 269 25074)
INSERT  calls=   10000 cpu old=   2.084 new=   2.296  +10.2% floor=  0.5% comp old=0.00 new=0.00 | INSERT INTO s4_declared_board_b VALUES (1 'B0000' 975 56664)
INSERT  calls=   10000 cpu old=   2.006 new=   2.197   +9.5% floor=  0.6% comp old=0.00 new=0.00 | INSERT INTO s4_off_tape_10k VALUES (1 'T0000' 269 25074)
INSERT  calls=   10000 cpu old=   2.005 new=   2.188   +9.1% floor=  0.1% comp old=0.00 new=0.00 | INSERT INTO s4_off_board_b VALUES (1 'B0000' 975 56664)
SELECT  calls=     418 cpu old=  46.713 new=  46.486   -0.5% floor=  1.2% comp old=1.07 new=1.09 | SELECT id symbol qty price FROM s4_declared_tape_10k WHERE symbol = 'ZZZZ99'
SELECT  calls=     418 cpu old=  13.376 new=  13.756   +2.8% floor=  2.2% comp old=0.99 new=1.08 | SELECT id symbol qty price FROM s4_off_tape_1k WHERE symbol = 'ZZZZ99'
SELECT  calls=     418 cpu old=   7.459 new=   7.507   +0.6% floor=  1.5% comp old=0.99 new=1.07 | SELECT id symbol qty price FROM s4_declared_tape_1k WHERE symbol = 'ZZZZ99'
COMMIT  calls=     134 cpu old=  17.575 new=  17.806   +1.3% floor=  0.6% comp old=0.00 new=0.00 | COMMIT
SELECT  calls=     418 cpu old=   5.285 new=   5.428   +2.7% floor=  1.7% comp old=0.99 new=1.10 | SELECT id symbol qty price FROM s4_off_tape_200 WHERE symbol = 'ZZZZ99'

## cs3c1: BASE=old TEST=new (cpu_us per call by shape, calls >= 50, top 14 by total CPU)
INSERT  calls=   10006 cpu old=  10.551 new=  11.199   +6.1% floor=  1.8% comp old=0.00 new=0.00 | INSERT INTO s3_loans VALUES (1099511627776 1006 1807 19462 19483 19482 1 1)
INSERT  calls=    5006 cpu old=  10.237 new=  11.639  +13.7% floor=  5.5% comp old=0.00 new=0.00 | INSERT INTO s3_reservations VALUES (1099511627776 1765 1205 19422 19436 1 3)
SELECT  calls=     220 cpu old= 176.882 new= 177.209   +0.2% floor=  1.2% comp old=1.23 new=1.28 | SELECT user_id book_id due_day FROM s3_loans WHERE loaned_day BETWEEN 19861 AND 19891
INSERT  calls=    2006 cpu old=  10.373 new=  10.473   +1.0% floor=  2.3% comp old=0.00 new=0.00 | INSERT INTO s3_books VALUES (1099511627776 '9780000000000' 'title0000000' 452 7 2020 8 7 4 0)
SELECT  calls=     220 cpu old=  69.345 new=  68.400   -1.4% floor=  2.5% comp old=1.48 new=1.50 | SELECT user_id book_id due_day FROM s3_loans WHERE status = 2 AND due_day BETWEEN 19702 AND 197
INSERT  calls=    2006 cpu old=   7.130 new=   7.575   +6.2% floor=  4.8% comp old=0.00 new=0.00 | INSERT INTO s3_users VALUES (1099511627776 'M0000000' 'member0000000' 'm0000000@library.test' 1
SELECT  calls=     220 cpu old=  29.486 new=  28.968   -1.8% floor=  5.1% comp old=1.13 new=1.19 | SELECT title author_id branch_id FROM s3_books WHERE genre = 7
SELECT  calls=     221 cpu old=  26.425 new=  26.796   +1.4% floor=  5.2% comp old=2.44 new=2.38 | SELECT s3_loans.book_id s3_users.member_code FROM s3_users JOIN s3_loans ON s3_loans.user_id = 
SELECT  calls=     221 cpu old=  25.407 new=  25.855   +1.8% floor=  5.9% comp old=1.81 new=1.87 | SELECT id FROM s3_users WHERE id BETWEEN 1 AND 20 AND EXISTS (SELECT s3_loans.id FROM s3_loans 
SELECT  calls=     490 cpu old=   4.563 new=   4.490   -1.6% floor= 23.3% comp old=1.07 new=1.09 | SELECT book_id loaned_day due_day status FROM s3_loans WHERE user_id = 462
SELECT  calls=     220 cpu old=   7.836 new=   7.709   -1.6% floor=  1.2% comp old=3.81 new=3.69 | SELECT s3_loans.book_id s3_loans.due_day s3_users.member_code FROM s3_loans JOIN s3_users ON s3
SELECT  calls=     220 cpu old=   4.605 new=   4.318   -6.2% floor= 13.5% comp old=1.18 new=1.10 | SELECT user_id loaned_day status FROM s3_loans WHERE book_id = 240
SELECT  calls=     220 cpu old=   4.145 new=   4.036   -2.6% floor=  3.9% comp old=1.10 new=1.12 | SELECT title published_year genre FROM s3_books WHERE author_id = 265
SELECT  calls=     220 cpu old=   3.686 new=   3.714   +0.7% floor=  4.2% comp old=1.07 new=1.11 | SELECT book_id placed_day queue_pos FROM s3_reservations WHERE user_id = 25

## cs3c1: BASE=old TEST=oldr (cpu_us per call by shape, calls >= 50, top 14 by total CPU)
INSERT  calls=   10006 cpu old=  10.551 new=  10.969   +4.0% floor=  1.8% comp old=0.00 new=0.00 | INSERT INTO s3_loans VALUES (1099511627776 1006 1807 19462 19483 19482 1 1)
INSERT  calls=    5006 cpu old=  10.237 new=  10.665   +4.2% floor=  5.5% comp old=0.00 new=0.00 | INSERT INTO s3_reservations VALUES (1099511627776 1765 1205 19422 19436 1 3)
SELECT  calls=     220 cpu old= 176.882 new= 176.327   -0.3% floor=  1.2% comp old=1.23 new=1.31 | SELECT user_id book_id due_day FROM s3_loans WHERE loaned_day BETWEEN 19861 AND 19891
INSERT  calls=    2006 cpu old=  10.373 new=  10.089   -2.7% floor=  2.3% comp old=0.00 new=0.00 | INSERT INTO s3_books VALUES (1099511627776 '9780000000000' 'title0000000' 452 7 2020 8 7 4 0)
SELECT  calls=     220 cpu old=  69.345 new=  68.582   -1.1% floor=  2.5% comp old=1.48 new=1.58 | SELECT user_id book_id due_day FROM s3_loans WHERE status = 2 AND due_day BETWEEN 19702 AND 197
INSERT  calls=    2006 cpu old=   7.130 new=   7.536   +5.7% floor=  4.8% comp old=0.00 new=0.00 | INSERT INTO s3_users VALUES (1099511627776 'M0000000' 'member0000000' 'm0000000@library.test' 1
SELECT  calls=     220 cpu old=  29.486 new=  28.927   -1.9% floor=  5.1% comp old=1.13 new=1.24 | SELECT title author_id branch_id FROM s3_books WHERE genre = 7
SELECT  calls=     221 cpu old=  26.425 new=  26.575   +0.6% floor=  5.2% comp old=2.44 new=2.46 | SELECT s3_loans.book_id s3_users.member_code FROM s3_users JOIN s3_loans ON s3_loans.user_id = 
SELECT  calls=     221 cpu old=  25.407 new=  25.489   +0.3% floor=  5.9% comp old=1.81 new=1.91 | SELECT id FROM s3_users WHERE id BETWEEN 1 AND 20 AND EXISTS (SELECT s3_loans.id FROM s3_loans 
SELECT  calls=     490 cpu old=   4.563 new=   4.627   +1.4% floor= 23.3% comp old=1.07 new=1.16 | SELECT book_id loaned_day due_day status FROM s3_loans WHERE user_id = 462
SELECT  calls=     220 cpu old=   7.836 new=   8.000   +2.1% floor=  1.2% comp old=3.81 new=3.92 | SELECT s3_loans.book_id s3_loans.due_day s3_users.member_code FROM s3_loans JOIN s3_users ON s3
SELECT  calls=     220 cpu old=   4.605 new=   4.395   -4.5% floor= 13.5% comp old=1.18 new=1.17 | SELECT user_id loaned_day status FROM s3_loans WHERE book_id = 240
SELECT  calls=     220 cpu old=   4.145 new=   4.132   -0.3% floor=  3.9% comp old=1.10 new=1.19 | SELECT title published_year genre FROM s3_books WHERE author_id = 265
SELECT  calls=     220 cpu old=   3.686 new=   3.832   +3.9% floor=  4.2% comp old=1.07 new=1.17 | SELECT book_id placed_day queue_pos FROM s3_reservations WHERE user_id = 25

