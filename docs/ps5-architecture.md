# PS5 GPU architecture

## Scope and evidence

The production target is PS5. Use RDNA 2 as a working reference for the
base console. Verify subgroup behavior, formats, compiler support and queue
overlap on each available configuration. The [RADV probe](ps5-radv.md)
targets Vulkan 1.4 with Vulkan 1.2 shaders. It selects Synchronization2
when available. See [Drift Gate](drift-gate.md) for the measured Slim profile.

The installed C99 planner selects resources and timestamps. Adapters own
the resources. The [CPU Hybrid reference](phase-5.md) defines synthetic
controls. [Vulkan tests](vulkan-compute.md) cover individual kernels and
motion estimates. The separate native archive executes FSR and reads images back for CPU composition.

## Planned native pipeline

Bypass keeps game presentation in control. Temporal upscaling and Native AA
consume jittered color, depth and motion at lower and equal resolution
respectively. Standalone Frame Generation (FG) takes an external display
image with matching temporal data. Combined mode feeds the reconstructed
real image directly to FG. Prepare each real frame once, run AMD optical
flow and interpolation on eligible pairs and keep generated images out of
history. Compose a separate HUD at presentation.

The adapter lends resources through final GPU and display completion.
The SDK will own per-view history, barriers and scheduling. Preserve a
real slot on failure or timeout. See the [release plan](roadmap.md).

## Historical Hybrid candidate pipeline

All estimates and experiments below concern custom host research. They
cannot predict FidelityFX storage, traffic or timing on PS5.

The [motion shader](../tests/vulkan/motion.comp) uses 8×8 workgroups for
search and scoring, 289 displacement candidates and a 511-bin histogram
for global scoring. An 8×8 group alone tells us nothing about the selected
wave size. The following model simplifies Hybrid to compare search scales.
It describes a proposed data flow and does not change the installed API.

| Allocation | Owner and first use | Last consumer or release condition |
| --- | --- | --- |
| Two real packed RGB inputs A and B | Adapter signals rendering complete before search or downsampling | Reconstruction samples A and B. Hold through completion and any separate real presentation or next pair using B. |
| Two half-size images | Slot writes box-filtered inputs for reduced search only | Block and global search finish reading both. |
| Global scores and exposures | Slot writes one record per shift | Reduction chooses the winner and publishes reliability for visibility. |
| Base motion and confidence | Slot writes one record per search block | Visibility reads it directly, or refinement reads it as a seed. |
| Refined field | Hierarchical slot writes one record per output block | Visibility finishes selecting offsets. |
| Prior and current motion metadata | View owns one shared region. Reduction consumes the prior and publishes current evidence in pair order. | Visibility consumes the selection. Order updates after the previous reader, even with multiple slots. Retain only reliable real-pair evidence for the next eligible pair. |
| Visibility words | Slot writes signed offsets and selection flags per output pixel | Reconstruction chooses two, one or zero usable samples. With no support use the real fallback. |
| Candidate output | Adapter lends a distinct surface before submission. Reconstruction writes it once. | Compositor consumes only a ready, current candidate. Release after presentation retires or discarded work completes. |
| Optional diagnostic map | Test slot records per-pixel labels during reconstruction | Hold through inspection or completed copy to host staging. Release staging after the host comparison. |

Wait for each producer before reading or aliasing its storage. Within a slot,
reuse scratch only after its last reader. Across submissions, return busy
and keep the real frame if no slot has completed. On cut, resize, view
change or discontinuity, invalidate the prior and advance a view generation.
Ignore late completions for display and history publication while honoring
their fences. Restart with the current real endpoint. The planner itself
only borrows handles during its call.

## Reproduce the synthetic estimates

From the repository root, build and test first. The report needs no GPU.

```sh
docker compose run --rm --build dev
docker compose run --rm -T dev ./build/check/sdk/openframe_workload
```

