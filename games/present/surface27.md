# Surface Lab 27 — Fractional quality on PS5

[Per-fraction measurements](ps5-v27-sponza.csv) cover 576 generated
frames from six Sponza windows at 1080p SDR, LSFG 4.0 Flow 33.
Each multiplier used the same 48 source intervals per motion setting.
Rendering the references adds producer work. Use [Lab 26](surface26.md)
for presentation timing.

## PS5 results

Each row pools errors and sample counts across the generated fractions
of one window. Reduction is relative to the blend MAE. Echo is a
percentage of high-contrast motion samples. Covered and revealed
columns are MAE on the two synthetic visibility masks.

| Motion | Mode | MAE | Blend MAE | Reduction (%) | Echo (%) | Covered | Revealed |
|---|---|---:|---:|---:|---:|---:|---:|
| Normal | X2 | 3.77 | 7.61 | 50.41 | 0.71 | 15.68 | 21.35 |
| Normal | X3 | 3.82 | 6.94 | 44.96 | 0.80 | 28.49 | 23.04 |
| Normal | X4 | 3.79 | 6.60 | 42.58 | 0.77 | 26.23 | 22.60 |
| Fast | X2 | 4.85 | 13.37 | 63.71 | 1.32 | 9.65 | 21.14 |
| Fast | X3 | 4.80 | 12.65 | 62.07 | 1.35 | 16.69 | 22.39 |
| Fast | X4 | 4.78 | 12.23 | 60.88 | 1.32 | 15.72 | 21.96 |

All 12 fraction groups beat the weighted blend on mean error. The X4
half-step matched X2 at both speeds, including the reference signature
and error totals. The largest localized error occurred on newly covered
pixels in the first X4 quarter at normal speed (42.32 MAE versus 3.79
across its grid). The fast run increased the echo indicator for every
multiplier. These short runs use different sets of fractions and do
not establish a perceptual ranking.

The display confirmed 864 measured flips and six seeds, followed by a
blank and exit. Each X4 window had 48 intervals over 25.025 ms out of
192, compared with one per X2 and X3 window. Here X4 renders three
references and one endpoint per pair. This workload differs from the
generation-only comparison in Lab 26.

## Method and limits

The producer advances the camera and scene by 12 or 48 ticks per
source interval at 360 ticks/s. Both runs start from the same pose.
Fast motion covers 6.4 seconds of the tour versus 1.6 seconds at the
normal step. This changes the views sampled as well as motion speed.
The multiplier changes the fractions evaluated within a pair, while
the source endpoints remain fixed for each step.

A synthetic opaque 192×480 panel travels 24 pixels to the right per
source interval at both speeds. Its position is exact at every fraction.
For each fraction the producer renders the scene, paints the panel and
saves a 240×67 grid. It then overwrites the render slot with the real
endpoint. Only real endpoints enter the generation graph. The viewer
checks the output against the GPU signature and samples before the HUD.

- MAE averages absolute B, G and R channel differences on the 0–255
  scale, including the panel. The baseline blends the two endpoints
  at the same fraction, rounding to the nearest integer.
- Covered and revealed MAE use samples where the known panel mask
  changed since the older endpoint. These masks do not label native
  scene geometry. Small regions and a fixed grid limit precision.
- The echo rate uses samples where endpoint luma differs by at least
  32. It counts generated luma within 6 of either endpoint and at
  least 24 away from the reference. This proxy can miss visible trails
  and flag other errors. A visual review is needed to judge perception.

## Reproduction

Use the [Sponza prerequisites](surface17.md#reproduction). The optional
Hangar slot requires an idle console, verified backup and installation
readback. Capture the run, confirm exit, then restore and verify the
original SHA-256. Keep private assets, packages and raw logs local.

```sh
bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench27
OF_SURFACE27=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab27 < viewer.log > lab27.csv
```
