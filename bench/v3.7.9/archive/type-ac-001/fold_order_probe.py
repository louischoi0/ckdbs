"""How often two lane counts of one float32 L2 distance disagree, and whether
the disagreement reaches a rank. numpy only; no engine."""
import numpy as np

N, D, Q = 100_000, 768, 20
rng = np.random.default_rng(1)


def lanes(p, width):
    acc = np.zeros((p.shape[0], width), np.float32)
    for i in range(0, D, width):
        acc += p[:, i:i + width]
    while acc.shape[1] > 1:
        half = acc.shape[1] // 2
        acc = acc[:, :half] + acc[:, half:]
    return acc[:, 0]


rows = rng.standard_normal((N, D), dtype=np.float32)
rows /= np.linalg.norm(rows, axis=1, keepdims=True)
ids = np.arange(N)
differ, top10, top1000 = 0.0, 0, 0
for _ in range(Q):
    q = rng.standard_normal(D, dtype=np.float32)
    q /= np.linalg.norm(q)
    p = (rows - q) ** 2
    a, b = lanes(p, 8), lanes(p, 16)
    differ += (a != b).mean()
    ra, rb = np.lexsort((ids, a)), np.lexsort((ids, b))
    top10 += bool((ra[:10] != rb[:10]).any())
    top1000 += bool((ra[:1000] != rb[:1000]).any())
print(f"8 lanes against 16: values that differ {differ / Q:.3f}; "
      f"queries whose first 10 differ {top10} of {Q}, first 1,000 {top1000} of {Q}")
