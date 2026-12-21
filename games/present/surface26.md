# Surface Lab 26 — LSFG 4.0 X3 and X4

The [PS5 run](ps5-v26-sponza.csv) used Sponza on two Vulkan devices
with imported 1080p SDR sources, Flow 33 and three display slots. Each
window replayed the same 120 source intervals after a fresh seed. The
producer started the next render 7.5 ms after the last generated flip.
Source FPS below is the confirmed real frame rate under this pacing.
The scene advances by source index, so playback duration varies by mode.

| Mode | Source FPS | Flips/s | Generated | Late intervals | First added p95 | Real p95 |
|---|---:|---:|---:|---:|---:|---:|
| X2 | 29.846 | 59.691 | 120 | 1 | 25.841 ms | 42.527 ms |
| X3 | 19.925 | 59.774 | 240 | 1 | 25.835 ms | 59.201 ms |
| X4 | 14.985 | 59.940 | 360 | 0 | 25.821 ms | 75.871 ms |

Latency starts at the beginning of source rendering and ends at the
confirmed flip of the first generated image or the real endpoint.
Each extra fraction delayed that endpoint by about one refresh.
Controller input and panel response are outside this measurement.
Intervals over 25.025 ms count as late. The display confirmed 1,080
measured flips and three seeds, 361 per slot, then a blank and exit.
One short run cannot rank the modes by stability.

## Fractional replay

The private viewer advances REAL history once per new input after
seeding both endpoints. It changes the ADDED phase uniform for each
fraction, waits for its fence and confirms its flip before continuing.
The older source stays reserved through the last GPU read. The lab
uses the fixed producer schedule from Lab 17. Public generation and
pacing APIs retain their X2 contract.

| Mode | Fractions in order | Per-fraction p95 work (µs) | Last pair grid signatures |
|---|---|---|---|
| X2 | 1/2 | 7,117 | c61f10a2 |
| X3 | 1/3, 2/3 | 7,140 / 1,350 | 43f469cd / d0ed1991 |
| X4 | 1/4, 1/2, 3/4 | 7,151 / 1,345 / 1,274 | 9f7fd63f / c61f10a2 / a0799622 |

The first fraction includes history processing. Work times include
submission and fence waits. The CSV uses `mid` for all generated frames
and `p1` through `p3` for per-fraction costs. Each of the 120 X3 pairs
and 120 X4 pairs had distinct 48-point signatures within the pair.
The final X4 half-step matched X2 and all three final real grids matched.
These samples cannot verify motion accuracy, occlusion handling or
visual quality in a game.

## Reproduction

Use the [Sponza prerequisites](surface17.md#reproduction). The host
Vulkan check exercises X3, X4 and return to X2 with synthetic playback.
For the optional Hangar slot, verify idle state and a known backup,
read back the test installation, record the automatic run, confirm
process exit and restore the original with SHA-256 verification. Keep
private inputs, packages and raw logs local.

```sh
bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench26
OF_SURFACE26=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab26 < viewer.log > lab26.csv
```
