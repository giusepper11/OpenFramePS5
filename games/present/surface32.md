# Surface Lab 32 — GTA VI capture replay in X2

Two PS5 Media Gallery clips identified as GTA VI (PPSA38500) provide
the finished images for this experiment. The game build and original
render rate are unknown. These recordings are separate from the
[PPSA01547 telemetry study](fgng-audit.md). They contain compressed
display images, including overlays. This lab runs in OpenFrame with
the game closed. Live RAGE surface access remains unverified.

## Method

Both clips are 1920 × 1080 H.264 SDR, limited-range BT.709 at 60000/1001
frames/s. Starting at zero-based decoded indices 720 and 420 respectively,
the decoder retains every other frame for 61 frames per clip. This sets
the replay cadence to 30000/1001 Hz. The omitted frames are not treated
as independent ground truth. The first excerpt shows outdoor camera
motion and the second shows a vehicle in a garage.

Before each phase the producer loads 505,958,400 bytes of packed BGRA8
and computes a 48-pixel signature per frame. It copies the decoded frames
into alternating imported slots. The Sponza harness stays allocated but
does not render the input. [Lab 31](surface31.md) expands the pair to
3840 × 2160 on the GPU. LSFG 4.0 Flow 33 produces one midpoint per pair
and the presenter outputs 1080p SDR. The graph starts fresh for each
clip. There is no interpolation across the clip boundary.

The presenter checks the grid of every real frame against the loaded
source before drawing diagnostics. Midpoint samples are compared with
both endpoints and their average. These checks detect some transport and
generation failures. They cannot establish visual quality or HUD stability.
Timing excludes offline decoding and clip loading, and includes the
extra UHD preparation in midpoint work.

## PS5 Slim results

The [two measured windows](ps5-v32-replay.csv) cover 120 pairs in
4.021 seconds after the two seeds. All 122 real-frame grids matched
their decoded sources. All 120 midpoint grids differed from each
endpoint and the simple average. The last real signatures matched
independent host sampling (`ec740881` and `b52ecfa1`).

| Excerpt | Source FPS | Display flips/s | Midpoint p95 | Real flip p95 | Late intervals |
| --- | ---: | ---: | ---: | ---: | ---: |
| Outdoor camera | 29.674 | 59.445 | 7.145 ms | 33.467 ms | 1/120 |
| Garage | 29.926 | 59.940 | 7.138 ms | 32.846 ms | 0/120 |

Source FPS uses 59 publication gaps per excerpt. Display rate uses 120
confirmed flip intervals. Real flip time starts at the producer copy,
so it excludes game rendering and input latency. One interval took two
refreshes. No fallback occurred. The presenter confirmed blanking, the
process exited and the restored Hangar image matched its backup by
SHA-256. These short replays do not measure the GPU budget available
while the game runs.

## Reproduction

Use two private recordings with the format above and at least 121 decoded
frames from each start index. Verify the format and cadence before using
the decoder. FFmpeg 7.1 was used for this run. Keep all media, raw frames,
private graph packs, images and console logs outside version control.
Use the [Lab 31 prerequisites](surface31.md#reproduction).

```sh
export OF_REPLAY_DIR="$PWD/build/private-replay32"
python3 -B games/present/replay32.py "$OF_REPLAY_DIR" "$FIRST" 720 "$SECOND" 420
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench32
OF_SURFACE32=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab32 < viewer.log > lab32.csv
```

The host smoke test samples both clips. Only a full console run tests
all 120 pairs. The test image contains both private recordings as raw
excerpts. For a temporary Hangar deployment verify the idle state,
backup and installation by readback, then verify exit and restore the
original image by SHA-256.
