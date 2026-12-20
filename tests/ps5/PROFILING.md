# RADV viewer profiling

## In-process budgets

For an opt-in memory run, replace `SP_PROFILE=1` in either package command
below with `SP_BUDGET=1 SP_FP16=1`. Keep timing benchmarks separate.
The diagnostic runs four independent construction trials before the
unrestricted reference viewer. Caps of 32, 64, 128 and 256 MiB apply to
owned VkDeviceMemory allocation sizes. The backend refuses a request
before vkAllocateMemory if it would exceed the cap. A rejection must leave
zero tracked handles and bytes. A different failure stops the sequence.
Construction success alone cannot establish that playback fits.

For a single automatic budget run, use `SP_BUDGET=2 SP_PROFILE=1 SP_FP16=1`.
Use a fresh report slot (archive any earlier profile06 first). The first run
with direct VideoOut records all profile sections, replays the reference
sequence and exits through normal teardown. On later launches an existing
profile06 disables the automatic sequence. The budget trace is still numbered
independently. Timings include diagnostic work. A completed replay marker
does not certify that all reference files existed or all pixels matched.

```sh
node tests/ps5/analyze_budget.mjs Sponza OpenFrame-Sponza-budget-001.tsv OpenFrame-Sponza-profile06.tsv
node tests/ps5/analyze_budget.mjs Hangar OpenFrame-Hangar-budget-001.tsv OpenFrame-Hangar-profile06.tsv
```

Read the new numbered `/data/OpenFrame-<viewer>-budget-NNN.tsv` file.
The viewer flushes rows at startup, after display creation, after each
trial, at reference creation, about once a second during rendering and
on orderly teardown. Force-closing the viewer can omit teardown rows.
Times are process microseconds. Byte counts exclude driver internals,
application assets and imported display surfaces. In trial rows, live and
trial_handles are the post-release counters, peak is the trial high-water
mark and denied is the first request refused by the cap. Other rows report
the reference context when present. The independent pool, largest direct
range at the recorded alignment and flexible bytes belong to this viewer.
Only status ok admits a largest range. A negative size is unavailable.
Keep raw return codes. Never interpret these readings as another title's
available memory or subtract the largest range from the pool to infer usage.

Run these host checks from the repository root with a Vulkan ICD and
the assets and shader tools described below. The CPU check uses synthetic
readings. The viewer checks require UHD startup rejection at all four caps,
verify exact fit and a one-byte shortfall, and then exercise normal output.

```sh
mkdir -p build/budget
cc -std=c99 -Wall -Wextra -Werror -Isrc/radv tests/ps5/test_budget.c -o build/budget/test_budget
build/budget/test_budget
SP_BUDGET=1 SP_FP16=1 OUT=build/budget/sponza bash games/sponza/check_lazy.sh build/sponza/scene-v4.bin build/sponza/inventory.h
SP_BUDGET=1 SP_FP16=1 OUT=build/budget/hangar bash games/hangar/check.sh build/hangar/scene.bin build/sponza/inventory.h
```

## GPU timestamps and allocation snapshots

Build from the repository root with the same external headers, shader inventory,
toolchain and scene files as the [Sponza](../../games/sponza/README.md) and
[Hangar](../../games/hangar/README.md) checks. Keep all outputs local.

```sh
bash tests/ps5/check_profile.sh build/sponza/inventory.h
bash games/sponza/check_lazy.sh build/sponza/scene-v4.bin build/sponza/inventory.h
SP_PROFILE=1 bash games/sponza/package.sh "$PS5_VULKAN" build/sponza/scene-v4.bin \
  "$SCENE_DIR" build/profile/sponza-package build/sponza/inventory.h "$AMD_TREE"
SP_PROFILE=1 bash games/hangar/package.sh "$PS5_VULKAN" build/hangar/scene.bin \
  "$AMD_TREE/media/cauldronmedia/Hangar" build/profile/hangar-package build/sponza/inventory.h "$AMD_TREE"
```

This flag enables private context callbacks in every linked RADV unit. The builds
use the original title IDs. Keep rollback copies. Run one viewer at a time.
A fresh run requires direct VideoOut and an absent report file. The viewer
preserves existing files, including partial reports. Move the previous report
to a separate archive before repeating. After the completion marker, the
viewer remains interactive until closed. Copy the corresponding file from
`/data` to the local results directory.

