# Present Lab 5 • LSFG 4.0

This private build replaces the [viewer baseline](viewers.md) midpoint with
an NGP1 graph. Both viewer profiles use the same executor and the same
title IDs as build 4. The launcher labels stay unchanged. Check the
`build=5`, `build=6` or `build=7` log marker. The lab owns the final-color buffers and presentation
queue. It does not intercept other applications or depend on title-specific
patches. A system-wide source of completed frames remains outside this test.

See the [version and hardware compatibility audit](fgng-audit.md) for the scope of the GTA VI evidence.

## FGNG audit

Reviewed [lsfg4 at 818e310](https://github.com/Swordpdf/ps5-fgng/tree/818e3108fc49ed38324f4fdb3623a7db08ff30a0).

* `common/ng_pack.h` and `tools/ngpack.py` describe an ordered graph with
  image roles, bindings, dispatch sizes, parameter bytes and native shaders.
  The verified 3840×2160 flow-50 pack has 256 images, 32 shaders, four lists,
  666 dispatch records and 4,818 bindings across two states.
* `core/pack.c` and `gpu/ng_graph.c` assume native graphics commands and
  allocations. OpenFrame imports the tables at build time and uses the
  matching intermediate SPIR-V with Vulkan descriptors and barriers.
  Native NGS programs are never submitted. The importer checks hashes of
  the pack, ordering manifest and all modules before renaming the compute
  entry point for the existing pipeline builder.
* Seed both endpoints after a reset. Alternate history on each new real
  frame, execute 332 REAL dispatches per incoming image and one ADDED
  dispatch per X2 pair with phase 0.5. Holds invalidate history. The next
  pair clears all images before replay. The baseline uses one fixed graph.
  [Lab 14](surface14.md) also accepts two verified lower flow scales.
* Bilinearly expand the 1080p final SDR bytes to 4K RGBA8. Box-filter the
  generated image back to 1080p. Build 7 fuses this filter with the tiled
  store. Earlier builds fed a linear result to both presenter inputs. REAL bypasses this conversion. No depth or engine motion
  enters the graph. This measures 1080p output with internal 4K processing.

## Private reproduction

Use a local copy of Lossless Scaling and the
[FGNG conversion kit](https://github.com/Swordpdf/ps5-fgng/releases/tag/v1.0.0).
Keep converted data, generated headers, binaries and images private.
The following SHA-256 values identify the tested inputs and result.

| File | SHA-256 |
|---|---|
| Lossless.dll | `91bf76c28891de37b93ebf34c21b4f195da518a0a6f69e9f5dd642e04bb0d540` |
| fgng-lsfg4-kit-2.tar.xz | `b1aee484c026cdca44367803bba21fe6f53b50e602eed6c62113cda7fa3cc29d` |
| lsfg4.ngp | `7c1cb46ecbb12c69514cc63f604bc85f57874dc9d04cfa45336556fa05df9a80` |

Follow the kit instructions for local extraction into `work` and run
`bash make-pack.sh --flow 50` in the kit. Preserve `work/spv` and `data`.
Set `OF_NGP_KIT` to the absolute kit directory in the build environment.
Use Python 3 and the [viewer prerequisites and commands](viewers.md#reproduction)
for both host checks and packaging. Use fresh output directories.
Unset the variable to build the original viewer comparison.

### Flow 33 auto profile

Use the local builder with the pinned kit and the prepared `work` directory
from the kit. Choose a new directory for the size tiers.

```sh
python3 games/present/build_lsfg4.py --kit fgng-lsfg4-kit-2.tar.xz \
    --prepared "$KIT/work" --profile auto --output "$PWD/private-auto51"
```

The builder also accepts `--dll` in WSL with Windows interop. The profile
produces `graph2160.ngp`, `graph1440.ngp`, `graph1080.ngp`, and `build.json`.
The report records the dimensions, size and pinned digest of each SDR pack.
The 1440p and 1080p graphs use the local dimension and dispatch model.
Keep the entire directory private with the other converted artifacts.
See [Lab 51](surface51.md) for automatic selection in the Hangar RT viewer.

### Original viewer checks

Host checks compare every visible output pixel with the generated buffer,
compare two consecutive pairs against arithmetic blending and replay the
first pair after a reset. On PS5, collect a single automatic run per log.

```sh
python3 -B games/present/test_analyze_viewer.py
python3 -B games/present/analyze_viewer.py < viewer.log > viewer.csv
```

## PS5 results

Both titles completed 18 phases and exited normally. Each row below pools
six phases (two trajectories × three buffer counts). Rate is confirmed flips
divided by elapsed time, excluding seeds. Ranges are per-phase percentiles.
All times in the table are milliseconds. X2 intervals over 25.025 ms count
as late. Direct used 41.708 ms.

| Scene | Schedule | Flips/s | MID p95 | Real age p95 | Interval p99 | Late |
|---|---|---:|---:|---:|---:|---:|
| [Hangar RT](ps5-v5-hangar.csv) | Direct | 29.97 | — | 6.916–16.935 | 33.373–50.050 | 11 |
| Hangar RT | Buffered | 59.90 | 8.268–8.277 | 40.549–44.662 | 16.692–16.700 | 1 |
| Hangar RT | Paced | 59.94 | 8.265–8.273 | 40.453–40.668 | 16.693–16.697 | 0 |
| [Sponza](ps5-v5-sponza.csv) | Direct | 29.97 | — | 1.354–11.140 | 33.374–33.379 | 0 |
| Sponza | Buffered | 59.90 | 8.265–8.271 | 35.146–52.005 | 16.694–16.697 | 1 |
| Sponza | Paced | 59.94 | 8.261–8.275 | 34.624–35.090 | 16.692–16.700 | 0 |

The source sustained 29.97 Hz in paced mode for both profiles. Compared
with [build 4](viewers.md), paced real age p95 increased from 21.400–21.684
ms in Sponza and decreased from 43.619–43.900 ms in Hangar RT. These are
separate runs. Real age measures source completion to confirmed flip and
excludes rendering, input and display latency. MID p95 (`mid95` in µs)
covers command recording through fence completion, including queue waits,
conversions and tiled output. It cannot isolate inference time.

All 2,880 X2 midpoints differed on the 8×6 RGB grid from each endpoint and
their integer average (`distinct`). The last midpoint signature (`mid_sig`)
was stable per trajectory across both schedules and all slot counts.
Neither viewer reported holds or timing fallbacks. These checks establish
transport, repeatability and cadence. They do not establish fidelity to the
Windows implementation, motion accuracy or freedom from artifacts.

## Cooperative final-surface adapter

The graph accepts two owner-local `final_surface` views via `ngp_record`.
Build 7 also takes a distinct, writable imported output slot on that device.
The caller supplies the same Vulkan device, a nonzero session and
consecutive 64-bit sequence numbers. The fixed layout is 1920×1080
linear BGRA8 sRGB, 7680 bytes per row, in separate storage buffers.
The caller owns the buffers and is responsible for non-overlap and
synchronization. It publishes readiness only after producer completion
and retains both views through the submission fence. A rejected pair
invalidates history. A new session or gap reseeds the graph. Abort a
failed submission before recycling its resources.

The lab scheduler still bounds each phase to 120 pairs. The graph no
longer assumes this limit. The host replay test deliberately combines
a new first slot and an old second slot, checks rejection, then refreshes
both endpoints and checks deterministic replay. Both viewer paths passed
with the private pack on host Vulkan. The updated Hangar target linked
for PS5. The installed demos were unchanged during the initial host tests.

The runtime's RAGE route currently has no producer for this interface.
Application IDs, display counters and graphics handles from a different
process cannot be used as owner-local surface views.

### Fence completion

A recorded pair is pending until the presenter submission has completed.
The synchronous presenter calls `ngp_complete` only after its successful
fence wait. An error discards the pending pair and invalidates readback.
A timeout still requires aborting the session before reuse. Completion
of compute does not prove panel presentation. Check the flip tag separately.
The host viewer tests reject cross-session pairs, exercise sequence boundaries
at 120 and 2^32 and reject 64-bit wrap. Those boundary tests exercise the
sequence predicate, not a multi-billion-frame render run.

## Build 6 — VideoOut handoff

On PS5 Slim 13.60, [Hangar RT](ps5-v6-hangar.csv) and
[Sponza](ps5-v6-sponza.csv) each completed 18 phases in one automatic
run. Both used the private NGP1 flow-50 graph and 1080p SDR output.
The following counts and rates were the same in both runs. Rates pool
both scenes per mode, excluding each phase's priming flip.

| Buffers | Confirmed flips by slot per title | Prior slots retired | Direct | Buffered X2 | Paced X2 |
|---:|---|---:|---:|---:|---:|
| 2 | 603 / 603 | 1205 | 29.970 | 59.815 | 59.940 |
| 3 | 402 / 402 / 402 | 1205 | 29.970 | 59.940 | 59.940 |
| 4 | 302 / 302 / 301 / 301 | 1205 | 29.970 | 59.940 | 59.940 |

Each configuration had six priming flips plus 720 measured real frames
and 480 measured midpoints. The 1,206 confirmed image flips retire 1,205
previous slots. The final slot stays displayed until a separate confirmed
blank flip before unregister and close. All six blank confirmations
succeeded. No timeout or timestamp fallback was observed. The analyzer
requires the exact slot distribution, retirement count and blank result
for each build 6 configuration. It still accepts historical logs.

Each title had one late interval in the first two-buffer Buffered phase.
Paced X2 had no late intervals. The maximum phase midpoint p95 was
8.274 ms in Hangar and 8.273 ms in Sponza. All 2,880 generated frames
differed from each endpoint and their arithmetic mean on the sampled grid.
The last real and midpoint signatures matched build 5 in every phase.

These are application-side VideoOut confirmations. The run did not
force timeout paths, measure panel or input latency, or validate
cross-process surface access. The display was closed and reopened for
each buffer count. Within a configuration the previous displayed slot
remained leased across phase transitions.

## Build 7 — Surface Lab 3

The cooperative viewer and NGP executor use one Vulkan device. On MID
the box filter writes BGRA8 straight to the leased, tiled VideoOut slot.
This removes the linear midpoint allocation and the subsequent presenter
dispatch on console. REAL and HOLD still use the presenter. The source
image-to-history copy, 4K expansion and graph intermediates remain.

After a compute barrier, a GPU probe reads a 48-point grid and returns
12 bytes to the host after the fence. It reports a signature, RGB
differences against A, B and their mean, and an alpha check for MID.
The diagnostic HUD is still written by the CPU after the probe. GPU
history buffers are no longer mapped for CPU validation on console.
The host additionally generates a linear reference, compares every
visible pixel against the tiled result and checks the GPU probe against
CPU calculations. Both scenes of each viewer passed, including reset
replay. The console grid alone cannot detect every pixel error.

This is independent of the shared CPU pages in Surface Lab 2. No GPU
allocation or Vulkan handle crosses a process boundary.

### PS5 Slim 13.60 results

[Hangar RT](ps5-v7-hangar.csv) and [Sponza](ps5-v7-sponza.csv) each
completed 18 phases. Each row pools two scenes per mode per title.
Rates matched between titles.

| Slots | Direct FPS | Buffered X2 FPS | Paced X2 FPS | Paced late per title |
|---:|---:|---:|---:|---:|
| 2 | 29.970 | 59.815 | 59.940 | 0 |
| 3 | 29.970 | 59.940 | 59.940 | 0 |
| 4 | 29.970 | 59.940 | 59.940 | 0 |

Each viewer confirmed 1,206 image flips and 1,205 retirements per
configuration followed by a confirmed blank. There were no timestamp
fallbacks or holds. Buffered X2 had one late interval per title with
two slots. Direct had eight late intervals in Hangar (one with two slots,
seven with four) and none in Sponza. Late means over 41.708 ms in Direct
or 25.025 ms in X2. Maximum phase midpoint p95 was 8.276 ms in Hangar
and 8.272 ms in Sponza, including GPU checks and fence wait. One run
per build does not establish a speedup over build 6.

All 2,880 midpoints differed from each endpoint and their arithmetic
mean on the sample grid. All 36 phase-end signature pairs matched build 6.
This measures application flip confirmations, without panel verification.
