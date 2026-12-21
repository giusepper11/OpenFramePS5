# Surface Lab 31 — finished 4K frames for LSFG 4.0 X2

The [FGNG LSFG notes](https://github.com/Swordpdf/ps5-fgng/blob/lsfg4/docs/LSFG4.md)
describe a generator that consumes finished 3840 × 2160 frames. This lab
adds a matching image size to the [OpenFrame replay interface](ngp.h).
The [RAGE monitor](fgng-audit.md) still provides timing only. The game’s
actual layout, color space, synchronization and presentation path remain
unverified. No game resources or third-party code are included.

## Input contract

An application that owns the Vulkan device can pass two ready, consecutive
views from the same session to `ngp_record`. Each view must describe a
separate linear BGRA8 sRGB storage buffer. Both must use the same size.

| Size | Row bytes | Minimum bytes per view | Input operation |
| --- | ---: | ---: | --- |
| 1920 × 1080 | 7,680 | 8,294,400 | Bilinear expansion |
| 3840 × 2160 | 15,360 | 33,177,600 | One texel per pixel |

Only the exact view range is bound, even for a larger allocation. A
change of extent between pairs reseeds history. The producer must ensure
visibility before graph reads and keep both buffers alive through the
submission fence. Call `ngp_complete` after success. See the
[fence and ownership rules](lsfg4.md#fence-completion).

## Controlled comparison

The fixture uses the Lab 30 Sponza producer and timing schedule. A pair
of GPU passes expands the original 1080p images into two local packed UHD
buffers (63.28 MiB total) before each midpoint. A compute barrier makes
both writes visible to the graph. These extra passes and allocations are
test overhead. They do not measure a game’s rendering cost. LSFG runs at
Flow 33 with one midpoint per pair. Both paths present at 1080p SDR.

On host software Vulkan, the 1080p baseline and UHD fixture both passed
the linear versus tiled pixel checks. The two streams of sampled output
signatures had the same SHA-256,
`520cf494a70de8e58aaefdb50405afa9ce9e35ee7f5aa63c8d765fca32eb5e72`.
This compares two ways of feeding the same synthetic scene. It does not
establish full-frame equality across paths or performance in GTA VI.

## Reproduction

Use the [Sponza and private graph prerequisites](surface17.md#reproduction).
The graph pack, scene, images and raw logs stay local.

```sh
bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
python3 -B games/present/test_fgng_check.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench30
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench31
OF_SURFACE31=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab31 < viewer.log > lab31.csv
```

The optional Hangar slot requires a verified backup on an idle console.
Verify the installed image by readback, capture build 31 on transport
route 30, confirm process exit, then restore and verify the original.
Live RAGE validation additionally requires an application-provided
source and evidence that the generated frames reached the display.
