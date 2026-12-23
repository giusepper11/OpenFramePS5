# Present Lab 73 · AGC SDK 0.3 at 1080p SDR

This report records the original 24 MiB runtime. See [Lab 74](surface74.md)
for the optimized profile and a paired replay of this baseline.

This standalone C99 client links the public archive. It renders synthetic
frames on the CPU and owns VideoOut. The library has no dependency on the
client, its budget policy or its display code. The test uses no game input.

## Reproduce

Prepare the [SDK build inputs](../../sdk/README.md) and the existing Present
Lab packaging tools. Use a fresh output directory. Keep private packs,
generated headers, the library and the console image local.

```sh
OF_NATIVE_LAB=73 bash games/present/package.sh "$PS5_VULKAN" "$OUT/lab73"
python3 -B games/present/test_analyze73.py
python3 -B games/present/analyze73.py "$RUN_LOG"
```

The image uses the OpenFrame Present Lab slot PPSA99320. Use a 60 Hz SDR
display mode with dynamic resolution, LFC and 120 Hz disabled. Save a
complete kernel log for one run, including the build marker, completion
and process exit. Check separately for a crash or signal. Confirm the
console is idle and preserve the previous image before a deployment.

## What the window measures

The client queries a fixed Flow 33 profile, opens, closes and reopens it,
then exercises a sequence gap and a real-frame fallback before the window.
A real flip retires the preceding midpoint. Only a successful synchronous
generation permits the next midpoint flip. A confirmed midpoint retires
the older real frame. Three disjoint R_X buffers cost 30 MiB including tile
padding and allocation rounding. With the 24 MiB runtime, tracked direct
memory totals 54 MiB. The test counts both input allocations. A client
borrowing two pre-existing compatible inputs would add 34 MiB before any
other presentation resources.

The renderer advances one source step per two confirmed vsync flips. A
60 Hz output therefore targets 30 source frames per second. The source
rate can fall with display delays. The analyzer uses the elapsed time from
the first confirmed real frame through the last real frame, spanning 120
pairs and 240 intervals. A gap above 25 ms flags a likely missed refresh.
Report host-clock substitutions alongside the interval distribution.
GPU timestamps separate the initial seed, real list and added list.
The experimental 4 ms target applies to mean generation time excluding the
seed. A missing sample precludes a passing timing result.

The static ramp spans 0–255. The dark reference at x=32 is 4 and the
white HUD sample is 255. The strip advances 12 pixels per source step.
At the sampled moving edge the older and newer references are 240 and 16.
The sample lies on the ideal midpoint boundary. Inspect its distribution
alongside the static errors. The achromatic pattern can scan out in BGRA
without a conversion pass. It cannot validate red/blue ordering on a color
display. A real color renderer must supply RGBA8 or account for conversion.

## Evidence

| Check | Scope | Result |
| --- | --- | --- |
| Six profiles, both HDR layouts | Host with pinned graphs, simulated GPU completion | Query and mapped sizes agree, three runtime allocations |
| Window analysis | Synthetic host logs | Complete, incomplete and missing timestamp cases covered |
| Client | PS5 cross-build | Linked public archive and verified local image |
| 1080p SDR timing, cadence and pixel samples | Physical PS5 | One completed synthetic window below |
| Other profiles in 0.3 | Physical PS5 | Pending |
| Existing 4K HDR baseline | Prior PS5 build | [Labs 70–72](surface70-72.md) |

### Build 73 · PS5 synthetic window

The 4.003996 s window covered 121 real flips and 120 generated and
confirmed midpoints. All 240 intervals used display timestamps. Source
cadence was 29.970 FPS and confirmed presentation was 59.940 FPS. No
interval exceeded 25 ms. The first history seed took 4.486800 ms separately.

| Measurement (ms) | Samples | Mean | p95 | Maximum |
| --- | ---: | ---: | ---: | ---: |
| Display interval | 240 | 16.683317 | 16.690 | 16.758 |
| GPU generation | 120 | 4.709760 | 4.721680 | 4.729600 |
| Real list | 120 | 4.483701 | 4.495840 | 4.503760 |
| Added list | 120 | 0.226059 | 0.227560 | 0.228120 |

The mean missed the 4 ms target by 0.710 ms. The real list alone exceeded
the target and accounted for 95.2% of mean generation time. These timings
include the instrumented graph boundaries. They do not isolate individual
shaders.

The SDK reported 2 MiB fixed, 20 MiB working and 2 MiB command storage.
Three display surfaces added 30 MiB for a tracked peak of 54 MiB. The
session recorded three SDK allocations and zero additional allocations
during the window. The intentional gap produced one bypass. The startup
reopen and final shutdown succeeded. The HUD and dark samples had zero
absolute error across all 120 midpoints. The moving edge averaged 197.733
on a 0–255 scale. These spot checks leave full-frame quality unverified.

No game compatibility or third-party panel behavior is inferred from this
client. Validate cuts, chromatic content, sustained pacing and renderer
integration separately.
