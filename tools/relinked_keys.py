#!/usr/bin/env python3
"""Two commits with code placement taken out: the closes' cells over servers relinked in random order.

One pair of files reads where the linker put each function as well as what the functions do: 2 to 5 % of a cell at `cores = 1`
on a hybrid desktop CPU, more than most changes cost (known-gaps.md KG-554). Here every round links both commits' release objects in an
order of its own, the same seed for both, and a cell is read over all of them.

    --trees A B      two build directories made by ninja with one set of flags, `kds_server` built
    --orders N       links an arm; one server lifetime of every cell each
    --seed N         the first order's; another run's orders are its own by another
    --tables         `key_ab_001_close.py`'s `keys` at one core
    --scenarios      instead, `vheap_aa_001_close.py`'s `oltpc`, one load an order; the sampled round is left out

    relinked_keys.py --trees A/build-release B/build-release --orders 10 --workdir D --out F.json [--tables int,emb | --scenarios C02,C04 --oltpc BIN] | --report F.json
"""
import argparse
import json
import os
import random
import statistics
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import key_ab_001_close as ka  # noqa: E402
import vheap_aa_001_close as vc  # noqa: E402


def relink(tree, seed, out):
    """`kds_server` of `tree` with the library's objects named one by one, shuffled."""
    line = subprocess.run(["ninja", "-C", tree, "-t", "commands", "kds_server"], capture_output=True, text=True, check=True).stdout.strip().split("\n")[-1]
    words = line.removeprefix(": && ").removesuffix(" && :").split()
    objects = sorted(subprocess.run(["find", "CMakeFiles/kds.dir", "-name", "*.o"], cwd=tree, capture_output=True, text=True).stdout.split())
    if "libkds.a" not in words or not objects:
        raise SystemExit(f"{tree}: not the link this reads: {line[:200]}")
    random.Random(seed).shuffle(objects)
    words = [w for w in words if "--dependency-file" not in w]
    words[words.index("-o") + 1] = out
    at = words.index("libkds.a")
    subprocess.run(words[:at] + objects + words[at + 1:], cwd=tree, check=True)


def run(args, out):
    # Linked from the same objects, an order at a time, so that the two of a pair differ in the commit alone
    files = {(arm, k): f"{args.workdir}/server-{arm}-{k}" for k in range(args.orders) for arm in "AB"}
    for (arm, k), f in files.items():
        relink(args.trees[arm == "B"], args.seed + k, os.path.abspath(f))
    args.a = args.b = files["A", 0]
    if args.scenarios:
        return oltpc(args, files, out)
    base = ka.make(args, "A", "keys", ka.key_tables(args))
    for k in range(args.orders):
        for arm in "AB" if k % 2 == 0 else "BA":
            args.a = files[arm, k]
            with ka.server(args, "A", base, 1, 131072, ka.NO_CHECKPOINT) as s:
                for table in args.tables.split(","):
                    for kind in ka.KINDS:
                        out.append({"order": k, "arm": arm, "config": f"{table} {kind}", **ka.cell(s, table, kind, args)})
                ka.save(args, out)


def oltpc(args, files, out):
    """The close's own loop, its arms two and each round's files an order's."""
    at = [0]

    def turned(r):
        at[0] = r
        return "AB" if r % 2 == 0 else "BA"
    ka.turned, ka.binary = turned, lambda _, arm: files[arm, at[0] % args.orders]
    args.rounds = args.orders
    vc.oltpc(args, out)


def report(path):
    rows = [r for r in json.load(open(path)) if r.get("part") != "waits" and not r.get("sampled")]
    for c in dict.fromkeys(r["config"] for r in rows):
        by = {arm: [r for r in rows if r["config"] == c and r["arm"] == arm] for arm in "AB"}
        print(f"\n{c}   orders {len(by['A'])} and {len(by['B'])}, cpu us/op " + " ".join(
            f"{arm} {statistics.median(r['cpu_us_op'] for r in by[arm]):.2f}" for arm in "AB"))
        figures = [("tps", lambda r: r["tps"])] + [(f"{t} {q}", lambda r, t=t, q=q: r["lat"][t][q]) for t in by["A"][0]["lat"]
                                                   if t != "delivery" for q in ("p50", "p99")]
        for name, f in figures:
            a, b, up = [f(r) for r in by["A"]], [f(r) for r in by["B"]], name == "tps"
            mid, p = statistics.median(b), ka.worse(a, b, up)
            mean = 100 * (statistics.mean(b) / statistics.mean(a) - 1)
            red = mid < min(a) if up else mid > max(a)
            print(f"  {name:16} A {statistics.median(a):11,.1f} ({min(a):,.1f} to {max(a):,.1f})  B {mid:11,.1f} ({min(b):,.1f} to {max(b):,.1f})"
                  f"  means {mean:+.2f} %  p {p:.4f}{'  OUTSIDE' if red else ''}{'  COST' if up and p < 0.01 and mean <= -1 else ''}")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--trees", nargs=2)
    for a in ("workdir", "out", "report", "scenarios", "oltpc"):
        p.add_argument("--" + a)
    for a, d in (("seed", 1000), ("orders", 10), ("rows", 200_000), ("sessions", 16)):
        p.add_argument("--" + a, type=int, default=d)
    p.add_argument("--cell-s", type=float, default=1)
    p.add_argument("--measure", type=int, default=10)
    p.add_argument("--rest", type=float, default=0)
    p.add_argument("--tables", default="int,emb")
    args = p.parse_args()
    if args.report:
        return report(args.report)
    args.trees = [os.path.abspath(t) for t in args.trees]
    os.makedirs(args.workdir, exist_ok=True)
    run(args, [])


if __name__ == "__main__":
    main()
