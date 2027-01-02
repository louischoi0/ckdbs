from srv import *
s=Srv('r01',port=25996)
try:
    a=s.c(); q(a,"CREATE TABLE big (id int64 PRIMARY KEY, x int64, pad varchar(200))"); q(a,"CREATE TABLE w (id int64 PRIMARY KEY, n int64)"); q(a,"INSERT INTO w VALUES (1,0)")
    for h in range(30): q(a,"INSERT INTO big VALUES "+",".join(f"({h*1000+i+1},{i},'{'p'*190}')" for i in range(1000)),True)
    q(a,"CREATE TEMPLATE tt (k int64) AS UPDATE w SET n = n + 1 WHERE id = $k; SELECT id, x, pad FROM big WHERE x >= 0; END")
    for slow in (0,2):
        c=s.c(); W=kwp._Writer
        c.sock.sendall(kwp.frame(kwp.C_PARSE,W().s("").text("CALL tt(1)").take())+kwp._QUERY_TAIL); time.sleep(slow)
        n=0; out=''
        while True:
            ft,_,p=c._recv_frame()
            if ft==kwp.S_ROW_BATCH: n+=kwp._U16.unpack_from(p,0)[0]
            elif ft==kwp.S_ERROR: out='ERR '+str(c._error(p))
            elif ft==kwp.S_COMPLETE: out='COMPLETE '+kwp._Reader(p).text()
            elif ft==kwp.S_READY: break
        print('client waits',slow,'s: rows',n,out); q(a,"SELECT n FROM w")
finally: s.stop()
