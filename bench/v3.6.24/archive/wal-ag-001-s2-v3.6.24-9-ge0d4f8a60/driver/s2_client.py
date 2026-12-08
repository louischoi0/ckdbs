#!/usr/bin/env python3
"""WAL-AG-001-S2's client over the debug text port.

Usage:
  s2_client.py setup   <port>
  s2_client.py trickle <port> <seconds> <out.csv>     one INSERT a second
  s2_client.py load    <port> <seconds> <conns> <out.txt>  1,024-row INSERTs
  s2_client.py meta    <port>                          SHOW META's checkpoints section
"""
import socket, sys, time, threading

def conn(port):
    s = socket.create_connection(("127.0.0.1", int(port)), timeout=30)
    f = s.makefile("rwb", buffering=0)
    return s, f

def cmd(f, line):
    f.write((line + "\n").encode())
    out = b""
    while not out.endswith(b"\n"):
        chunk = f.readline()
        if not chunk:
            raise RuntimeError("closed")
        out += chunk
    return out.decode().rstrip("\n")

def setup(port):
    _, f = conn(port)
    r = cmd(f, "CREATE TABLE t (id int64, a int64, b int64, c char(64))")
    print(r)

def trickle(port, seconds, out):
    _, f = conn(port)
    start = time.monotonic()
    n = 0
    with open(out, "w") as o:
        o.write("i,us,reply\n")
        while time.monotonic() - start < float(seconds):
            n += 1
            t0 = time.monotonic_ns()
            r = cmd(f, f"INSERT INTO t (a, b, c) VALUES ({n}, {n * 7}, 'trickle-{n}')")
            us = (time.monotonic_ns() - t0) // 1000
            o.write(f"{n},{us},{r[:20]}\n")
            nxt = start + n
            time.sleep(max(0.0, nxt - time.monotonic()))

def load(port, seconds, conns, out):
    rows = [0] * int(conns)
    errs = [0] * int(conns)
    deadline = time.monotonic() + float(seconds)
    def worker(k):
        _, f = conn(port)
        base = k * 1_000_000_000
        i = 0
        while time.monotonic() < deadline:
            vals = ",".join(f"({base + i + j}, {j}, 'load-{k}-{i + j}')" for j in range(1024))
            r = cmd(f, f"INSERT INTO t (a, b, c) VALUES {vals}")
            if r.startswith("ERR"):
                errs[k] += 1
            else:
                rows[k] += 1024
            i += 1024
    th = [threading.Thread(target=worker, args=(k,)) for k in range(int(conns))]
    t0 = time.monotonic()
    for t in th: t.start()
    for t in th: t.join()
    el = time.monotonic() - t0
    with open(out, "w") as o:
        o.write(f"rows={sum(rows)} errs={sum(errs)} seconds={el:.2f} rows_per_s={sum(rows) / el:.0f}\n")
    print(f"rows={sum(rows)} errs={sum(errs)} seconds={el:.2f} rows_per_s={sum(rows) / el:.0f}")

def meta(port):
    _, f = conn(port)
    r = cmd(f, "SHOW META")
    i = r.find("checkpoints_recorded")
    print(r[i:i + 300] if i >= 0 else r[:300])

if __name__ == "__main__":
    m = sys.argv[1]
    if m == "setup": setup(sys.argv[2])
    elif m == "trickle": trickle(*sys.argv[2:5])
    elif m == "load": load(*sys.argv[2:6])
    elif m == "meta": meta(sys.argv[2])
    elif m == "sql":
        _, f = conn(sys.argv[2]); print(cmd(f, sys.argv[3]).replace("\\n", "\n"))
    else: sys.exit(2)
