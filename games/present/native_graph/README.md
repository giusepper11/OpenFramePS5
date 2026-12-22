# Native graph recording experiment

This isolated GPL-3.0-or-later experiment links the graph and GPU word
encoder from the [pinned FGNG checkout](https://github.com/Swordpdf/ps5-fgng/tree/818e3108fc49ed38324f4fdb3623a7db08ff30a0).
It does not copy that code into the MIT library. The graph pack and its
proprietary shader data are external and must not be committed.
[GNU GPL version 3](COPYING)

The recorder emits native graph command words for one completed frame at
a time. It allows one outstanding recording, commits history only after
the caller confirms GPU completion, rejects gaps, and forces a fresh graph
placement and cleared work images after reset, an abandoned submission or a
failed emission. Abandon only after draining possibly submitted GPU work. The
caller owns synchronization, surface validation, device-visible addresses,
submission, retirement and presentation. In particular, the recorder does
not make CPU writes visible to the GPU or ensure image allocations do not
overlap.

## Hybrid Hangar RT comparison

The opt-in `OF_AGC14=1` variant keeps the [Lab 14](../surface14.md)
Vulkan renderer, import route, 4K SDR graph dimensions, X2 schedule,
summary and 1080p SDR display. RADV initializes AGC. Vulkan expands
the source into imported linear RGBA8 buffers. After the Vulkan fence,
the native recorder seeds on the first pair and submits interpolation
through AGC. Only a GPU completion marker allows Vulkan to read the
midpoint, downsample it and write the tiled display buffer. No Vulkan
graph fallback is available in this variant. The FP16 packs are excluded.

Use the Lab 14 prerequisites and an unmodified FGNG checkout at the
revision above. Set FGNG_SOURCE to its absolute path and set
PS5_PLATFORM_INCLUDE to the platform-only include directory for the host
simulation. Use Python 3.10 or later. Leave OF_HDR_PACKS and all other
surface options unset. Both variants embed private shader data. Keep
the combined GPL experiment, packages and captures local.

```sh
export OF_SURFACE14=1
python3 -B games/present/test_analyze_lab9.py
OF_AGC14=1 bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench14
OF_AGC14=0 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$VK_OUTPUT"
OF_AGC14=1 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$AGC_OUTPUT"
```

The host check simulates AGC completion and fills synthetic midpoints.
It checks the Vulkan handoff, channel order and profile changes. It cannot
validate GPU command execution, hardware cache visibility or visual quality.

On an idle console preserve the original Hangar by SHA-256. Use one
verified image at a time and monitor before launch. Capture one full run
per log, without pad input. Confirm the build marker, final blank,
completion and normal exit before swapping. Stop on a crash or outstanding
work. Verify restoration of the original by readback. For repeated trials
alternate the order of the two builds. Compare each pair separately.

```sh
python3 -B games/present/compare_agc14.py vulkan.log hybrid.log > comparison.csv
```

Compare normal phases 1, 6, 11 and 16 separately from warm-up, stress
and extended phases. Negative MID p95 deltas favor the hybrid path.
Times include CPU recording, conversion, submissions and synchronization.
Graph bytes include rounded direct allocations in the hybrid variant.
The comparison requires matching sampled REAL signatures. Different MID
signatures need image review before selecting a default. Identical samples
cannot establish full-frame equality.

### PS5 Hangar RT observation

One SDR run per build, Vulkan first. Both completed 17 phases. Normal
load at a 7.5 ms offset is shown below. Each cell lists Vulkan / hybrid.

| Flow | MID p95 (ms) | Output FPS | Late / 480 | Graph MiB |
|---|---:|---:|---:|---:|
| 50 | 8.262 / 11.162 | 59.815 / 47.556 | 1 / 124 | 186.22 / 160 |
| 33 | 7.149 / 8.795 | 59.815 / 56.636 | 1 / 27 | 149.23 / 134 |
| 25 | 7.052 / 7.972 | 59.815 / 59.815 | 1 / 1 | 143.75 / 126 |
| 50 replay | 8.259 / 11.144 | 59.815 / 47.477 | 1 / 125 | 186.22 / 160 |

At 10.5 ms in the extended Flow 25 run, Vulkan missed 217 of 1,800
intervals and the hybrid missed 465. Neither build reported holds,
blocked slots or timestamp fallbacks. All 17 sampled REAL signatures
matched between builds. All 17 sampled MID signatures differed. Each
build reproduced its own Flow 50 signature. Quality remains unverified.
The hybrid reduced graph memory but increased elapsed generation time.
This comparison cannot isolate native shader cost from the extra
submissions, memory layouts and waits. Both builds confirmed a final
blank and normal exit. The restored image matched the original SHA-256.

### AGC v2 stage measurements

Add `OF_AGC_V2=1` alongside `OF_AGC14=1` for the host simulation and
hybrid package above. Use a fresh output directory. V2 writes back the
placed graph on seed, then only the current ring slot, used command span
and completion marker on subsequent frames. The recorder uses the pinned
graph's barrier schedule and final flush. Completion polling sleeps for
50 µs between checks with a five-second elapsed timeout.

```sh
python3 -B games/present/analyze_lab9.py --lab14 < v2.log > v2.csv
python3 -B games/present/compare_agc14.py hybrid.log v2.log > v1-vs-v2.csv
python3 -B games/present/compare_agc14.py vulkan.log v2.log > vk-vs-v2.csv
```

One physical PS5 run completed all 17 phases and 4,380 midpoints. The
comparison uses the previous SDR captures. V2 reduced MID p95 in all
phases. Sampled REAL and MID signatures matched v1 throughout, including
the final replay. This does not establish full-frame equivalence. No holds,
blocked slots or timestamp fallbacks were reported. The app confirmed
the final blank and exited normally. The restored image matched its backup.

| Normal load, 7.5 ms offset | Flow 50 | Flow 33 | Flow 25 |
|---|---:|---:|---:|
| V2 output FPS | 47.556 | 59.691 | 59.815 |
| V2 late intervals out of 480 | 124 | 1 | 1 |
| V2 MID p95, µs | 10571 | 8218 | 7480 |
| Change vs v1 | -5.29% | -6.56% | -6.17% |

Each entry below is p50 / p95 in CPU elapsed microseconds, measured on
the presenter thread over 240 midpoints including the first seed.
Percentiles are computed independently and should not be added.

| Stage | Flow 50 | Flow 33 | Flow 25 |
|---|---:|---:|---:|
| Vulkan input recording and setup | 4 / 4 | 4 / 4 | 4 / 4 |
| Vulkan input submit and fence | 187 / 189 | 187 / 189 | 187 / 189 |
| Native command recording | 13 / 15 | 12 / 13 | 12 / 14 |
| CPU cache writeback | 6 / 7 | 6 / 6 | 6 / 6 |
| AGC submit and suspend point | 10 / 11 | 10 / 11 | 10 / 11 |
| AGC completion wait | 9736 / 10144 | 7733 / 7816 | 6994 / 7079 |
| Vulkan output recording and handoff | 5 / 6 | 5 / 6 | 5 / 6 |
| Vulkan output submit, fence and stats | 177 / 508 | 175 / 177 | 174 / 176 |
| VideoOut submission through confirmation, outside MID | 14831 / 16677 | 2356 / 4190 | 3021 / 4855 |

The dominant interval includes GPU scheduling, execution and CPU polling.
It cannot isolate shader runtime. Flow 25 still missed 437 of 1,800
intervals at the longer 10.5 ms offset, compared with 465 on v1 and 217
on Vulkan. One run per version cannot separate individual optimizations.

### AGC v3 clock, dependencies and layout

V3 is opt-in. Keep the Lab 14 scene, SDR packs and pacing fixed. Start
with the original list order and linear endpoints. Toggle one factor
at a time, using separate output directories and captures.

| Capture | OF_AGC_TILED | OF_AGC_BARRIERS | Purpose |
|---|---:|---:|---|
| control | 0 | 0 | V2 ordering plus GPU timestamps and counters |
| tiled | 1 | 0 | 64 KiB tiles for the external RGBA8 surfaces |
| scheduled | 0 | 1 | Stable dependency layers within each list |
| combined | 1 | 1 | Measure interactions between the changes |

```sh
export OF_SURFACE14=1 OF_AGC14=1 OF_AGC_V3=1
export OF_AGC_TILED=0 OF_AGC_BARRIERS=0
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench14
bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT"
python3 -B games/present/analyze_lab9.py --lab14 < control.log > control.csv
python3 -B games/present/compare_agc14.py v2.log control.log > instrumentation.csv
python3 -B games/present/compare_agc14.py control.log tiled.log > layout.csv
python3 -B games/present/compare_agc14.py control.log scheduled.log > order.csv
python3 -B games/present/compare_agc14.py tiled.log combined.log > order-tiled.csv
```

The GPU clock is sampled before and after each native submission's
dispatch stream using the [PS5_Vulkan timestamp implementation](https://github.com/mihawk-99/PS5_Vulkan/blob/7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc/driver/ps5vk_query.c).
The first midpoint includes the seed submission. The CSV keeps raw ticks
and uses the [nominal 100 MHz clock](https://github.com/mihawk-99/PS5_Vulkan/blob/7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc/docs/M5_PHASE_C.md#L3159).
GPU spans include barriers and any preemption between timestamps.
The mean residual uses paired CPU submit-plus-wait and GPU totals, divided
by the sample count. It includes queueing, polling and timing overhead.
Missing samples invalidate a timing comparison. Inspect the original log
for the valid count. Compare matching REAL signatures and review any MID
differences before drawing performance conclusions.

The scheduler retains list boundaries, groups independent passes by
dependency depth and accounts for the shared scratch and added surface.
Command counters cover generating submissions only, excluding timestamp
packets, the final completion packet and initial seed. With the pinned
SDR packs the host recorder produced the following counts per midpoint.

| Flow | Dispatches | Barriers, original → scheduled | Command words, original → scheduled |
|---|---:|---:|---:|
| 50 | 333 | 315 → 272 | 21969 → 21152 |
| 33 and 25 | 301 | 285 → 247 | 19863 → 19141 |

To reproduce the host checks, provide the three private SDR pack paths.
The tile check compares all visible 4K addresses with FGNG. The host
integration uses synthetic timestamps and a known spatial color pattern.
It cannot establish GPU speed or image quality on hardware.

```sh
dir=games/present/native_graph
bash "$dir/test_barriers.sh" "$PACK50" "$PACK33" "$PACK25"
out=$(mktemp -d)
for test in tile gpu_timestamp; do
    cc -std=c99 -O2 -Wall -Wextra -Werror -I"$FGNG_SOURCE/gpu" \
        "$dir/test_$test.c" "$FGNG_SOURCE/gpu/ng_gpu_words.c" -o "$out/$test" || exit 1
    "$out/$test" || exit 1
done
```

#### V3 physical PS5 observations

One run per variant in the order below, 17 phases each, with valid GPU
timestamps for all 17,520 midpoints. Normal load at the 7.5 ms offset,
240 pairs per cell. Each cell shows GPU span p95 / end-to-end MID p95
in milliseconds. MID excludes VideoOut confirmation.

| Variant | Flow 50 | Flow 33 | Flow 25 |
|---|---:|---:|---:|
| Control | 10.023 / 10.576 | 7.675 / 8.228 | 6.924 / 7.485 |
| Tiled | 10.047 / 10.603 | 7.755 / 8.326 | 7.000 / 7.564 |
| Scheduled, linear | 9.257 / 9.754 | 6.908 / 7.467 | 6.013 / 6.559 |
| Combined | 9.284 / 9.839 | 6.996 / 7.569 | 6.096 / 6.666 |

Scheduling with linear surfaces reduced MID p95 by 7.77%, 9.25% and
12.37% versus the control. Mean CPU submit-plus-wait time outside the
timestamp span was 108, 106 and 102 µs respectively. Flow 50 improved
from 47.634 to 55.329 FPS, with 39 late intervals out of 480 versus 123.
Its final replay reached 54.285 FPS with 49 late intervals. Flow 33 and
25 both reached 59.815 FPS with one late interval each in normal load.
At 10.5 ms in the extended Flow 25 phase, late counts were 438, 429,
106 and 141 out of 1,800 in run order.

All V3 captures matched the sampled REAL and MID signatures of V2 in
each phase. The earlier Vulkan run had different MID signatures in all
17 phases. Full-frame quality remains unverified. The small tiled
differences need repeated trials with varied run order. No holds, blocked
slots or timestamp fallbacks were recorded. All four runs confirmed
final blank and normal exit. The original Hangar image was restored and
verified by SHA-256. No default was changed.

## PS5 hardware candidate

`hardware.c` is a standalone, experimental client of that recorder. It
allocates direct GPU-visible memory, initializes AGC and submits the native
command stream through `sceAgcDriverSubmitDcb`, waits for a GPU completion
marker, then registers its own three tiled buffers with VideoOut. It creates
two synthetic 4K frames with a moving square and alternates them as inputs.
The test generates 90 midpoints, confirms 180 subsequent flips, and compares
sampled midpoint output after a reset and fresh seed. It rejects a display
interval longer than 25.025 ms. It holds resources on a submission failure
or a flip timeout, and confirms a blank flip before unregistering.

This is AGC native submission, not the PS4-compatible GNM interface. Two
precomputed synthetic inputs do not establish sustained 30-to-60 performance
alongside a live renderer, the correctness of every pixel, or behavior on a
scene cut. The sampled differences do not prove image quality. The program requires an environment in which
`sceAgcInit` and VideoOut can be used by its own executable; a payload
loaded into another application has not been established to satisfy that
contract. A display or GPU timeout can leave work in flight; no cleanup of
those mappings is attempted by the test.

### PS5 Slim observation

On firmware 13.60, the final test generated 90 synthetic midpoints and
confirmed 180 flips in 3.003002 seconds (59.94 confirmed flips/s). The
largest observed interval was 17.007 ms; none exceeded 25.025 ms. The largest
record-to-completion time among the 89 generated pairs inside that measured
interval was 10.819 ms. This is CPU elapsed time including recording, cache
operations, submission and waiting, not an isolated GPU timestamp. The first
pair was generated before the timed interval. Reset and replay produced the
same sampled output as the first pair, and the application confirmed a blank
flip and exited through the system. These are application-side flip
confirmations, not panel latency measurements.

The 960x540-per-frame readback shows the square between its endpoints. Its
sampled horizontal center is 237.0 pixels in A, 245.753 in the midpoint and
253.0 in B. The synthetic capture also shows visible grid-like artifacts in
the static background. Two earlier runs of the same inputs produced the same
capture hash. This is a controlled diagnostic, not proof of motion quality or
compatibility with a renderer-owned live surface.

To build, additionally set `PS5_PAYLOAD_SDK`, `PS5_PLATFORM_INCLUDE`
(the directory containing `ps5platform/`), and `AGC_STUB_DIR` (the link
stubs for `libSceAgc` and `libSceAgcDriver`), `PS5_PIE_SCRIPT` (the title
linker script), `PS5_APP_CRT` (the native title startup object), and
`PS5_FP_SOURCE` (the platform floating-point source). Run
`bash games/present/native_graph/build_hardware.sh <fresh-output-directory>`.
The ELF reads a user-supplied pack at `/data/openframe/lsfg4.ngp`. Do not
distribute the pack or proprietary shaders with the ELF. The test links
GPL-3.0-or-later FGNG code and is a separate GPL program.

For a host control, run `bash games/present/native_graph/test_hardware.sh
<output-directory>` with `NGP_PACK`, `FGNG_SOURCE`, and
`PS5_PLATFORM_INCLUDE` set. Its platform simulates submission, output pixels
and flip confirmations. It checks ordering and the response to submission
failure, GPU timeout, flip timeout and a late interval.

`check.c` is a separate synthetic command-recording test. Its GPU addresses are
invented and its completion signals are simulated. It never submits a
command or generates an image. Do not run its command words on a GPU.

Set `FGNG_SOURCE` to the reference checkout and `NGP_PACK` to an authorized
private pack, and use `bash games/present/native_graph/check.sh`. The ELF
cross-built by that script is only a command-recording diagnostic, not the
hardware candidate above.
