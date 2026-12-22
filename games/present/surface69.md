# Lab 69 — asynchronous presentation and direct FP16 inputs

Use the [Lab 68 packaging commands and assets](surface68.md) with
`export OF_ASYNC69=1` in addition to its flags. Choose new output directories.
Each package uses the same Hangar lab slot. Keep the images and logs private.
Run `bash games/present/check.sh` for the synthetic queue tests. Compare a
matched pair of complete PS5 captures with
`python3 games/present/compare69.py LAB68_LOG LAB69_LOG`.

## Ownership and timing

The renderer imports two 64 MiB allocations as linear RGBA16F color attachments,
with separate framebuffers sharing one depth attachment. Initialization checks
color support, binding alignment, size, offset zero and 30720-byte row pitch.
The pass ends in GENERAL layout. AGC reads those same addresses. This removes
the separate optimal color target and image-to-buffer transfer. This path
requires cooperating linear render targets. It does not accept arbitrary tiled
or compressed images.

After encoding the real frame, submit the next render to the other endpoint
before requesting the real flip. Check its fence while polling VideoOut. Wait
for both the fence and real flip confirmation before starting the midpoint.
Only one producer command can be pending. A failed submission or uncertain
wait prevents reuse. The independent AGC archive remains synchronous and
byte-identical to Lab 68. The overlap is between rendering and presentation.
Concurrent AGC interpolation and rendering were not measured.

Source time runs from recording to the first observed completion and includes
polling granularity. Fence wait is the remaining blocking call after flip
confirmation. Neither is an isolated GPU timestamp. The exposed pair counter
omits submission and presentation waits. Use confirmed intervals for throughput.

## PS5 measurements

Two launches per scene, 120 pairs per launch at 3840×2160, PQ BT.2020,
LSFG 4.0 Flow 33 X2. All timings below are milliseconds.

| Run | Observed source | Fence wait | Real | Mid mean | Mid p95 | Output fps | Late / 239 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Hangar RT 1 | 33.216 | 17.187 | 0.600 | 7.612 | 7.805 | 39.79 | 120 |
| Hangar RT 2 | 33.180 | 17.212 | 0.606 | 7.652 | 7.826 | 39.79 | 120 |
| Sponza 1 | 3.700 | 0.002 | 0.600 | 7.633 | 7.842 | 59.94 | 0 |
| Sponza 2 | 3.691 | 0.002 | 0.590 | 7.637 | 7.843 | 59.94 | 0 |

| Scene | Lab 68 fps | Lab 69 fps | Lab 68 live MiB | Lab 69 live MiB |
| --- | ---: | ---: | ---: | ---: |
| Hangar RT | 29.85 | 39.79 | 815.01 | 750.98 |
| Sponza | 59.69 | 59.94 | 643.47 | 579.43 |

Each run saved 64.03125 MiB of renderer allocations. Lab 69 live totals add
516.98 MiB for Hangar or 345.43 MiB for Sponza to the same 234 MiB as before.
That 234 MiB includes 38 MiB runtime, 4 MiB presenter, 128 MiB shared targets
and 64 MiB VideoOut. The 42 MiB runtime plus presenter excludes both required
render targets. The non-display integration still reserves 170 MiB. Live totals
exclude process and driver overhead, CPU assets and executable mappings.

Sponza completed all 120 sources by the real flip check on both runs. Hangar
completed none by that check and still had 120 intervals over 25.025 ms per run.
The combined changes raised Hangar throughput by 33.3%. The experiment does
not isolate each change's contribution.

Each run reported six UHD HDR status checks, 120 distinct sampled midpoints,
one seed, zero fallbacks and confirmed releases. First and final real and
midpoint sample signatures matched Lab 68. These samples cannot establish
whole-frame equivalence or sustained stability. Each matching process exit
was followed by the same shell warning 0x80aa001a as Lab 68. The console
returned to idle.
