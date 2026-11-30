s = open("/tmp/fa/core.py").read()
s = s.replace('for shape in ("walkupd", "ins"):', 'for shape in ("walkupd",):')
s = s.replace('want = {("walkupd", 0): 0, ("walkupd", 1): 0, ("ins", 0): 0, ("ins", 1): 0}', 'want = {("walkupd", 0): 0, ("walkupd", 1): 0}')
s = s.replace('        c0 = bn.sched_ns(srv.proc.pid)\n', '        mm0 = meta(cn)\n        c0 = bn.sched_ns(srv.proc.pid)\n')
s = s.replace('        k1 = core_of(meta(cn))\n', '''        mm1 = meta(cn)
        k1 = core_of(mm1)
        dl = {}
        for k in mm1:
            if ("window" in k[1] or "carve" in k[1]) and "longest" not in k[1]:
                try:
                    dl[k[1]] = int(mm1[k]) - int(mm0.get(k) or 0)
                except (TypeError, ValueError):
                    pass
''')
s = s.replace('"stmts_s": n / w}', '"stmts_s": n / w, "d": dl}')
s = s.replace("core-{arm}.json", "core2-{arm}.json")
open("/tmp/fa/core2.py", "w").write(s)
