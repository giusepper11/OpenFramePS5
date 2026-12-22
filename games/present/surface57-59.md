# Labs 57–59 — native submission and initialization

Use the [Lab 54–56 prerequisites and installation procedure](surface54-56.md).
Build serially because the external runtime builder shares its work directory.
Use a fresh destination per image. The default native route remains Lab 56.

```bash
build_native() {
    OF_AUTO51="$PWD/private-auto51" OF_CONT52=1 OF_RECOVER54=1 OF_NATIVE56=1 \
        OF_NATIVE_LAB="$1" OF_AUTO51_TEST="$2" bash games/present/package_viewer.sh \
        hangar "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$OUT/$1-$2"
}
for plan in normal ramp burst; do
    for lab in 57 58; do build_native "$lab" "$plan" || exit 1; done
done
build_native 59 soak || exit 1
build_native init59 normal || exit 1
```

## What each test measures

* Lab 57 records both seed inputs together and appends output conversion
  after the graph with a separate dependency barrier. A seeded midpoint
  uses three submissions instead of five. A steady midpoint uses two
  instead of three. Real passthrough still uses its own submission.
* Lab 58 records and flushes the graph on the CPU while the input GPU
  conversion can run. A second command span and distinct descriptor
  tables keep live data separate. The CPU observes input completion before
  submitting the graph. This schedule does not imply concurrent GPU queues.
* Lab 59 soak runs the Lab 58 path for three consecutive 960-pair bursts
  without resetting the producer or controller. Hangar owns initialization
  and renders with Vulkan in all live runs.
* The separate `init59` process calls `sceAgcInit` once and exits before
  the Vulkan renderer can start. It uses two synthetic linear inputs and
  three offscreen tiled buffers. It checks the Lab 55 grid at all three
  heights and generates a midpoint from a two-pixel pattern shift. Require
  successful initialization, three grid passes, nonzero GPU ticks, flags 7,
  alpha error 0, status 0, completion and matching process exit. No display
  handoff occurs. The test executable still links the Hangar dependencies.

Graph timestamps exclude conversions. The Lab 57/58 wait stage includes
output conversion, and Lab 58 input timing covers the remaining wait after
recording. Compare complete midpoint times across variants. A zero output
stage means that there is no separate CPU wait for that stage.

## Reproduce the comparison

Check console process exit and handoff separately. Supply one capture per
argument to the analyzer. It validates each phase before comparing totals.

```bash
python3 -B games/present/compare_lab57.py normal=normal56.log normal=normal57.log \
    normal=normal58.log ramp=ramp56.log ramp=ramp57.log ramp=ramp58.log \
    burst=burst56.log burst=burst57.log burst=burst58.log soak=soak59.log
```

Source and display are 1080p SDR. Flow 33 selects internal graph heights
of 2160, 1440 or 1080, or switches to direct output. The ramp and burst
plans add synthetic Vulkan load. Rates include startup and all transitions.
A late real interval exceeds 41.708 ms. Midpoint p95 is measured over
generated frames only. Signatures cover sampled points, not entire frames.

## PS5 measurements

Each cell uses one complete timing run. The Lab 56 control comes from
the preceding battery. The order was 58 then 57 for bursts, 57 then 58
for the ramp, and 58 then 57 for normal load. An earlier Lab 57 normal
capture had missing dispatch counts and was discarded and repeated after
fixing telemetry. No warmup frames were removed.

| Plan | Lab | Midpoint p95 (ms) | Real FPS | Output FPS | Late real intervals |
| --- | ---: | ---: | ---: | ---: | ---: |
| Normal | 56 | 7.852 | 29.928 | 59.857 | 1 |
| Normal | 57 | 7.725 | 29.928 | 59.857 | 1 |
| Normal | 58 | 7.706 | 29.928 | 59.857 | 1 |
| Ramp | 56 | 7.711 | 29.622 | 53.253 | 31 |
| Ramp | 57 | 7.555 | 29.722 | 53.433 | 22 |
| Ramp | 58 | 7.539 | 29.689 | 53.373 | 25 |
| Burst | 56 | 7.691 | 29.646 | 51.046 | 20 |
| Burst | 57 | 7.497 | 29.707 | 51.152 | 17 |
| Burst | 58 | 7.473 | 29.661 | 51.073 | 19 |

All three routes matched sampled real and midpoint signatures within each
plan. They produced 360, 1053 and 693 midpoints for 360, 1320 and 960 real
frames respectively. Lab 57 had the fewest late intervals under both stress
plans. Lab 58's additional p95 reduction of 16–24 microseconds is too small
to establish a repeatable advantage here. Keep Lab 57 as the native candidate
for repeated comparisons with the hybrid Lab 54 before changing defaults.

### Lab 59 results

The continuous run lasted 97.047 seconds. It produced 2880 real frames
and 2079 midpoints, 29.676 real FPS and 51.099 output FPS. Midpoint p95
was 7.520 ms. Each cycle generated 693 frames. Late real intervals numbered
19, 21 and 17, including 53 of 57 in the three 32 ms target windows.
The longest real interval was 50.062 ms. This is a short stress check,
with no evidence about multi-hour stability.

The standalone probe returned zero from AGC initialization, passed the
three synthetic conversion grids and completed a midpoint with sampled
signature `3ad7eaf6`, flags 7, alpha error 0 and 1,278,552 graph ticks
including history seeding. The Vulkan renderer was skipped. Sharing a
single AGC initialization with RADV in a live process remains untested.

All live runs confirmed blank handoff. All processes reported completion
and matching exit. The restored title matched the backup SHA-256.

See [Labs 60–62](surface60-62.md) for a standalone executable and a
comparison of the controllers under repeated load.