```sh
node tests/ps5/analyze_profile.mjs Sponza OpenFrame-Sponza-profile02.tsv > Sponza.json
node tests/ps5/analyze_profile.mjs Hangar OpenFrame-Hangar-profile02.tsv > Hangar.json
node tests/ps5/lifetimes.mjs Sponza.json Hangar.json > lifetimes.json
node tests/ps5/compare_scratch.mjs baseline/Sponza.json Sponza.json > sponza-delta.json
node tests/ps5/compare_scratch.mjs baseline/Hangar.json Hangar.json > hangar-delta.json
```

## Selective color storage

Prefix either package command above with `SP_FP16=1` alongside `SP_PROFILE=1`
to write `profile05.tsv` (phase 2 used `profile04.tsv`). Use a fresh output directory. The default
`SP_FP16=0` retains the FP32 baseline. The FP16 path requires Python 3,
spirv-val, the pinned FP32 inventory and RGBA16F image support. It changes
the shared output, both rotating display colors and the FG color pyramid.
Reconstruction history, depth, motion and arithmetic retain their original
precision. Host checks accept the same storage switch.

```sh
SP_FP16=1 bash games/sponza/check_lazy.sh build/sponza/scene-v4.bin build/sponza/inventory.h
SP_FP16=1 bash games/hangar/check.sh build/hangar/scene.bin build/sponza/inventory.h
node tests/ps5/analyze_profile.mjs Sponza OpenFrame-Sponza-profile05.tsv > Sponza.json
node tests/ps5/compare_fg.mjs phase2/Sponza.json Sponza.json latest.log phase2/latest.log > fg.json
```

Repeat with Hangar and its own log. Keep the matching FP32 BMPs under
`/data` (Sponza 811–816 next/mid, Hangar 001 sections 0–3 real/mid).
Collect the viewer log through profile completion. The replay compares
RGB8 channels after timing. Omit the log only for a memory and timing
comparison without quality validation. The sum of per-pass referenced
bytes counts reuse and cannot establish actual DRAM bandwidth.

## Frame generation work

The phase 3 viewer exchanges the uploaded depth and motion allocations
after recording FSR. The memory snapshot labels resources before this
exchange. Check the reconstruction pass for fsr.DEPTH and fsr.MOTION when
the independent fg.inputs upload is absent. Keep that upload for FG without
FSR. In non-reset frames the first writers fully define dilated depth,
motion, disocclusion, interpolated color, mask and base optical flow luma.
Other levels, sparse fields and atomic destinations retain their clears.

Compare with phase 2 using the same FP16 build settings and matching scene
inputs. Include flow, interpolation, preparation and any FG input transfers
in FG time. Report layer correction separately. Both quality logs reference
the same FP32 captures. The earlier compare_precision.mjs command requires
identical pass graphs and applies only to the phase 1 to 2 transition.

## Scratch lifetime checks

The host toggle check requires an ICD supporting external host memory.
It compares real and interpolated pixels across layer and readback changes.
The synchronous backend uses the FG result as the temporary FSR output.
RCAS or the unsharpened copy finishes before FG clears that image. The
allocation appears once as `fg.RESULT` in reports, including the earlier
FSR passes. Do not reuse this pattern across overlapping submissions.
The lifetime tool lists other potential chains for investigation only.

Direct presentation releases readback allocations after validation or
capture. The Sponza startup probe contributes to the recorded lifetime peak.
Hangar omits correction storage. Keep the separate VideoOut import outside
the owned totals. Compare live bytes against profile01 at matching sections.

After sealing the measured profile file, the viewers replay the reference
sequences and compare BGRA pixels against existing local images in `/data`.
Sponza uses sets 811 through 816 (next and mid). Hangar uses set 001 at
step 180 (real and mid). The replay requires readback and is outside the
timed windows and their memory snapshots. Wait for the log message
`profile complete`. Zero differences mean byte identity. A negative
count indicates an unavailable or invalid reference. The report alone
does not prove pixel equality.

