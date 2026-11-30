# bucket - the reference extension module

Supplier: KDS project (reference module). Owner: the KDS project.
Version 1.0, interface version 1.

| Function | Meaning |
|---|---|
| `bucket.thousand(x int64) -> int64` | `floor(x / 1000)`: the thousand `x` falls in. Floor, so `-1` is bucket `-1`, not `0`. `kImmutable`, with a `cover`: the buckets of `[low, high]` are `[floor(low/1000), floor(high/1000)]`. |

```sql
CREATE EXTENSION bucket;
SELECT id FROM t WHERE bucket.thousand(amount) = 3;
```

It exists to exercise every part of the interface - an evaluator, a declared
purity and a cover - and nothing else. `extension.cpp` is the template a
supplier copies; the contract is `../README.md`.
