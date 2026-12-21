# Present Lab 4 • Hangar RT and Sponza

These two local test titles run the existing scene renderers with the
[Present Lab schedules](README.md#reading-the-test) at 1920×1080 SDR.
The original interactive demos and the standalone synthetic lab keep their
own title IDs and builds.

| Profile | Title ID | Run 1 | Run 2 |
|---|---|---|---|
| Hangar RT | PPSA99321 | Camera 1, ticks 0–120 | Camera 1, ticks 150–270 |
| Sponza | PPSA99322 | Camera 1, moving rotors | Camera 4, moving rotors |

Hangar enables both ray-traced shadows and reflections. Each run includes
camera motion. The renderer uses its regular graphics pipeline including
its own depth test and attachments. The adapter borrows the Vulkan device
and queue and records a GPU copy of only the final B8G8R8A8_SRGB attachment
after the render pass. No FSR processing, jitter, temporal reconstruction
or upscaling is enabled. The two profiles use identical presentation SPIR-V.

## Image contract

A completed copy publishes a tightly packed 1080p endpoint in a pair of
Vulkan storage buffers. A transfer barrier makes the pixels visible to
compute and diagnostics. The producer waits for the scene fence. The
presenter reads only final colors and writes the imported tiled display
slot, averaging encoded bytes for MID and copying a single endpoint for REAL
or HOLD. The producer can reuse a slot after its last consumer releases it.

Before the HUD and flip, the CPU samples an 8×6 grid of the mapped input
and output to verify the byte arithmetic. This instrumentation includes
host reads and cache invalidation. It does not copy a whole frame to the
CPU for interpolation. The signature tracks changes in these samples
between consecutive real frames. It cannot establish pixel identity across
the entire panel. Alpha blending two endpoints can create visible ghosts.

## Reproduction

Use the [PS5 build prerequisites](../../docs/ps5-radv.md), shader tools,
and the packed scenes and credit directories from [Hangar](../hangar/README.md)
and [Sponza](../sponza/README.md). Use the material scene for Sponza.
These are local diagnostics with third-party scene assets. Do not redistribute
the images. From the repository root, choose fresh output directories.

```sh
bash games/present/package_viewer.sh hangar "$PS5_VULKAN" "$HANGAR_BIN" "$HANGAR_DIR" build/lab-hangar
bash games/present/package_viewer.sh sponza "$PS5_VULKAN" "$SPONZA_BIN" "$SPONZA_DIR" build/lab-sponza
```

The stage subdirectories contain verified exFAT images. Use one copy per
title ID. Run one title at a time at fixed 60 Hz SDR. Record PresentLab
messages from before launch until the process exits and the console is idle.
Leave the controls untouched for automatic measurement. Each title runs
18 phases of about four seconds each. The HUD identifies the run and mode.

For independent Linux host checks use the Vulkan prerequisites in the
[lab README](README.md#reproduce). Hangar additionally requires ray query
and acceleration structure support. A software ICD can take several seconds
per frame. Only the host viewer check allows a 120-second fence timeout.

```sh
bash games/present/check_viewer.sh hangar "$HANGAR_BIN"
bash games/present/check_viewer.sh sponza "$SPONZA_BIN"
```

The host check compares all 2,073,600 visible pixels in two endpoints and
one midpoint per run against scalar BGRA arithmetic, verifies motion, and
injects an incorrect output sample to test rejection. It uses host memory
in place of VideoOut. The PS5 check uses a two-second fence timeout.

## Reading results

For every combination of n (2, 3, 4), scene (0, 1) and mode (0 direct,
1 buffered X2, 2 paced X2), expect 120 real frames. X2 adds 120 midpoints.
Each phase starts with an extra seed excluded from timing. Compare the
three age95 values within the same run and buffer count. The source timer
includes scene rendering, the color copy and fence completion. The
producer_late counter uses the synthetic lab's 5 ms threshold for completion
after each scheduled start. A longer render can exceed this threshold
while meeting the 33.37 ms producer period. Inspect source_us, output
elapsed_us, late and blocked alongside this counter. See the
[timing definitions](README.md#reading-the-test) for the other fields.

For a single chronological capture with no duplicated lines, run
`python3 games/present/analyze_viewer.py < capture.log > phases.csv`.
The parser expects one v4 marker, all 18 phases in order, motion in every
phase, automated frame counts and COMPLETE. Check process exit separately.
Run `python3 games/present/test_analyze_viewer.py` for synthetic parser tests.

## First PS5 measurements

One automatic run per title completed all 18 phases and returned to idle.
Both X2 modes averaged 59.94 flips/s from 29.97 endpoints/s. Each title
presented 2,160 measured real endpoints and 1,440 midpoints, excluding
18 seed frames. Every measured endpoint changed the sampled signature.
All sampled output checks passed. Neither run reported blocked history
slots or fallback timestamps.

Each range below spans the six phase percentiles for the indicated title
and mode. Age runs from source completion to the real flip, excluding scene
rendering, controller sampling and panel response. Times are milliseconds.

| Title | Mode | Real age p95 | Flip interval p99 | Late intervals |
|---|---|---:|---:|---:|
| [Hangar RT](ps5-v4-hangar.csv) | Direct | 1.821–17.035 | 33.375–50.052 | 20 |
| Hangar RT | Buffered X2 | 43.604–44.022 | 16.693–16.696 | 0 |
| Hangar RT | Paced X2 | 43.619–43.900 | 16.692–16.697 | 0 |
| [Sponza](ps5-v4-sponza.csv) | Direct | 4.870–12.210 | 33.374–33.377 | 0 |
| Sponza | Buffered X2 | 38.298–38.436 | 16.693–16.698 | 0 |
| Sponza | Paced X2 | 21.400–21.684 | 16.694–16.698 | 0 |

Within matched phases, pacing saved 16.718–16.948 ms in Sponza. Hangar RT
varied from 0.083 ms slower to 0.403 ms faster. Its direct mode recorded
19 long intervals with three slots and one with four slots, all on run 1.
Hangar RT exceeded the 5 ms producer threshold on every frame, including
seeds. Its render95 ranged from 14.775 to 14.853 ms, versus 2.670 to
2.678 ms in Sponza. In paced X2, presenter submission through fence
completion including recording took 7.067–7.914 ms at p95 for Hangar RT
and 0.136–0.382 ms for Sponza. This wall time includes queue waits.
The measurements do not isolate the cause of the difference or establish
the visual quality of motion on a physical display.