Use `SP_PROFILE=2` for a stronger check if historical midpoints differ.
This writes profile03 and keeps the same optimized timing path. After the
measured run it replays each sequence with a dedicated output twice and
with shared output twice. Each replay starts with a history reset.
The first dedicated midpoint is the reference. Log trial 1 measures
repeatability with a dedicated allocation. Trials 2 and 3 compare the
shared allocation to that same reference. The log reports changed BGRA
pixels, the sum of absolute RGB channel errors and the maximum absolute
channel error. Divide the sum by 24,883,200 for the mean 8-bit RGB error.
The last replay is also checked against the historical files. The
temporary CPU reference and control allocations are outside measured
windows and are released before interactive mode.

## Measurement contract

Each section starts with 30 excluded source frames at 1920x1080 and outputs
3840x2160 via FSR 3.1.6, RCAS 50% and frame generation. Sponza records 210
pairs at each of six cameras. Hangar records 150 pairs each for raster, shadows,
reflections and both. The section time spans confirmed midpoints, from the
last warmup midpoint through the last measured midpoint. Writes follow the
final real flip. FPS is twice the number of pairs divided by elapsed seconds.

TSV rows are grouped by section. The analyzer rejects incomplete runs, missing
GPU samples, invalid resource references and inconsistent allocation totals.

- **section** contains the one-based section, measured pairs, warmup frames and elapsed microseconds.
- **timer** contains attempted frames, valid frames, valid timestamp bits and the tick period in picoseconds.
- **gpu** contains interval name, pyramid level, count, summed nanoseconds, minimum and maximum. Consecutive bottom-of-pipe timestamps include synchronization and timestamp overhead. They measure the effect queue from input copies through presentation commands. Scene rendering, CPU work and display wait are excluded. Missing queries remain invalid.
- **mem_total** contains live, high-water and external imported bytes. The first two describe owned Vulkan resource allocations tracked by the backend. External VideoOut is separate. Application assets, borrowed inputs, driver internals, query pools and CPU heaps are outside this counter.
- **mem_resource** contains the group, slot name, allocated bytes and number of referencing intervals in the first measured non-reset pair. History roles rotate between frames.
- **mem_pass** contains the interval, level, unique referenced bytes, bytes also referenced by other intervals, and a comma-separated resource list. The snapshot follows descriptor bindings, including mip aliases, and explicit copy, update and clear commands. A referenced allocation may be only partly accessed. These values are non-additive and do not measure bandwidth or physical residency.
- **complete** contains the section count.

Compare matched profiles. Treat the observed FPS as diagnostic performance.
Use the normal builds for uninstrumented pacing tests. No distribution or public
SDK feature depends on this diagnostic.

## FG Compact

Set `SP_PROFILE=1 SP_FP16=1 SP_BUDGET=2 SP_COMPACT=1` for either viewer's
package command. This experimental build requires direct VideoOut import.
The renderer supplies unjittered 1920×1080 inputs. Optical flow uses two
seven-level R16_UINT luma histories. Interpolation runs at the same resolution.
The final GPU pass applies clamped Catmull–Rom scaling to both frame types
before drawing the HUD at 3840×2160. The temporal upscaler and RCAS are
inactive. The 256 MiB limit applies to tracked owned allocations, including
the optional Sponza layers. The four imported 32 MiB slots are separate.

Run `bash tests/ps5/check_compact.sh SPONZA_BIN HANGAR_BIN INVENTORY_DIR/inventory.h`
on Linux with the shader tools, Vulkan headers and a Vulkan ICD supporting
external host memory and ray queries. This writes two real images and one
midpoint per scene as raw BGRA8. Host runs do not measure console pacing.

On PS5, preserve the original reference BMPs and use fresh profile and
quality paths for a timed run. Retrieve the numbered compact budget TSV,
profile TSV and quality file from `/data`. Run both commands for each GAME
(`Sponza` or `Hangar`).

```sh
node tests/ps5/analyze_budget.mjs GAME BUDGET_TSV COMPACT_PROFILE
node tests/ps5/compare_compact.mjs GAME FULL_PROFILE COMPACT_PROFILE QUALITY
```

GPU times are milliseconds per real/generated pair. The post-run replay
compares tiled output without the HUD against the original full-path BMPs.
It measures the combined change in reconstruction, jitter and generation.
The full-path midpoint is a comparison image, not ground truth.
