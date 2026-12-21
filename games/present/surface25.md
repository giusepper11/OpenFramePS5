# Surface Labs 24–25 on PS5

One [Sponza run](ps5-v25-sponza.csv) completed 12 windows of 120 real
frames and 120 LSFG 4.0 X2 midpoints each. All 2,880 presentations
completed. Rates exclude graph setup, transitions and one seed per window.
Both labs used the [Vulkan adapter](surface23.md), a fixed 7.5 ms producer
offset and three 1080p SDR output slots.

## Lab 24 — Flow under changing load

The producer rendered and fenced the entire 1080p scene three times per
input in windows 1 and 2 to simulate higher load. Other windows used one
render. The [selector](../../docs/adapter.md#flow-selection-and-display-modes)
added the p95 render and midpoint times, including submission and fence
waits. This sum estimates work and can differ from the p95 of total time.
It does not measure GPU occupancy.

| Window | Renders | Flow | Work (µs) | Next Flow | Flips/s | Late intervals |
|---:|---:|---:|---:|---:|---:|---:|
| 0 | 1 | 33 | 9,828 | 50 | 59.691 | 1 |
| 1 | 3 | 50 | 16,214 | 33 | 59.691 | 1 |
| 2 | 3 | 33 | 15,121 | 25 | 59.691 | 1 |
| 3 | 1 | 25 | 9,816 | 33 | 59.940 | 0 |
| 4 | 1 | 33 | 9,825 | 50 | 59.940 | 0 |
| 5 | 1 | 50 | 10,934 | 50 | 59.691 | 1 |

Work at or above 13,500 µs lowered Flow one step. Work at or below
11,500 µs raised it one step. Each change waited for producer shutdown,
GPU completion and the final confirmed flip before reseeding. Four of
1,440 intervals exceeded 25.025 ms. The run demonstrates recovery across
windows. It does not establish seamless switching or a performance gain
over a fixed profile.

## Lab 25 — Source size and cadence

Flow stayed at 33 throughout. The CSV records the unused recommendation
in `next`. Sponza rendered at each listed size. A bilinear compute pass
converted smaller BGRA8 frames to 1080p before interpolation. Native 1080p
skipped this pass. The producer reserved 6 MiB for resize geometry and
2 MiB for parameters outside the renderer and graph counters.

| Source | Target flips/s | Source FPS | Flips/s | Render p95 (µs) | Late intervals |
|---|---:|---:|---:|---:|---:|
| 1280×720 | 30 | 14.985 | 29.970 | 1,570 | 0 |
| 1280×720 | 60 | 29.970 | 59.940 | 1,564 | 0 |
| 1600×900 | 30 | 14.985 | 29.970 | 2,762 | 0 |
| 1600×900 | 60 | 29.970 | 59.940 | 2,756 | 0 |
| 1920×1080 | 30 | 14.985 | 29.970 | 2,678 | 0 |
| 1920×1080 | 60 | 29.970 | 59.940 | 2,676 | 0 |

Half cadence used every second refresh with a 22 ms submission guard
and a 50.050 ms late threshold. The output remained 1080p SDR. These
tests cover neither 4K scanout nor 120 Hz. Render p95 at 900p slightly
exceeded native 1080p with normalization included. Final real and midpoint
signatures matched across cadences for each size and differed across
sizes. The 48-point samples cannot establish full-frame visual quality.

## Reproduction

Use the [Sponza prerequisites](surface17.md#reproduction) and a new
output directory. The optional Hangar override reuses the title slot.
Verify an idle console and a backup before installation. Read back the
test image, capture the run and confirm exit before restoring the original.
Compare the restored image against the backup by SHA-256. Keep assets,
generated headers, packages and raw logs private.

```sh
cmake -P cmake/check.cmake
bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench25
OF_SURFACE25=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab25 < viewer.log > lab25.csv
```