For a native single-configuration build, run `pnpm run check` followed by
`./build/check/sdk/openframe_workload`. The estimator lives under
[`tests/quality`](../tests/quality/workload.c) and is excluded from installation.

### Search work per real pair

Let `P = W × H` be the output pixel count. Full search uses `w = W, h = H`.
Half and hierarchical search use `w = ceil(W/2), h = ceil(H/2)`. Define
`S = w × h` and `blocks(x,y) = ceil(x/8) × ceil(y/8)`.

- Base search visits `B = blocks(w,h)` blocks and `C = 289 B` candidates.
  Signed A-to-B shifts range from −8 through +8 on both axes in search
  pixels. A coarse step spans two output pixels. The physical search
  ranges therefore differ across scales.
- Global scoring compares `G = 289 (w−8)(h−8)` pixel pairs on the common
  four-pixel interior. Each comparison covers RGB. Keep these counts
  separate from block candidates.
- Only hierarchical search refines `R = blocks(W,H)` blocks. Double the
  coarse shift and test a 3×3 neighborhood in output pixels, giving
  `F = 9 R` additional candidates. Otherwise both R and F are zero.
  All variants reconstruct at W × H.

For 64×48, full search has 48 blocks, 13,872 candidates and 647,360 global
comparisons. For 127×73, half search has 64×37 pixels and 8×5 blocks.
Hierarchical refinement adds 16×10 blocks and 1,440 candidates there.

### Storage and logical traffic

Count bytes. One slot borrows three surfaces at a common row stride
of at least `4 W` bytes, held for the whole submission. A diagnostic map
adds `4 P` when enabled. All internal images use tight rows. The two
reduced inputs occupy `D = 8 S` bytes together, or zero for full search.
Model 32 bytes per block record and 16 per global candidate, including
room for wider scores. Let `M` be R when refining and B otherwise.

| Stage | Simultaneous scratch bytes | Logical bytes read | Logical bytes written |
| --- | ---: | ---: | ---: |
| Optional box filter | D | 8 P if enabled | D |
| Search and reduction | D + 32 B + 16 × 289 | 8 (64 C + G) + 16 × 289 + 256 | 32 B + 16 × 289 + 256 |
| Optional refinement | 32 (B + R) | 32 R + 8 × 64 F | 32 R |
| Visibility | 32 M + 4 P | (32 + 8) P | 4 P |
| Reconstruction | 4 P | (4 + 32) P | 4 P plus diagnostics |

Sum the traffic columns per pair. Take the **maximum** scratch column.
With N simultaneous independent slots, peak live bytes are
`256 + N × (3 × stride × H + scratch peak + diagnostic bytes)`.
The 256-byte view state is shared and charged once for read and write
per pair. Serial reuse needs one slot. This conservative overlap model
assumes coincident peaks and distinct borrowed surfaces across slots.

Count one read of each input pixel for downsampling, 64 lanes per block
candidate even at partial edges, one motion record and two colors per
visibility decision, then four taps per endpoint during reconstruction.
This is a fixed traffic model. The parity shader clips block support.
Actual traffic depends on cache reuse, alignment, compression and branches.
Excluded costs include local histograms, register spills, extra Local
searches, atomic claims, patch rechecks, display buffers, diagnostic
staging, command storage and allocator overhead. These figures cannot
predict device bandwidth, frame time or image quality.

## Synthetic comparison

One pair, one slot, tight 4-byte pixels, diagnostics off. C and F count
base and refinement candidates. G counts global pixel comparisons.
Peak includes borrowed surfaces. Reads and writes are logical bytes.

