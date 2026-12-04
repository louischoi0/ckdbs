#!/usr/bin/env python3
"""WAL-AD-001-S0's cells (`instructions/v3.6.0/workorder-wal-ad-001-page-images-and-checkpoint-cadence.md`
§2 A1, §6 S0): the write fetch's page images attributed to the writeback that re-armed them.

    wal_ad_001_s0.py --bin-spike SPIKE --bin-base BASE --eqbench EQ --workdir DIR --port P
                     --out RUNS.jsonl [--passes 3] [--cores 1,4] [--wal-root /dev/shm/...]

Two builds: `spike` is the opening commit plus the A1 spike (branch
`wal-ad-001-s0-spike`, never landed), which prints `spike_img_<cause>` and
`spike_img_<cause>_bytes` in `sys.meta`; `base` is the opening commit, run beside it
to state the spike's overhead (WAL-AD-001-R2). Scenario 5 (GA's settings: eqbench
`s5`, seed 5, 20 s mix, alone=50, warmup=5, terminals=8) at `group`, at each
`--cores`, on the bench's pool (65,536 frames) and `checkpoint_interval_ms` at its
default. Method `DEV-TMPFS` (WAL-AD-001-Q2 (a)): the log under `--wal-root` on
tmpfs, made new per cell; the data file on disk under `--workdir`.

Per run, the mix window's delta of every core's `sys.meta` (GA-S0's sums) and,
from core 0, the instance's one pool's counters (`pool_*`, `spike_img_*`) and the
checkpoint tallies; at the run's end the pool's residency and the data file's
size, for the working set against the pool. The arms alternate by pass. Every run
collects ASH (`ash_interval_ms = 100`), so the last run of each cell carries its
waits (WAL-AD-001-R5).
"""
import argparse, json, os, shutil, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dh_s0 as S  # noqa: E402
import fy_s0 as F  # noqa: E402
import ga_s0 as G  # noqa: E402

_snapshot = G.snapshot


def instance_meta(port, cores):
    """The pool's counters are the instance's one pool's, printed alike on every
    core; `checkpoint_*` is each core's own census (`CheckpointCensus::Of(core_id_)`),
    so a connection landing on any core would read one core's share. Read every
    core: the pool from core 0, `checkpoint_runs` summed, `checkpoint_last_*` core 0's."""
    metas = F.every_core(port, cores)
    one = metas["0"]
    out = {k: v for k, v in one.items() if k.startswith(("pool_", "spike_img_", "checkpoint_last_"))}
    out["checkpoint_runs"] = sum(m.get("checkpoint_runs", 0) for m in metas.values())
    return out


def snapshot(port, cores):
    s = _snapshot(port, cores)
    s["meta"].update({"one_" + k: v for k, v in instance_meta(port, cores).items()})
    return s


G.snapshot = snapshot


def server_factory(wal_root):
    def server(a, run, cores, dur, env, frames=65536, arm="pack"):
        F.port_free(a.port)
        wal = os.path.join(wal_root, os.path.basename(run))
        shutil.rmtree(wal, ignore_errors=True)
        os.makedirs(wal)
        a.cur_wal, a.cur_cores = wal, cores
        data, conf = os.path.join(run, "run.db"), os.path.join(run, "run.conf")
        with open(conf, "w") as f:
            f.write(S.conf_text(data, a.port, cores, dur, frames,
                                f"ash_interval_ms = 100\nwal_dir = {wal}\n", run, "run"))
        srv = S.Srv(a.bin, data, conf, env, a.port, os.path.join(run, "run.stderr"))
        a.cur_data = data
        return srv
    return server


def end_state(a):
    """The pool and the volume at the run's end, before the server stops."""
    st = {k: v for k, v in instance_meta(a.port, a.cur_cores).items()
          if k.startswith(("pool_", "checkpoint_runs"))}
    st["data_file_bytes"] = os.path.getsize(a.cur_data)
    st["wal_dir_bytes"] = sum(os.path.getsize(os.path.join(a.cur_wal, n)) for n in os.listdir(a.cur_wal))
    return st


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin-spike", required=True)
    ap.add_argument("--bin-base", required=True)
    ap.add_argument("--eqbench", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--wal-root", default="/dev/shm/kds-wal-ad-001")
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--passes", type=int, default=3)
    ap.add_argument("--cores", default="1,4")
    a = ap.parse_args()
    os.makedirs(a.workdir, exist_ok=True)
    F.server = server_factory(a.wal_root)
    # The end state is read through the stop: `srv.stop` is wrapped so the
    # reading happens while the server still answers.
    stop = S.Srv.stop
    ends = []

    def stop_reading(self):
        try:
            ends.append(end_state(a))
        except Exception as e:  # noqa: BLE001 - a reading lost is recorded, not fatal
            ends.append({"error": str(e)})
        stop(self)
    S.Srv.stop = stop_reading
    bins = {"spike": a.bin_spike, "base": a.bin_base}
    beat = os.path.join(a.workdir, "heartbeat")
    try:
        with open(a.out, "a") as out:
            for p in range(a.passes):
                for cores in (int(x) for x in a.cores.split(",")):
                    for arm in (("spike", "base") if p % 2 == 0 else ("base", "spike")):
                        a.bin = bins[arm]
                        del ends[:]
                        r = G.s5_cell(a, cores, "group")
                        shutil.rmtree(a.cur_wal, ignore_errors=True)
                        r["arm"], r["pass"], r["t"] = arm, p, time.time()
                        r["end"] = ends[0] if ends else None
                        out.write(json.dumps(r, default=str) + "\n")
                        out.flush()
                        with open(beat, "w") as hb:
                            hb.write(f"{time.time():.0f} pass {p} S5_{cores} {arm} done\n")
        with open(beat, "w") as hb:
            hb.write(f"{time.time():.0f} DONE\n")
    finally:
        for srv in F.LIVE:
            if srv.proc.poll() is None:
                srv.proc.kill()
                srv.proc.wait()
        # A cell that raised left its log on tmpfs (RAM).
        if getattr(a, "cur_wal", None):
            shutil.rmtree(a.cur_wal, ignore_errors=True)


if __name__ == "__main__":
    main()
