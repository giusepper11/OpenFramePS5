# Surface Lab 28 — X2 occlusion correction

The [PS5 comparison](ps5-v28-sponza.csv) found lower mean color error
with all three filters. Every filter also increased the endpoint echo
indicator at both camera speeds. Keep the unfiltered X2 path as the
default. The experiment requires an explicit build flag.

## Matched measurements

Each window used 48 X2 pairs in Sponza, 1080p SDR, LSFG 4.0 Flow 33.
The [Lab 27 protocol](surface27.md#method-and-limits) supplies independent
midpoint renders, two camera steps and a synthetic opaque moving panel.
The grid covers 771,840 samples per window with 1,440 newly covered and
1,440 newly revealed samples. MAE is mean absolute error per color
channel on a 0–255 scale. Covered and revealed columns use only the
corresponding panel mask. Echo is the percentage of high-contrast
motion samples close to an endpoint but far from the reference.

| Motion | Filter | MAE | Covered | Revealed | Echo (%) | Midpoint p95 (µs) |
|---|---|---:|---:|---:|---:|---:|
| Normal | 0 · Original | 3.7735 | 15.6822 | 21.3484 | 0.7133 | 7,155 |
| Normal | 1 · Edge | 3.7114 | 1.4961 | 21.3484 | 0.7343 | 7,136 |
| Normal | 2 · Background | 3.6988 | 1.4928 | 16.9512 | 0.8020 | 7,164 |
| Normal | 3 · Patch | 3.5627 | 1.4275 | 16.9336 | 0.7524 | 7,158 |
| Fast | 0 · Original | 4.8502 | 9.6516 | 21.1352 | 1.3246 | 7,141 |
| Fast | 1 · Edge | 4.7894 | 1.1345 | 21.1352 | 1.3642 | 7,121 |
| Fast | 2 · Background | 4.7862 | 1.1338 | 19.1891 | 1.4366 | 7,135 |
| Fast | 3 · Patch | 4.7384 | 1.0593 | 19.1870 | 1.4531 | 7,128 |

Filter 3 reduced overall MAE by 5.59% at normal speed and 2.30% at
fast speed. Echo counts rose from 474 to 500 and from 1,774 to 1,946.
The proxy cannot determine whether viewers would notice more trails.
The panel has a constant color and a straight edge. Its large local
gains do not establish quality on textured or irregular geometry.

All eight windows had one interval over 25.025 ms per 96 measured
flips. The display confirmed 768 measured flips plus eight seeds,
then a blank and exit. Timings include submission and fence waits.
These short windows include reference rendering and do not isolate
filter cost. The original measurements matched Lab 27 X2 quality
totals. The first three configurations also reproduced the same
quality totals in an earlier six-window run.

## GPU path

The opt-in compute pass runs after midpoint generation and before
readback, overlay and display. It reads the two source buffers and
only its own output pixel. It has no access to the reference, visibility
masks, camera speed or panel coordinates. Real frames bypass the pass.

1. **Edge** searches for a uniform foreground crossing a high-contrast
   pixel along either axis. It checks tangent support and compares
   distances to the edge within 32 pixels. Pixels classified as inside
   take the foreground color.
2. **Background** also removes 75% of the positive color projection
   toward the foreground on the other side of the edge.
3. **Patch** adds a symmetric horizontal search from −12 to +12 pixels
   where edge classification failed. It mixes the midpoint equally
   with the aligned endpoint average only when the best five-sample
   match has low error, beats the runner-up and agrees at its center.

All variants skip a 32-pixel border. The exact-color check favors
flat surfaces. Patch matching assumes predominantly horizontal motion.

## Reproduction

Use the [Sponza prerequisites](surface17.md#reproduction) and a fresh
output directory. For the optional Hangar slot, verify idle state and
a known backup, read back the installation, capture the automatic run,
confirm exit and verify the restored original by SHA-256. Keep raw
logs, inputs and packages private.

```sh
bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench28
OF_SURFACE28=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab28 < viewer.log > lab28.csv
```
