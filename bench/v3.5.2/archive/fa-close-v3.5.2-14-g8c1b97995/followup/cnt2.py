exec(open("/tmp/fa/cntrep.py").read().split("print(\"placement")[0])
for f in ("pool.pool_hits", "sched.sched_foreground_polls", "contention.contention_visibility_window_lookups", "sched.sched_iterations"):
    print(f, {k: round(M[k].get(f, float("nan")), 3) for k in M}, "core0 view", round(C0.get(f, float("nan")), 3))
print([k for k in M["B peer"] if "yield" in k or "pause" in k or "resume" in k or "slice" in k or "rerun" in k or "retry" in k])
