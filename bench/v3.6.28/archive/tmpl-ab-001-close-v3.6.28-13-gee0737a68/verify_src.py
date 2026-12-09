import subprocess, os, sys
repo = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-tmpl-ab-001"
R = "/home/ukjin/bench-runs/tmpl-ab-001-close"
def tree(commit):
    out = subprocess.run(["git", "-C", repo, "ls-tree", "-r", commit], capture_output=True, text=True).stdout
    d = {}
    for ln in out.splitlines():
        meta, path = ln.split("\t", 1)
        d[path] = meta.split()[2]
    return d
def hobj(p):
    return subprocess.run(["git", "-C", repo, "hash-object", p], capture_output=True, text=True).stdout.strip()
for arm, commit in (("A", "55f069866"), ("B", "ee0737a68"), ("C", "ee0737a68")):
    t = tree(commit)
    diff = []; missing = []; n = 0
    for path, h in t.items():
        if not (path.startswith("src/") or path.startswith("include/") or path in ("CMakeLists.txt",) or path.startswith("cmake/") or path.startswith("contrib/")):
            continue
        p = f"{R}/src-{arm}/{path}"
        if not os.path.exists(p):
            missing.append(path); continue
        n += 1
        if hobj(p) != h:
            diff.append(path)
    print(arm, commit, "files compared", n, "differ", diff, "missing", missing[:5])
