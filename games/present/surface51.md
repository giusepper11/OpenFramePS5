# Lab 51 — automatic Flow 33 selection

[Labs 52 and 53](surface52-53.md) compare continuous presentation and faster pressure detection.

Generate the [private auto pack directory](lsfg4.md#flow-33-auto-profile).
Use the same pinned GPU checkout and prepared kit as [Labs 48–50](surface48-50.md).
Keep the regular viewer prerequisites and leave other profile flags unset.

```bash
export OF_AUTO51="$PWD/private-auto51"
for plan in normal ramp burst; do
    OF_AUTO51_TEST="$plan" bash games/present/package_viewer.sh hangar \
        "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$OUT/$plan" || exit 1
done
```

The default plan uses Hangar RT alone. The other plans add synthetic
Vulkan work to the producer. Collect one capture per image, following
the console backup, monitoring and restoration procedure in Labs 48–50.

```bash
for plan in normal ramp burst; do
    python3 -B games/present/analyze_lab51.py "$plan" "$plan.log" > "$plan.csv" || exit 1
done
```

The viewer starts at 2160p. Every 60 real pairs it stops the producer,
checks for pending presentation, and selects the next graph. The policy
uses measured producer wall time including waits. The synthetic target
is never a policy input. All tiers retain 1080p SDR source and output.

| Current tier | Reduce quality if p95 reaches | Upgrade after two windows below |
|---|---:|---:|
| 2160p | 24.5 ms | — |
| 1440p | 26 ms | 23 ms |
| 1080p | 28 ms | 24.5 ms |
| Direct | — | 26.5 ms |

The controller can skip tiers under pressure. A second interval above
41.708 ms in a window forces at least one downgrade while generating.
One late interval is allowed for startup. Recovery advances one tier at
a time. Direct retains the last allocation but submits no interpolation.

This diagnostic restarts the camera and seeds history at window boundaries.
Rates in the CSV exclude the gap between the last presentation and the next
seed. Inspect `gap_us` separately from graph setup time (`switch_us`).
The controller responds only after the current window completes.

## PS5 results

Three runs completed 44 windows and 2,640 pairs. All recorded selections
matched the policy replay. The normal run stayed at 2160p for six windows,
with 59.445 displayed frames/s per window and 58.25 flips/s from the first
seed through the last flip, including subsequent seeds and boundary gaps.

| Ramp target | Active tier before → after | Real FPS before → after | Output FPS after |
|---|---|---|---:|
| 25 ms | 2160p → 1440p | 28.771 → 29.479 | 58.958 |
| 27 ms | 1440p → 1080p | 23.506 → 29.479 | 58.957 |
| 30 ms | 1080p → direct | 19.980 → 29.970 | 29.970 |

Each row compares consecutive windows at the same synthetic target.
The ramp recovered through 1080p and 1440p to 2160p. Changing graph
size took 2.88–4.17 ms. Window gaps were 66.7–83.4 ms across runs,
including windows without a graph switch. Continuous presentation needs
separate validation with a persistent producer and frame history.

In the burst run, a jump from 20 to 32 ms left 60/60 real intervals late
before direct presentation took effect. At 27 ms two late intervals
triggered direct presentation despite 58.478 displayed frames/s. Test
shorter pressure detection and a separate sustained-delay rule before
making this profile the default.

The [hybrid backend](native_graph/README.md) uses Vulkan for the renderer,
AGC initialization via RADV, imports, conversions and synchronization.
The native graph already handles interpolation. In the normal run,
Vulkan input and output stages measured 0.584–0.589 and 0.176–0.177 ms
p95 respectively. Native conversion would still need to do this work.
Benchmark it independently while retaining the Vulkan reference.