| Output | Mode | Base field | C | F | G | Peak bytes | Read bytes | Written bytes |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 720p | full | 1280×720 | 4,161,600 | 0 | 261,736,896 | 15,206,656 | 4,294,680,848 | 7,838,480 |
| 720p | half | 640×360 | 1,040,400 | 0 | 64,292,096 | 14,861,056 | 1,124,440,848 | 9,336,080 |
| 720p | hierarchical | 640×360 | 1,040,400 | 129,600 | 64,292,096 | 15,206,656 | 1,191,256,848 | 9,796,880 |
| 1080p | full | 1920×1080 | 9,363,600 | 0 | 592,352,896 | 34,214,656 | 9,690,584,848 | 17,630,480 |
| 1080p | half | 960×540 | 2,358,240 | 0 | 146,368,096 | 33,438,976 | 2,552,550,928 | 21,002,000 |
| 1080p | hierarchical | 960×540 | 2,358,240 | 291,600 | 146,368,096 | 34,214,656 | 2,702,886,928 | 22,038,800 |
| 2160p | full | 3840×2160 | 37,454,400 | 0 | 2,383,228,096 | 136,857,856 | 38,872,856,848 | 70,507,280 |
| 2160p | half | 1920×1080 | 9,363,600 | 0 | 592,352,896 | 133,747,456 | 10,229,720,848 | 83,985,680 |
| 2160p | hierarchical | 1920×1080 | 9,363,600 | 1,166,400 | 592,352,896 | 136,857,856 | 10,831,064,848 | 88,132,880 |

At 1080p, hierarchical search cuts logical reads by 72.1% versus full
search while increasing writes by 25.0%. Both peak during visibility
with a full-size motion field. Half search saves 775,680 peak bytes
versus either and loses the one-pixel refinement step. These figures
support testing the quality of refinement before adding more passes.

## Provisional budgets

Screen candidates at 30% of full search for both block work (C + F)
and global comparisons (G), rounding down. This leaves room above a
quarter-size field for refinement while requiring a substantial reduction.
Allow 17 bytes per output pixel plus shared history for one slot, covering
12 borrowed bytes, four visibility bytes and one byte for motion and
rounding. These are design targets for this model only.

| Output | Max block candidates | Max global comparisons | Max peak bytes |
| --- | ---: | ---: | ---: |
| 720p | 1,248,480 | 78,521,068 | 15,667,456 |
| 1080p | 2,809,080 | 177,705,868 | 35,251,456 |
| 2160p | 11,236,320 | 714,968,428 | 141,005,056 |

Both reduced variants fit all three limits at each extent. Full search
exceeds both work limits. Recompute peak storage for actual pitches,
live slots, formats and display resources before allocating a console pool.
At 2160p even the full search's global comparison count exceeds signed
32-bit range. Bound **per-candidate** costs separately. For example,
half the 3832×2152 interior at RGB difference −255 and half at +255
can yield `3832 × 2152 × 3 × 255` absolute deviations from the lower
median. Use wider accumulation or bounded partial sums before scaling.

## Playback constraints

At 30 Hz the source interval is about 33.33 ms. At 60 Hz presentation
slots are about 16.67 ms apart. Rendering, synchronization and composition
share the schedule. Determine interpolation headroom from a real-only
baseline and concurrent measurements. Two-sided synthesis must wait for
the second input. Include that wait when measuring added latency.

Keep real frames available on a missed deadline. Reset incompatible history
on cuts and resize. Never feed a prediction back as a real input or recycle
storage before completion. See the [integration contract](integration.md).

As a scheduling exercise at each extent, reserve 27 ms per source interval
for game rendering, 1 ms per presentation for composition and 1 ms per
interval for synchronization and jitter. Serial execution leaves at most
3.33 ms in aggregate. With 31 ms of rendering and the same reserves the
interval is already oversubscribed. Skip interpolation in that case.
These hypothetical reservations do not establish that a contiguous window
exists after B is ready. Actual GPU headroom is unknown. Do not credit
overlap until a concurrent run demonstrates that the game still meets its
deadlines.

## Console experiments

