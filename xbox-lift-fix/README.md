# Xbox lift memory fix

`a64_lift.py` here is the patched `tools/third_party/a64-kit/lift/a64_lift.py` that the Xbox app ships
(the a64-kit source is fetched, not vendored, so the fix lives as this copy).

## The bug

On the Xbox Series S the lift stopped with `MemoryError` at `L.write`:

```
File "tools/third_party/a64-kit/lift/a64_lift.py", line 1746, in write
    texts = dict(zip(order, zip((op_text(t, fpx) for t in tx), fl)))
MemoryError
```

`L.write` held the whole lifted function table (`self.funcs`: ~294k functions, ~17.6M instructions,
~3 GB of Python dicts/tuples) in RAM while it also built the instruction `texts` dict, which exceeded
the console's app memory budget.

## The fix

In `L.write`, **only when `LONGSHOT_XBOX` is set**:

1. spill every function's `(body, labels)` to a temp file with `marshal`, then set
   `self.funcs[e] = (None, None)` — freeing the ~3 GB *before* `texts` is built;
2. reload one function at a time in the emit loop, emit it, and free it again;
3. keep `entries` (addresses) and `counts` for `a64_table.c` and `functions.txt`, which used to read
   `self.funcs` directly.

The spill is gated by `LONGSHOT_XBOX`, so the PC build path is unchanged.

## To apply to a fresh a64-kit

Copy this `a64_lift.py` over `tools/third_party/a64-kit/lift/a64_lift.py` in the app package before
packing the `.msix` (the `xbox/out/app-pkg/tools/third_party/a64-kit/lift/a64_lift.py` location).
