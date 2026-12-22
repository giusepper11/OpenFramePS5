# Labs 60–62 — standalone AGC and real-frame pacing

Use the [previous prerequisites](surface57-59.md), including the automatic
Flow 33 profile, and the [verified installation procedure](surface48-50.md).
Use fresh destinations and package serially. All options are experimental.

```bash
package_lab() {
    local native=1
    if [[ $1 == 54 ]]; then native=0; fi
    OF_AUTO51="$PWD/private-auto51" OF_CONT52=1 OF_RECOVER54=1 OF_NATIVE56="$native" \
        OF_NATIVE_LAB="$1" OF_AUTO51_TEST="$2" bash games/present/package_viewer.sh \
        hangar "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$OUT/$1-$2"
}
for lab in 54 57 58 61; do package_lab "$lab" soak || exit 1; done
package_lab 61 normal || exit 1
package_lab 60 normal || exit 1
```

## Lab 60

The dedicated entry point links the native presenter, graph recorder,
conversion kernels and the Lab 59 synthetic test without the RADV driver
archive. The build still uses the pinned toolchain and the Hangar packaging
slot. The bundled scene is inert. The executable never opens VideoOut.
Check the link report and require successful initialization, three grid
passes, a generated midpoint with nonzero ticks, flags 7, alpha error 0,
status 0, completion and a matching process exit. This checks offscreen
compute independently of a live game's graphics initialization.

## Lab 61

Lab 61 starts from Lab 57. Two consecutive measured producer durations of
at least 30.5 ms select direct output for the next pair. One outlier alone
does not activate this shortcut. In direct mode, a saturated producer sample
allows the next render to start after conversion and retirement of the old
input, no earlier than 27 ms after the previous confirmed real flip. The
controller does not read the synthetic workload schedule. It keeps Lab 54's
90 stable pairs before resuming generation.

## Lab 62

The comparison uses a single phase per launch, including a solo hybrid
Lab 54. Each 2880-pair phase contains three continuous 960-pair cycles
of the same burst pattern. Lab 61 also runs 360 pairs without extra load.
Validate console exit and display handoff separately. Save one log per run.

```bash
bash games/present/check.sh
python3 -B games/present/compare_lab62.py soak54.log soak57.log soak58.log \
    soak61.log --normal normal61.log > cycles.csv
```

Hangar renders with Vulkan at 1080p SDR. The extra GPU load is synthetic.
The graph uses 2160p, 1440p or 1080p internally. Real intervals above
41.708 ms count as late. Rates include startup, direct output and transitions.
The CSV repeats phase percentiles on each cycle row. Cycles share state
and are not independent launches. The fixed run order and short sample
limit conclusions about small differences, long-term stability and other games.

## PS5 results

Each stress run processed 2880 real frames. Rates use the full phase
elapsed time. The three numbers in the late column follow cycle order.

| Lab | Generated | Real FPS | Output FPS | Late by cycle | Total late | Midpoint p95 (ms) | First presentation p95 (ms) | Real presentation p95 (ms) |
| --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: |
| 54 | 2079 | 29.738 | 51.205 | 13 / 18 / 13 | 44 | 7.583 | 33.238 | 49.891 |
| 57 | 2079 | 29.692 | 51.125 | 19 / 18 / 16 | 53 | 7.533 | 33.240 | 49.888 |
| 58 | 2079 | 29.717 | 51.169 | 17 / 16 / 16 | 49 | 7.499 | 33.231 | 49.871 |
| 61 | 2077 | 29.903 | 51.468 | 5 / 4 / 4 | 13 | 7.506 | 39.625 | 49.879 |

In the three 32 ms target windows Lab 61 recorded seven late intervals
versus 49 for Lab 57. Two fewer midpoints were generated across the entire
run. Relative to Lab 57, first presentation p95 rose by 6.385 ms.
First presentation measures render start to the first associated flip
(midpoint or direct real frame). Real presentation uses the real flip.
Neither metric includes controller input or panel response. Keep the
guard optional until its latency cost can be assessed in interactive use.

Without extra load Lab 61 produced 360 real frames and 360 midpoints at
29.928 and 59.857 real and output FPS respectively. It recorded one late
real interval, 7.715 ms midpoint p95 and 33.234 ms first presentation p95.
All five live runs confirmed blank handoff with zero holds and fallbacks.

Lab 60 linked with 18 imports, initialized successfully, passed all three
conversion grids and returned the same sampled midpoint signature as
Lab 59 (`3ad7eaf6`) with flags 7, alpha error 0 and 1,307,700 GPU ticks
including seeding. All six process exits matched the launch PIDs. The
restored title matched its original SHA-256.
