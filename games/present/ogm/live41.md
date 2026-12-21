# Lab 41 — live final color to LSFG 4.0 X2

The homebrew Sponza renderer draws a moving camera and animated objects
at 1920 × 1080 SDR. The [middleware](ogm.h) takes its finished color
attachment after the render pass. This test uses no recorded frames,
UHD expansion or replay upload. It requires a cooperating renderer.
It does not connect to GTA VI or measure performance under RAGE load.

## Ownership and synchronization

1. [Sponza](../../sponza/render.c) calls `ogm_publish` from
   `sp_record_live` while its command buffer is still recording. The
   attachment ends in transfer-source layout. The adapter records a GPU
   copy to the alternating shared slot and a transfer-to-host barrier.
2. The [producer](../lab7/dual.c) waits for its fence and invalidates
   its mapping. The presenter flushes its own mapping of the same
   coherent memory. Each device has its own Vulkan handles. Two 10 MiB
   slots carry packed color with no full-frame CPU copy.
3. [The presenter](../gpu.c) validates adjacent, ready endpoints with
   `ogm_imported`, records Flow 33 and waits for completion. A failed
   import stops the test. VideoOut confirms each midpoint and real
   endpoint before `ogm_presented` advances the stream. The source
   slot can be reused after the midpoint read completes. Three distinct
   scanout slots follow their own display retirement rules.

The experiment repeats the [Lab 29 schedule](../surface29.md) on
route 29. Six 90-pair windows sweep fixed delays. Four 300-pair
windows compare fixed starts with feedback. The latency clock starts
at the producer's render start for the newer endpoint and ends at the
confirmed flip. It excludes controller sampling and panel response.

## PS5 Slim results

All ten phases completed. The [measurements](ps5-v41-sponza.csv) cover
1,740 rendered endpoints and 1,740 generated midpoints over 58.091 s
of measured intervals. VideoOut confirmed another ten initial frames,
one per phase. There were no holds, direct frames or fallbacks. The
first two short phases each had one late interval during priming.
The other eight phases had none.

| Phase | Start policy | Median offset | Midpoint work p95 | First flip p95 | Real flip p95 | Flips/s |
|---:|---|---:|---:|---:|---:|---:|
| 6 | Fixed | 7.5 ms | 7.125 ms | 25.834 ms | 42.517 ms | 59.940 |
| 7 | Fixed | 16 ms | 7.127 ms | 17.347 ms | 34.032 ms | 59.940 |
| 8 | Feedback | 20 ms | 7.118 ms | 13.762 ms | 30.443 ms | 59.940 |
| 9 | Feedback | 20 ms | 7.115 ms | 13.760 ms | 30.444 ms | 59.940 |

Each 300-pair phase sustained 29.970 rendered frames/s. The sampled
signatures of the final real and generated frames matched the
[Lab 29 run](../ps5-v29-sponza.csv) in every phase. These signatures
check selected pixels only. The run does not establish visual quality
under other motion, workloads or resolutions.

The viewer retired 3,489 prior scanout slots, confirmed blanking and
exited. The restored Hangar image matched the pre-test backup by SHA-256.

## Reproduction

Use the [Lab 29 prerequisites](../surface29.md#reproduction) and private
graph kit with a fresh output directory. No replay directory is needed.

```sh
bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench41
OF_SURFACE41=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab41 < viewer.log > lab41.csv
```

The host test exercises synthetic validation failures and selected
Vulkan frames with simulated display events. Its sampled signatures
matched the earlier Lab 29 host run. For a temporary Hangar cycle,
verify idle state, backup and installation by readback. Confirm the
build 41 marker, blanking and process exit before restoring the
original image and checking its SHA-256 by readback.
