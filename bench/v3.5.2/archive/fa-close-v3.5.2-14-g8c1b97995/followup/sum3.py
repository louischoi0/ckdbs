import sys, re
rows = []
for line in sys.stdin:
    m = re.match(r"\s+t\+\s*([\d.]+)s core (\S+) cpu\s+([\d.]+) us\s+lookups/stmt\s+(\d+)", line)
    if m:
        rows.append((float(m[1]), m[2], float(m[3]), int(m[4])))
slow = [r for r in rows if r[3] >= 59000]
fast = [r for r in rows if r[3] == 0]
part = [r for r in rows if 0 < r[3] < 59000]
f = lambda xs: (f"{len(xs)} loops, cpu {min(x[2] for x in xs):.0f}..{max(x[2] for x in xs):.0f}" if xs else "none")
print(f"  core {rows[0][1]}; slow(lookups 60000/stmt): {f(slow)}; first fast loop at t+{fast[0][0] if fast else '-'}; partial {len(part)}; fast: {f(fast)}; slow window t+{slow[0][0] if slow else '-'}..{slow[-1][0] if slow else '-'}")
