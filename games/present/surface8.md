# Surface Lab 8 — Hangar RT and LSFG 4.0

## Setup

The producer uses the Hangar RT renderer with profile 3, animated instance
transforms and ray queries. Camera pose zero repeats its smooth eight-second
tour while the animation tick continues. The renderer copies final SDR color
on the GPU into one of two 10 MiB regions using a transfer destination buffer.
The consumer imports the same regions as storage buffers on a separate
Vulkan device. Only the final 1920×1080 BGRA8 image enters the LSFG 4.0
flow-50 graph, which runs internally at 3840×2160 and outputs 1080p SDR.

Both devices share one title and one physical GPU. The producer waits for
its fence before publishing an input. The viewer waits for the previous
midpoint read before releasing a slot for reuse. No full-frame CPU copy
is required. The paced X2 schedule requests the next input 7.5 ms after
the previous MID flip, except for the initial request after priming.
This experiment measures the complete application path. It does not
establish simultaneous GPU execution or sharing across processes.

## Reproduction

Use the [private graph](lsfg4.md#private-reproduction) and the
[Hangar viewer prerequisites](viewers.md#reproduction). From the project
root, select one host Vulkan ICD supporting ray queries and host import.
Use a new output directory and leave the other surface variants unset.

```sh
bash games/present/lab6/check_import.sh "$SCENE_BIN" --hangar8
OF_SURFACE8=1 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
```

On lavapipe the short test checked three changing REAL frames and two
MID frames, including slot reuse. All visible tiled pixels matched the
shared renderer output or the linear graph result. The same check
rejects misalignment, repeated imports and out-of-order input requests.
The [Lab 7B](lab7/README.md) host regression retained its signature sequence.

The package reuses the Hangar title ID. Keep the graph and binaries
private. Back up and verify the installed image before replacement on an
idle console. Check the uploaded image by readback, run once without pad
input and collect a fresh log. Require `build=8`, `route=8`,
`distinct_devices=1`, `input=import` and `import_error_line=0`. Verify exit
before restoring the original image and comparing its SHA-256.

## PS5 Slim 13.60

One run used three VideoOut slots. The seed is excluded from the timed
flip count. The comparison uses separate runs with different synthetic
renderers and the same request schedule.

| Metric | Lab 7B Orbit | Lab 8 Hangar RT |
|---|---:|---:|
| REAL / MID / HOLD | 1,800 / 1,800 / 0 | 1,800 / 1,800 / 0 |
| Duration (s) | 60.076685 | 60.076684 |
| Confirmed flips/s | 59.923 | 59.923 |
| Intervals over 25.025 ms | 1 | 1 |
| Flip interval p95 / p99 (ms) | 16.689 / 16.695 | 16.689 / 16.694 |
| Producer work p95 (ms) | 0.128 | 16.800 |
| MID work p95 (ms) | 8.253 | 8.230 |
| Request to REAL flip p95 (ms) | 42.523 | 42.512 |
| Producer completions over 5 ms from due time | 0 | 1,801 |

The 5 ms diagnostic threshold counts all inputs including the seed.
Every Hangar input exceeded it. Only one display interval exceeded the
separate X2 threshold. No source slot blocked and no timestamp fallback
occurred. Producer work includes submission and synchronization. MID work
includes the probe and fence wait. These application timings do not measure
controller-to-panel latency or isolate shader costs.

All 1,800 REAL transitions changed grid signature. Each of 1,800 MIDs
differed from both endpoints and their arithmetic mean on the 48-point
grid. Final REAL and MID signatures were `da6aff55` and `06fcbedb`.
The slots confirmed 1,201 / 1,200 / 1,200 flips including priming,
3,600 retirements and a final blank. The viewer completed and exited.
The restored image matched the original backup. External capture and
longer runs are still needed to assess visible artifacts and stability.
