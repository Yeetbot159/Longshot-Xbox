# Re-packing a BFRES v10 model's geometry (and the crash that taught us how)

`scripts/model-optimise/` reduces a model's geometry and re-packs it. This page records what the file
format actually requires and why an earlier attempt crashed the game, so the next person does not
learn it the same way. It holds no game data: every fact below is from the public format reference
(EPD Wiki: [Bfres](https://epd.zeldamods.org/wiki/Bfres),
[Common nn::util](https://epd.zeldamods.org/wiki/Common_nn::util),
[Common nn::gfx](https://epd.zeldamods.org/wiki/Common_nn::gfx)) and from measurements of a player's
own file with the tool in this repository.

## The four things that describe the GPU region

A v10 model is a CPU-side *file region* followed by a *GPU region* (in these files: every mesh's index
buffers first, then every shape's vertex buffers, each 0x100-aligned) and then a runtime-pool block
and the `_RLT` relocation table. Four kinds of field describe the GPU region and must agree:

| field | where | what it is |
|---|---|---|
| `nn::gfx::MemoryPoolInfo` | `ResFile + 0xb0` points at it; +0 flags, +4 size, +8 address | the GPU region's file offset and size; the loader copies that many bytes from that offset |
| relocation sections | `_RLT` (`ResFile + 0x18`), 0x18 bytes each: base, off, size, first entry, entry count | one per file region; the loader adds each section's runtime base to the pointers listed for it |
| u32 buffer offsets | `ResVertex + 0x48` (vertex data, GPU-relative), `ResMesh + 0x20` (index data, GPU-relative) | where each buffer starts |
| `nn::gfx::BufferInfo` sizes | `ResVertex + 0x30` (an array) and `ResMesh + 0x18` (one), size at +0 | how big each buffer is |

A pointer value inside the file is an **absolute file offset**; the loader relocates it to
`section runtime base + (value - section offset)`. Which section a pointer belongs to is decided by
the *value* (the target region), not by where the pointer slot lives — the slot list is grouped by
target region. `u32` offsets are GPU-relative and not relocated.

One deviation from the published reference, proven from real files: an entry's `at` is **absolute**
(relative to the file header), not relative to its section's offset. Only the absolute reading puts
every slot's value inside its own section's range (`bfres_model.validate` enforces exactly that), and
the identity re-pack is byte-identical only under it.

A second trap: the runtime-pool block's pointers (FVTX `+0x18/+0x20/+0x28`, ResMesh `+0x08/+0x10`,
the header's runtime pool pointer at `+0xa8`, and a few material fields) all hold the *runtime pool
block's file offset* in a retail file — hundreds of u64 slots that all look like "a pointer to the end
of the GPU region". Their section is the runtime-pool section, and the loader relocates them to the
pool's runtime address.

The third trap: the file region also contains u64 values that merely *look* like GPU offsets, because
a `nn::gfx::BufferInfo` is `{u32 size, u32 flags}` and with `flags == 0` the pair reads as a u64 equal
to the buffer size — a value inside the GPU region's offset range. In one 28 MB model there are 137
such values, next to 607 real runtime-pool pointers. Sweeping the file region for "values that look
like GPU offsets" and re-pointing them therefore corrupts buffer sizes and runtime pointers.

## The crash

An earlier attempt moved the buffers, re-pointed the u64s that looked like GPU pointers, carried the
relocation table to its new offset and updated `0x16c` (the pool size). It did not update the *file
size* at `ResFile + 0x1c`, the relocation table's **section offsets and sizes**, or the runtime-pool
values, and it did re-point the 137 buffer-info size fields and the 607 runtime-pool pointers.
`Land_HrlCity_Gate`-sized model, 28 MB down to 7 MB, crashed the game about nine seconds into a save
load, in the thread that builds a model's resources (`OptimizeChangeBanc`).

The crash records (guest registers and a guest backtrace) point at two instructions:

```
0x804513a0  the walker: for each of [model+0xe4] entries of 0x28 bytes at [model+8], reads a
            name index (+0x1a), a flag (+0x1c) and a byte (+0x1e), calls a virtual per entry and
            sets a visibility bit in a bitmap at [x19+0x58]
0x80451460  a name-dictionary walk over the model's shape records:
              x27 = [[arg3+0x18]+0x10]        ; the game's per-model record table
              count   = [x27+0x48], names = [x27+0x30], indices = [x27+0x38]
              DIC     = [[arg2+8]+0x10]       ; a nn::util::ResDic (radix tree: ref bit >> 3,
                                               ; bit index = ref & 7, left/right u16)
            for each name it looks the name up in DIC and then, for the found node, indexes a
            0x28-byte per-shape record, reads that record's ResDic and looks a second name up in it
0x804515d4  bl 0x83c61ee0   ; a string import (strlen-like): x0 = names[i] + 2 (an NW string)
0x804515d8  <- the reported fault: mov x2, x0 (the return address of that call)
0x804515a4  bl 0x83c61f00   ; a string compare import: x0 = node key + 2, x1 = the name
0x804515a8  <- the earlier variant of the same fault
```

In one record the faulting argument was `x0 = 0x3f80000066d6`, i.e. the stored name pointer was
`0x3f80000066d4`: not a pointer at all but two adjacent 32-bit fields, a file offset and the float
`1.0`. The walker had read a name pointer out of a table the resource builder had produced from the
broken model data; because the buffer sizes were corrupt, the builder's own record array and name
array were mis-sized/mis-filled, and the walker stepped past them into unrelated bytes. The string
import then dereferenced that garbage. So the crash was not in the geometry itself: it was a
downstream consequence of the re-packer corrupting structural fields the game reads while building
its runtime model.

## What the optimiser does instead

`bfres_model.py` never guesses. It parses the model (FMDL, FVTX, FSHP, ResMesh, submesh ranges,
buffer infos, dictionaries), enumerates every GPU buffer, and then:

* copies the file region byte for byte and patches only fields it changed;
* rebuilds the GPU region in the retail order and patches the pool info, the two GPU relocation
  sections (offset **and** size), every GPU-relative u32 offset, every buffer size, the LOD base
  vertices and the runtime-pool pointer values;
* leaves relocation slot positions alone (no slot moves) and re-points only values that point into a
  region that moved, using the parsed buffer list rather than a heuristic;
* validates the result before writing it: relocation values inside their sections, buffers tiling the
  GPU region, buffer sizes agreeing with their data, every LOD's indices inside its own vertex run,
  submesh ranges tiling the index buffer, dictionaries still naming every shape and material.

Because it understands the format, an unchanged re-pack is byte-identical to the input; that is what
`optimise_model.py --identity` checks on any file, and what makes the reduction trustworthy.

## Optional renderer note

Nothing here depends on the renderer: the game loads the model and builds its own GPU resources, and
the renderer only replays the resulting GPU commands. The reduction is visible to both the Vulkan and
the Direct3D 12 renderers.
