#!/usr/bin/env python3
"""PLAN-AF-001-S4: a cold search that sets its rows aside and parks, against the one that reads where it stands.

S3's cells (`plan_af_001_s3.py`, whose head and `plan_af_001_s0.py`'s say what the kinds are), two binaries interleaved,
over the volumes S0's run loaded. Arms:

    A    --a, the binary before the stage
    B    --b, the stage's, `read_ahead_pages` at its default of 16
    B32  --b at 32, the most there is; N 768, cold, alone and beside at 1,000 rows

    plan_af_001_s4.py --a BIN --b BIN --volumes D --workdir D --out F.json [--rounds 2] [--dims 384,768,1536] | --report F.json
"""
import argparse
import os
import sys
import threading

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import key_ab_001_close as ka  # noqa: E402
import plan_ae_002_s1 as s1  # noqa: E402
import plan_af_001_s0 as s0  # noqa: E402
import plan_af_001_s3 as s3  # noqa: E402
import type_ac_001_s4 as s4  # noqa: E402

ARMS = {"A": ("A", ""), "B": ("B", ""), "B32": ("B", "read_ahead_pages = 32\n")}
GATE = (("search", 1000, "alone", 1.5), ("search", 1000, "beside", 6))


def plan(state, arm):
    if arm == "B32":
        return GATE
    if state == "warm":  # H5 and what the test for a cold page costs a resident one
        return [(k, size, "alone", 1) for size in (100, 1000, 10_000) for k in ("search", "filter", "dist")] + [("search", 1000, "beside", 3)]
    return (("search", 100, "alone", 1.5), *GATE, ("search", 10_000, "alone", 1.5), ("filter", 1000, "beside", 4),
            ("range", 1000, "beside", 3), ("search", 10_000, "beside", 3))


def run(args, out):
    dims = [int(x) for x in args.dims.split(",")]
    for r in range(args.rounds + 1):
        for n in dims if r % 2 == 0 else dims[::-1]:
            for state in ("warm", "cold") if n == 768 else ("cold",):
                arms = ("A", "B") + (("B32",) if n == 768 and state == "cold" else ())
                for arm in arms if r % 2 == 0 else arms[::-1]:
                    binary, conf = ARMS[arm]
                    was, last = s1.host(), r == args.rounds
                    with ka.server(args, binary, f"{args.volumes}/n{n}", 1, s0.FRAMES[state], s0.QUIET + conf) as s:
                        stop, dropper = threading.Event(), None
                        if state == "warm":
                            s0.walk(s, n)
                        else:
                            dropper = threading.Thread(target=s4.forget, args=(f"{args.workdir}/run/kds.db", stop))
                            dropper.start()
                        try:
                            for kind, size, how, seconds in plan(state, arm):
                                out.append({"part": "cell", "round": r, "sampled": last, "N": n, "state": state,
                                            "arm": f"{kind}/{arm}", "config": f"N {n} {state} {size} {how}", "size": size,
                                            "how": how, "host": was, **s0.cell(s, n, kind, size, how, seconds, last)})
                                ka.save(args, out)
                        finally:
                            stop.set()
                            if dropper:
                                dropper.join()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for a in ("a", "b", "volumes", "workdir", "out", "report"):
        p.add_argument("--" + a)
    p.add_argument("--rounds", type=int, default=2)
    p.add_argument("--dims", default="384,768,1536")
    args = p.parse_args()
    if args.report:
        return s0.report(args.report)
    os.makedirs(args.workdir)
    args.bin = args.b
    s0.reader, s0.probe = s3.reader, s3.probe
    run(args, [])


if __name__ == "__main__":
    main()