**Unverified on PS5 Base, Slim and Pro.** Use the authorized
[console probe](phase-0.md#early-console-probe) first. For every run
record model, system and compiler versions, flags, display mode, input
sequence, resolution, group size, available counters and shader revision.
Change one variable at a time. If a feature is unavailable, retain the
control and mark the measurement unavailable.

| Probe | Control and variant | Record before adopting |
| --- | --- | --- |
| Wave32 | Keep 8×8 groups. Compare compiler default with a requested 32-lane wave where supported. | Confirm emitted wave size, active waves, pass time and identical integer results. If both compile identically, record a single configuration. |
| Local data share (LDS) | Compare direct endpoint reads with a shared tile including the search halo. | Bytes per group, barriers, bank conflicts if exposed, occupancy, edge parity and pass time. Revert to direct reads on mismatch. |
| FP16 | Compare integer reconstruction with half-precision sample arithmetic. Keep coordinates, tie tests, counters and cost reductions integral. | Maximum channel error, changed decisions, HUD damage and pass time. Keep integer reconstruction if exact controls regress. |
| Register pressure | Compare the same search with loop unrolling disabled and a fixed unroll factor of two. | Registers per lane, spill bytes, resident waves, pass time and equality of winners and confidence. Keep the default if no repeatable benefit. |

After warm-up, collect at least 1,000 display intervals per mode on the
same scene. Compare real-only rendering with repeats against concurrent
rendering and interpolation at the same display rate. Log A/B readiness,
submission, completion, actual display time when available, queue depth,
peak live bytes, misses, repeats and stale frames. Report p50/p95/p99
render, compute and display intervals and the change in input-to-photon
latency using matched external measurements. A submission timestamp alone
cannot establish display latency. Force late work and a cut during flight
and require zero stale presentations and zero history restores after reset.

## Policy workloads

From the repository root, run the separate synthetic model with

```sh
cmake -S . -B build/scaled-host -DCMAKE_BUILD_TYPE=Release
cmake --build build/scaled-host --target openframe_workload quality_workload_tests
build/scaled-host/openframe_workload --compare-policies
ctest --test-dir build/scaled-host -R workload --output-on-failure
```

The default nine rows remain unchanged. The optional 42 rows model one
method per slot at the same pitches and lifetimes as above. Both global
scales reuse resident inputs. Full-size scoring adds eight logical read
bytes for each additional global comparison. It changes neither the
289-entry table nor the peak. Positive margins below indicate remaining
budget. The hierarchical columns cover original, corrected, veto and A/B/C.

| Output | Global full / reduced | Global margin full / reduced | Hierarchical block margin | Hierarchical peak margin (bytes) |
| --- | ---: | ---: | ---: | ---: |
| 720p | 261736896 / 64292096 | −183215828 / +14228972 | 78480 | 460800 |
| 1080p | 592352896 / 146368096 | −414647028 / +31337772 | 159240 | 1036800 |
| 2160p | 2383228096 / 592352896 | −1668259668 / +122615532 | 706320 | 4147200 |

A checks clipped bounds. B and C reuse shared RGB comparisons, keeping
four running quadrant sums and best/second costs, tie counts and winner
indices locally (five 32-bit values per quadrant, 80 bytes per serial
group before compiler allocation). Each supported quadrant ranks 289
costs. The model writes a packed four-byte decision word per coarse group
and reads it once per refined block. It lives from search through
refinement. Visibility still determines peak allocation at these sizes.
Register pressure, spills, parallel reductions and synchronization need
device measurements. Rankings are additional work outside the block
candidate budget.

| Output | B/C extra ranked costs | Extra reads (bytes) | Extra writes and live evidence (bytes) |
| --- | ---: | ---: | ---: |
| 720p | 4018256 | 57600 | 14400 |
| 1080p | 9148006 | 129600 | 32640 |
| 2160p | 37022056 | 518400 | 129600 |

### Decision after paired scoring

**Hold inheritance.** In the [paired host comparison](scaled-motion.md#policy-comparison)
A, B and C reduced background regression counts from 24 to 5, 20 and 1.
Their worst losses were 2886, 515072 and 2340. All preserved HUD, ring
and both strips, but lost foreground quality against corrected in 12,
4 and 16 targets respectively. None meets the foreground criterion.
Keep half search as the local baseline for its lower total SAE, while
tracking its +608612 worst background loss against original.

**Hold reduced global scoring.** It preserved region scores and repeat-A
counts on even translations and met the comparison budget. The subsequent
[stress experiment](scaled-motion.md#half-search-global-stress-results)
lost reliable recovery in six odd-motion cases at each extent. Keep the
289 full-resolution shifts and compensated full scoring as the quality
control. Investigate reducing the number of positions examined per shift
while preserving odd displacements and rejecting ambiguous rescues.
The 30% target measures comparisons. PS5 performance remains unknown.

## Sparse global comparison budget

Run `build/scaled-host/openframe_workload --compare-sparse-global` after
building the workload target above. Synthetic estimates use one slot,
tightly packed four-byte pixels, Half Search and no diagnostics.
For N full midpoint positions and M cells, direct screening costs 289M.
Verification adds up to 12N complete rereads, including screened pixels.
Full scoring costs 289N independently. The 30% ceiling rounds down.

| Output | Block candidates | Direct | Verified max | Global margin | Peak bytes | Verified reads / writes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 720p | 1040400 | 65434224 | 76302192 | 2218876 | 14861056 | 1220521616 / 9336080 |
| 1080p | 2358240 | 148088224 | 172684192 | 5021676 | 33438976 | 2763079696 / 21002000 |
| 2160p | 9363600 | 595807024 | 694764592 | 20203836 | 133747456 | 11049014416 / 83985680 |

All three verified rows fit block, global and peak limits. Each comparison
reads eight logical bytes. Each method writes and reads the 289 × 16-byte
table once. Generated coordinates and streamed rescores need no additional
global buffer. Verified ranking holds thirteen local cost/index pairs
(104 bytes live during search), including the first omitted bound. Stable
serial insertion adds at most 3,666 key tests. Peak remains in visibility.
Local register traffic, spills, cache behavior and timing require device
measurements. The model does not establish PS5 throughput.

## Progressive scoring envelope

Run `build/scaled-host/openframe_workload --compare-progressive-global`.
Synthetic, one tight slot, diagnostics off. Full uses Half Search locally.
Uniform adds at most 289 × 64 pilot visits to 289N, extrema at most 289 × 70.
Replaying the pilot is part of the second traversal. The maximum assumes
no pruning, 65 reductions per replayed shift plus the pilot reduction,
and 41,616 stable insertion tests and moves. The scaled lab substitutes
observed counts. A shift depends on the current completed leader, so
parallel execution may require extra visits or saved histograms.

Each visit reads eight endpoint bytes. Scan four bytes per A core pixel
for extrema. In addition to the usual table read and write, charge 16
bytes per insertion test read and move write. For both full and progressive
rows include local histogram traffic explicitly, unlike the earlier tables.
Count three four-byte read/modify/write operations per visit, a 2,044-byte
clear per histogram and up to two full scans per reduction. This bounds
logical access, including local storage, without predicting external
bandwidth. The serial search holds one histogram. Progressive adds 912
bytes for 70 coordinate pairs, 70 skip indices, six anchors and six
channel values. Both release this storage before visibility. Scalar
operations and coordinate generation are excluded.

| Extent | Full G | Uniform max G | Extrema max G | Limit | Half candidates | Peak bytes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 720p | 261736896 | 261755392 | 261757126 | 78521068 | 1040400 | 14861056 |
| 1080p | 592352896 | 592371392 | 592373126 | 177705868 | 2358240 | 33438976 |
| 2160p | 2383228096 | 2383246592 | 2383248326 | 714968428 | 9363600 | 133747456 |

Block and peak limits hold at all three sizes. Both comparison envelopes
exceed even full work. See [observed host counts](scaled-motion.md#progressive-global-scoring)
for the separate per-pair decision. No GPU timing is implied.
