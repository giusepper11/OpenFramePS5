# Labs 54–56 — recovery and native presentation

Use the [Lab 51 prerequisites](surface51.md), the same prepared kit and
pinned GPU source checkout, and empty output directories. Keep the native
shaders, graph packs, generated headers and title images private. Start
with other lab settings unset.

```bash
for plan in normal ramp burst; do
    for native in 0 1; do
        OF_AUTO51="$PWD/private-auto51" OF_AUTO51_TEST="$plan" OF_CONT52=1 \
            OF_RECOVER54=1 OF_NATIVE56="$native" bash games/present/package_viewer.sh \
            hangar "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$OUT/$plan-$native" || exit 1
    done
done
OF_AGC14=1 OF_AGC_V3=1 OF_AGC_BARRIERS=1 OF_SURFACE15=1 OF_GRAPH50=1 OF_NATIVE56=1 \
    bash games/present/package_viewer.sh hangar "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$OUT/quality55"
```

Collect captures using the [verified installation procedure](surface48-50.md).
For quality use the matching Lab 50 quality log as the control.

```bash
bash games/present/check.sh
cc -std=c99 -Wall -Wextra -Werror -I"$FGNG_SOURCE/gpu" \
    games/present/native_graph/test_convert_record55.c "$FGNG_SOURCE/gpu/ng_gpu_words.c" \
    -o "$OUT/record55" && "$OUT/record55"
python3 -B games/present/analyze_lab52.py ramp ramp54.log > ramp54.csv
python3 -B games/present/analyze_lab52.py ramp ramp56.log > ramp56.csv
python3 -B games/present/compare_lab55.py quality50.log quality55.log > quality55.csv
```

## Workloads

* Lab 54 runs the Lab 53 control followed by the recovery variant.
  Leaving direct mode takes 90 stable pairs. During the final six, the
  producer can start the next render after the older slot retires, at
  least 7 ms after the previous real flip. A new pressure event interrupts
  recovery. Other quality upgrades still take 60 stable pairs.
* Lab 55 compiles seven 8×8 compute kernels. A synthetic preflight checks
  linear RGBA8 inputs, tiled BGRA8 outputs and real passthrough against a
  CPU grid including all edges. The checks require exact 1080p and real
  samples, with per-channel tolerances of one for scaled input and two
  for scaled output. A separate quality run compares generated images
  with rendered midpoint references on the same paths as Lab 50.
* Lab 56 uses Lab 54 timing and shared direct memory. Hangar still owns
  Vulkan and graphics initialization. The presenter consumes completed
  producer frames and submits conversions, interpolation and real output
  through AGC. The build checks the presenter's object imports. The live
  grid check reads 48 points on the CPU. Native conversion submissions
  each wait for completion. The graph GPU timestamps exclude conversions.
  Resolution setup excludes subsequent history seeding.

All routes use Flow 33 with 1080p SDR source and display. The ramp and
burst plans add synthetic Vulkan work. Producer time includes CPU work
and waits. Each rate includes direct pairs and all transitions within
the phase. A late real interval exceeds 41.708 ms.

## PS5 measurements

Seven Hangar RT launches completed with confirmed blank handoff and
process exit. The original title matched its backup after restoration.
Each timing cell represents one short run. Labs 53 and 54 shared a
launch in that order. Lab 56 ran separately. The captures predate the
host-tested cleanup that consolidated the pressure update helper.

| Plan | Lab | Real frames | Generated | Real FPS | Output FPS | Late real intervals | Longest (ms) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Normal | 53 | 360 | 360 | 29.928 | 59.857 | 1 | 50.059 |
| Normal | 54 | 360 | 360 | 29.928 | 59.857 | 1 | 50.049 |
| Normal | 56 | 360 | 360 | 29.928 | 59.857 | 1 | 50.049 |
| Ramp | 53 | 1320 | 1083 | 29.689 | 54.047 | 24 | 66.733 |
| Ramp | 54 | 1320 | 1053 | 29.700 | 53.393 | 24 | 50.057 |
| Ramp | 56 | 1320 | 1053 | 29.622 | 53.253 | 31 | 50.062 |
| Burst | 53 | 960 | 726 | 29.600 | 51.985 | 22 | 66.806 |
| Burst | 54 | 960 | 693 | 29.753 | 51.231 | 14 | 50.062 |
| Burst | 56 | 960 | 693 | 29.646 | 51.046 | 20 | 66.735 |

Lab 54 resumed generation at pair 810 instead of 780 on the ramp.
In the 25 ms recovery window the longest interval fell from 66.733 to
33.405 ms. On bursts it avoided the brief return to generation between
peaks, trading 33 generated frames for eight fewer late real intervals.
Lab 56's longest burst interval occurred in the startup window.

On the ramp, changes of resident graph size took 2.841–4.186 ms in
Lab 54 and 0.724–0.735 ms in Lab 56. Normal midpoint p95 was 7.796
and 7.852 ms respectively. Input p95 rose from 0.587 to 0.668 ms and
output p95 from 0.177 to 0.281 ms. Keep Lab 54 as the comparison
baseline and investigate conversion waits and submission overhead before
promoting Lab 56. These runs do not isolate the cause of late intervals.

### Lab 55 quality

The native grid checks passed. Comparing with the earlier hybrid Lab 50
capture gave matching real and reference signatures across six phases
with 964,800 sampled locations per phase per route. Each cell below shows
hybrid / native mean absolute error against rendered references (0–255).

| Graph height | Slow camera | Fast camera |
| ---: | ---: | ---: |
| 2160 | 3.2218 / 3.2225 | 3.7946 / 3.7954 |
| 1440 | 3.7433 / 3.7434 | 4.4494 / 4.4498 |
| 1080 | 3.4848 / 3.4848 | 4.5169 / 4.5169 |

Sampled midpoint signatures matched only at 1080p. The largest absolute
PSNR difference was 0.0021 dB. These samples cannot establish perceptual
equivalence, HDR behavior or performance at a 4K display resolution.

Continue with [Labs 57–59](surface57-59.md) for batching, overlapping CPU
recording, standalone initialization and the repeated burst test.
