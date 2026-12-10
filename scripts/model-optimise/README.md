# Model optimiser — smaller BFRES models, validated

Makes a Longshot game's **3D models** smaller: it drops the levels of detail the game only uses far
away, and can weld vertices that sit closer than a chosen distance. It works on **your own** extracted
romfs; nothing here contains or downloads game data.

It is the content counterpart of [`../romfs-optimise`](../romfs-optimise/README.md), which drops
texture mips. Keep the two separate: this one rewrites model geometry, that one rewrites BNTX textures.

## What a retail model looks like (and why this is a re-packer, not a byte move)

A BFRES v10 model is a CPU-side "file region" (header, FMDL, FVTX/FSHP/ResMesh structures,
dictionaries, materials) followed by a GPU region that holds, in this order, every mesh's index
buffers and then every shape's vertex buffers. Four things in the file describe that GPU region:

| where | what |
|---|---|
| `0xb0` → memory-pool info | +4 the GPU region's size, +8 its file offset |
| `_RLT` relocation table (`0x18`) | sections naming each file region, and the slots of every pointer that points into one |
| `ResVertex` (FVTX) `+0x48`, `ResMesh` `+0x20` | GPU-relative offsets of the vertex and index buffers |
| `nn::gfx::BufferInfo` `+0` (FVTX `+0x30`, ResMesh `+0x18`) | the buffers' sizes |

Easy to get wrong in a way that only shows at run time — a first attempt at this (moving the buffers
and re-pointing what *looked* like pointers) crashed the game while it built a model's shape table:
a 28 MB model became 7 MB and the game faulted at guest `0x804515d8`, in the string read of a name
dictionary walk (see [`docs/model-repack.md`](../../docs/model-repack.md), which has the disassembly
evidence and the format's traps).

`bfres_model.py` instead:

* copies the file region byte for byte and patches only the fields that describe a buffer;
* re-packs the GPU region in the retail order (all index buffers, then all vertex buffers, each
  0x100-aligned) and updates the memory-pool info, the two GPU relocation sections (offset **and**
  size), every GPU-relative u32 offset, every buffer size, and the runtime-pool pointer values;
* leaves the relocation table's slot list and its `at` offsets alone: no pointer *slot* moves, only
  the values of pointers into the GPU region and the runtime pool.

Because it understands the format completely, an unchanged re-pack is **byte-identical** to its input
— that is the strongest static check there is, and `optimise_model.py --identity` runs it on any file.

## What it does

* `--keep-lods N` — retail models hold about ten levels of detail (LODs) per shape, each with its own
  vertex run and index buffer. Keeping the first N removes the dropped LODs' vertices and indices
  outright and lowers the shape's mesh count; the game's LOD selection handles a model with fewer
  levels (models in the wild have between one and ten). The remaining LODs are untouched, so what
  you see close up does not change. What *does* change: far away, the game now draws the last kept
  LOD (more triangles than the tiny ones it used to), so GPU work goes slightly up while memory goes
  down. On `Land_HrlCity_Gate` keeping 5 of 10 LODs takes the model from 28.2 MB to 19.7 MB (-30 %).
* `--cell UNITS` — lossy: welds vertices closer than `UNITS` on a position grid, per LOD, and drops
  the triangles that collapse. This reduces GPU work as well as memory (accepted vertices and a
  smaller index buffer), at some silhouette/UV quality cost. A model is ~2 units across, so `0.01`
  is a centimetre.

Every output is validated before it is written, by re-parsing it and checking the invariants the
loader and the game's mesh code need: every relocation pointer inside its section's region, the
buffers tiling the GPU region, every buffer size agreeing with its data, every LOD's index values
inside that LOD's own vertex run, every submesh range tiling its index buffer, and both dictionaries
still naming every shape and material. If the output would not pass, **nothing is written** and the
exit status is 1. The input is validated too, so a damaged dump is never turned into another damaged
file — that is what `--check` is for.

## You need

- Your **own** extracted romfs (e.g. `longshot-builder extract-romfs --game <your.nup> --out <dir>`),
  which also brings the zstd dictionaries in its `Pack/`
- Python 3 with `zstandard`: `pip install zstandard` (for the `.zs` batch driver only; the BFRES
  library and its tests need nothing but the standard library)

## Check a model

```
python -I scripts\model-optimise\optimise_model.py --check path\to\model.bfres
python -I scripts\model-optimise\optimise_model.py --identity --stats path\to\model.bfres
```

The second must print a byte-identical result on any retail model this tool understands. (To get a
raw `.bfres` out of a dump file, decompress its `Model\*.bfres.zs` with your romfs's `Pack/ZsDic` — for
example with `bntx_mipdrop_batch.py`'s stack in `../romfs-optimise/hookymod`.)

## Run it on a romfs

```
Optimise.bat "D:\path\to\your\romfs" "D:\path\to\optimised"
```

or directly:

```
python -I scripts\model-optimise\optimise_romfs.py "D:\path\to\your\romfs" "D:\path\to\optimised" --keep-lods 5 --jobs 4
```

It walks every `Model\*.bfres.zs` (animation archives have no model and are skipped), re-compresses
with the same dictionary id as the original, and writes **only the files it changed** under the output
folder, with the same relative paths. Overlay that folder on a copy of the romfs (or hard-link the
untouched files into it) and point the game at the result.

Useful switches: `--cell UNITS` also welds vertices, `--only TEXT` and `--limit N` for a trial,
`--check` to validate everything and write nothing, `--dicts DIR` for a romfs whose `Pack/` folder is
elsewhere. `--keep-lods 0` keeps every LOD and only welds; `--cell 0` (the default) only drops LODs.

## The zstd stack

The batch driver re-compresses with `../romfs-optimise/hookymod` ([HookyMod](https://github.com/NuxsGit/HookyMod) by
NuxsGit, imported rather than copied: its own licence and license note live in that folder). The `ZsDic.pack.zs`
dictionaries are extracted from the player's own dump; they are not in this repository and must never be committed.

## Where the format is documented

The EPD Wiki's [Bfres](https://epd.zeldamods.org/wiki/Bfres),
[Common nn::util](https://epd.zeldamods.org/wiki/Common_nn::util) (relocation table, `ResDic`, NW
strings) and [Common nn::gfx](https://epd.zeldamods.org/wiki/Common_nn::gfx) (`MemoryPoolInfo`,
`BufferInfo`). One field differs from that reference in these files: a relocation table entry's `at`
is an absolute file offset, not relative to its section's offset — `bfres_model.RelocationTable`
documents the evidence.
