# The Direct3D 12 back end: memory, and the game's visibility work

The PC and the Xbox package now run the Direct3D 12 back end (`gpu/d3d12/`, built by `gpu/d3d12/build.py`;
`RX_D3D12=1` selects it, and the PC build makes it the default). This page records two things measured
on this PC: how much memory the back end's path actually uses against the two limits a player asked for
(working set ≤ 5,000 MB; RAM + VRAM ≤ 12 GB, then a tighter 9 GB ask), and where the game's visibility
work already happens — plus the two back-end gaps that are visible in a run.

Every number below is a measurement, not an estimate, and section 4 says exactly how they were taken.

## 1. The limits, and what was measured

The game was run through the control bridge (`scripts/longshot_ctl.py launch ... --repo-save
market-entrance`) with `RX_D3D12=1 HOS_WS_CAP_MB=5000 HOS_MEMORY_MB=9472`, teleported across maps
(`teleport 3/1/0`), and sampled every 3 s from outside: the process's working set and private committed
bytes (`Get-Process`), and the process's GPU memory counters (`\GPU Process Memory(*)\Dedicated Usage`
and `\Shared Usage`).

| map | working set max | committed (private) max | VRAM dedicated max | GPU system memory max |
|---|---|---|---|---|
| **desktop budgets** (`RX_D3D12_TEXTURE_BUDGET_MB` unset: the card-sized rule, 10,925 MB) | | | | |
| Market | 5,000 MB | 20,448 MB | 10,220 MB | 6,815 MB |
| **budgets for a small machine** (texture 3,072 MB, mirror 256 MB, target pool 128 MB) | | | | |
| Market | 4,620 MB | 16,066 MB | 6,862 MB | 7,154 MB |
| Hyrule Field | 4,258 MB | 15,364 MB | 6,567 MB | 5,681 MB |
| Kokiri Forest | 4,975 MB | 17,731 MB | 8,499 MB | 6,100 MB |
| Market (again) | 4,817 MB | 16,510 MB | 6,996 MB | 6,100 MB |

* **The 5,000 MB working-set limit holds.** The hard maximum from `HOS_WS_CAP_MB=5000` keeps the
  working set at or under it (5,000 MB peak in Market, 4.2–5.0 GB across the maps). Pages above it are
  paged out, not refused; committed memory is what carries the rest.
* **RAM + VRAM as Task Manager shows it** (working set + dedicated VRAM): 15.2 GB at desktop budgets in
  Market; 11.4–13.5 GB at the small-machine budgets (Market 11.5, Hyrule Field 10.8, Kokiri 13.5).
* **"Shared" as committed + VRAM** (committed private + dedicated + GPU system memory): 33–37 GB at
  desktop budgets in Market; 27.5–29.7 GB at the small-machine budgets.

So **12 GB of working set + VRAM is nearly reachable** (10.8–13.5 GB measured, Kokiri Forest the worst),
and **9 GB is not reachable with switches alone**. The blockers are concrete:

1. **Committed alone is 15.4–17.7 GB**, which is above 12 GB before VRAM is counted. With
   `HOS_MEMORY_MB=9472` the game's guest heap is 6,556 MB (the host asks for 9,472 MB of guest memory);
   the rest is the renderer's committed resources — its GPU system-memory allocations alone are
   5.7–7.2 GB — plus the caches. Committed cannot go below the guest's touched pages, so a 9 GB
   RAM+VRAM target needs a *much* smaller guest memory setting, and that is a host decision, not a
   renderer one: `HOS_MEMORY_MB=7168` was tried and the game died at boot (guest fault 3 s in, before
   the first present), so the game does not fit in that little guest memory as it stands.
2. **Dedicated VRAM is 6.5–8.5 GB at a 3 GB sampled-texture budget.** The rest is render targets
   (~900 MB), the texture heaps' slack, VRAM mirrors, the pipeline store and the upload rings. Lowering
   the texture budget further costs texture quality (thrashing), and the targets and heaps need a
   renderer change, not a switch.

## 2. The levers that exist

| switch | default | what it holds |
|---|---|---|
| `HOS_MEMORY_MB` | the build's | the guest memory the game is given (heap ≈ 69 % of it) and so most of committed |
| `HOS_WS_CAP_MB` | off | a hard working-set maximum (`host/ws_floor.h`) |
| `RX_D3D12_TEXTURE_BUDGET_MB` | the card's rule (10,925 MB here) | the sampled textures held in VRAM before the longest-unused go |
| `RX_D3D12_MIRROR_MB` | 1,536 | GPU-visible copies of guest pools (VRAM), held until the pool is freed |
| `RX_D3D12_TARGET_POOL_MB` | 256 | render targets kept for reuse |
| `RX_D3D12_PIPELINE_STORE_MB` | 4,096 | the pipeline store's capacity |
| `RX_D3D12_BOUNCE_CAP_MB` | 16 | the per-frame bounce allocations |
| **`RX_D3D12_LEAN_MEMORY`** | off | **new**: gives the four budget switches above their small-machine values (texture 3,072, mirror 256, target pool 128, pipeline store 1,024) *when a switch of its own is not set*. Nothing changes unless it is asked for; a switch set by hand still wins. `d3d_device.cpp` `env_int`, the texture budget's own read in `d3d_texture.cpp` |

