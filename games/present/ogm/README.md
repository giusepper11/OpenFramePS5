# OpenFrame Graphics Middleware — Labs 35–40

The [private C99 adapter](ogm.h) connects a cooperating Vulkan renderer
to the existing generation stream. The PS5 viewer exercises LSFG 4.0
Flow 33 at X2. Its inputs are two [recorded GTA VI clips](../surface32.md).
The viewer runs in its own title with the game closed. It does not have
access to live RAGE images, motion vectors or presentation.

## Renderer contract

1. **Lab 35.** Open one serialized `of_generation` stream with an
   owner-local backend. Supply the device and two Vulkan commands in
   `ogm_adapter`. Seed the stream with a displayed source. Keep session
   IDs nonzero and sequences contiguous. Request X2 with
   `of_generation_source` before recording.
2. **Lab 36.** Provide a resolved 2D BGRA8 sRGB image, 1920 × 1080 or
   3840 × 2160, mip zero and layer zero. The renderer owns the queue,
   transitions the image to `TRANSFER_SRC_OPTIMAL`, synchronizes its
   writes and supplies accurate metadata. `ogm_record` copies the new
   endpoint into a dedicated packed transfer-destination storage buffer
   and records the midpoint using the previous packed color. Keep both
   colors and the tiled output disjoint, including their backing memory.
   The renderer handles subsequent image layout transitions.
3. **Lab 37.** Submit once after recording succeeds. Retain all resources
   until the fence and any display use have completed. The transfer to
   compute barrier orders the shader read. Call `of_generation_finish`
   with the fence outcome. A failed submission requires a new seed after
   draining. Never reuse a displayed slot before its replacement is
   confirmed. The [viewer](../app.c) checks ownership on every flip.
4. **Lab 38.** For an optional separate HUD layer, call
   [`ogm_mask`](motion.h) on CPU-visible rows before flushing and supplying
   the [fixed HUD pass](../lab34/README.md#static-hud-experiment). It
   retains only fully opaque pixels with zero supplied displacement.
   Without vectors the caller identifies stationary elements. This mask
   does not supply optical flow to LSFG. The host Vulkan test used
   synthetic displacement and opacity, preserving 2,912 static pixels
   per masked frame. The PS5 clips have baked-in UI and no separate layer.
5. **Lab 39.** Call `ogm_presented` after each confirmed midpoint and
   then after the real endpoint. It rejects missing, repeated or reversed
   confirmations. The viewer uses the existing Lab 29 deadline policy
   to schedule the next producer wakeup relative to the confirmed
   midpoint. Output is 1080p SDR at a nominal 60 Hz.

## Lab 40 on PS5 Slim

The replay fixture expands decoded 1080p frames to UHD. It uploads the
newer endpoint to an optimal-tiled Vulkan image on the presenter device
before the middleware reads it back into GPU scratch. This extra upload
stands in for the renderer. No CPU image readback is required for the
adapter. The recorded content has no additional native UHD detail.

| Clip | Test | Confirmed midpoints | Flips/s | Midpoint work p95 | Lab 33 p95 |
|---|---|---:|---:|---:|---:|
| Outdoor | Normal replay | 60 | 59.445 | 8.253 ms | 7.148 ms |
| Garage | Normal replay | 60 | 59.445 | 8.268 ms | 7.157 ms |
| Outdoor | Holdout | 30 | 58.958 | 8.306 ms | 7.247 ms |
| Garage | Holdout | 30 | 58.958 | 8.290 ms | 8.019 ms |

All 180 pairs completed with zero direct fallbacks. Each short phase
had one double-refresh interval. Including four seeds, three display
slots received 364 confirmations. The viewer retired 363 prior slots,
confirmed blanking and exited. The restored Hangar image matched its
verified backup by SHA-256.

The graph allocation grew from 222,837,056 to 256,260,416 bytes.
Normal replay took about 1.1 ms more at p95 than the previous run,
including fixture work. This comparison cannot isolate the image copy
or predict the budget while the game is rendering.

All twelve [score rows](ps5-v40-quality.csv) matched the [Lab 33](../surface33.md)
sample counts, errors and frame signatures. Host previews of the first
holdout midpoint for each clip also matched byte for byte. On PS5 the
whole-grid holdout mean absolute error was 12.2954 outdoors and 5.7831
in the garage versus 18.7093 and 12.9057 for averaging. The minimap
region remained worse at 7.8406 versus 7.1441. Holdouts skip alternate
inputs and measure reconstruction over larger motion. They cannot
establish live 60 Hz image quality or input latency.

## Reproduction

Use the [Lab 33 prerequisites](../surface33.md#reproduction) with
private graph assets, captures and a fresh output directory. The host
test runs the [synthetic contract checks](test_ogm.c) before replaying
selected pairs. Run the [Lab 34 checks](../lab34/README.md) separately
for the motion mask and optional composition pass.

```sh
bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench40
OF_SURFACE40=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab40 < viewer.log > lab40.csv
```

For a temporary Hangar test, verify idle state, back up the original,
verify the installed image by readback and launch once. Check the build
40 marker, completion and process exit. Restore the original while idle
and verify its hash by readback. Keep media, packages and logs private.