The measured "small machine" row above is what `RX_D3D12_LEAN_MEMORY=1` now does in one switch (it was
measured by setting the four budgets by hand, which is exactly what the switch expands to).

## 3. The game's visibility work, and the two D3D12 gaps

**The game does its own culling on the GPU.** Its compute culling passes (program key `53caac5f` among
them) write the indirect draw arguments and counts, and it asks for occlusion query results to decide
what stays: the renderer's job is to give those asks the GPU's real samples-passed counts.

* **Vulkan** does exactly that (`gpu/vk/vk_replay.cpp`'s "Real occlusion counts", on unless
  `RX_VK_OCC_QUERIES=0`: each report's run of draws gets a real occlusion query, its count is copied
  into host memory or read from the pool), so the game's occlusion culling works there. It also
  implements the copies the game makes of its own textures.
* **Direct3D 12 has no occlusion-query support at all**: the only query heap it creates is a
  timestamp heap for timing (`d3d_device.cpp`, `D3D12_QUERY_HEAP_TYPE_TIMESTAMP`), and no `BeginQuery`/
  `EndQuery`/`ResolveQueryData` is issued for the game's visibility asks. Whatever the game reports as
  "seen" in a D3D12 run is therefore not the GPU's count: its occlusion culling cannot cull, and more
  geometry is drawn than the Vulkan path draws. **This is the biggest remaining GPU-work gap between
  the two back ends.** The port is not done here: it is the Vulkan machinery (~350 lines: the query
  runs per report, the copies at a recording's end, the pool reads, the queue state) brought onto
  `d3d12_recorder`/`d3d12_replay`'s command stream, and it was not implemented and verified in the
  session that wrote this page.
* **Two copy kinds are silently left out** (`d3d_texture.cpp`): a texture-to-buffer copy
  (`copy_t2b`, `skipped(6, ...)`), and a scaled or converting texture-to-texture copy. Both are
  counted and logged, and the 600-present summary reports them (`copies: N made, M left out`), but they
  do nothing. The game does issue them (in a Market run: 5,512 copies made, 265 left out), so a
  feature that reads one of those buffers — a scaled-down screen copy, a thumbnail — reads stale data.
  The Vulkan path does not leave them out. These are the "fallbacks that silently do nothing" to close
  next; the texture-to-buffer one needs a readback staging buffer into guest memory, the scaled one a
  compute or a render pass (Vulkan's `/vk_xfer.cpp` blits).

## 4. How the numbers were taken, and honesty notes

* Run: `python -I scripts/longshot_ctl.py launch "C:\Users\barto\Games\Longshot\default"
  --repo-save market-entrance --run <dir> --ready bridge` with the environment above; then
  `status`, `press A` if the title screen is up, `teleport N`, `quit`. The sampling loop read outside
  the game every 3 s: working set and `PrivateMemorySize64` per process, and the `GPU Process Memory`
  performance counters for the game's pid, summing dedicated and shared usage over its instances.
* The D3D12 numbers are the **user's built game** (`v4.0.0-40-g30e05e9f`, source `aa7a3a58` in
  `C:\Users\barto\Games\Longshot\default`), not a build from this checkout, because the PC build path
  is owned elsewhere. `RX_D3D12_LEAN_MEMORY` is in this checkout's `gpu/d3d12/`; it compiles
  (`build.py`, 192 files) and is the one-switch equivalent of the measured row, but the switch itself
  was not run in game — the row above was measured with its four expanded switches, which the switch
  only copies.
* "Shared" figures are reported in both readings because they are not the same quantity: working set +
  dedicated VRAM (Task Manager's memory + GPU) and committed + VRAM (which double counts GPU
  allocations backed by system memory that also appear in committed). The limit the user named (working
  set ≤ 5 GB) is the first column and it holds; the 12/9 GB figures were understood as the first
  reading under section 1's bullets, with the second reading given so there is no ambiguity.
* The runs were taken while another game process was preparing shaders on the same PC (3.5–4.8 GB of
  working set and its own CPU load); that does not change the game's own working-set cap, but it is a
  reason frame rates in the logs are not quoted here as measurements.
