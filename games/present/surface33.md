# Surface Lab 33 — X2 visual quality on captured gameplay

This experiment reuses the two [Lab 32](surface32.md) SDR files byte for
byte. The presenter uses the same LSFG 4.0 Flow 33 graph, UHD preparation
and 1080p output. All measurements precede the OpenFrame diagnostic HUD.
The recorded game HUD and console notifications remain in the input.
No live RAGE rendering or controller latency is measured.

## Two different questions

1. **Does the midpoint disturb nearly stationary pixels?** Phases 0 and
   1 use all 61 images of each clip in order. There is no independent
   reference at the intervening time. Where the mean absolute RGB change
   between endpoints is at most 3 levels, measure deviation from their
   channel-wise floor average. A low value alone does not prove accuracy.
2. **Can X2 reconstruct a known image?** Phases 2 and 3 supply frames
   0, 2, …, 60 and retain frames 1, 3, …, 59 exclusively for scoring.
   The presenter still requests about 30 inputs per second, so these
   phases play twice as fast and span twice the original motion per
   pair. Compare the generated midpoint and a simple floor average
   against the same withheld decoded frame. Compression, source cadence
   and occlusion all affect this stress test. Its error is not an
   estimate of normal-speed 60 Hz ground truth.

The CPU reads the tiled midpoint after the GPU fence, checks a 48-point
signature against the GPU and samples every eighth pixel from (4, 4).
The 240 × 135 grid gives 32,400 observations per midpoint before masking.
The full-reference pass reports the entire grid and two overlapping
subsets. Motion selects endpoint RGB differences averaging at least 32
levels. Edges select reference pixels differing by at least 32 on average
from the right or lower neighbor. Neither selection identifies objects
or measures ghosting directly.

The garage clip also has fixed screen-space rectangles for the status
bars (x 32–239, y 32–87) and minimap (x 32–335, y 880–1055). They include
some background and transparency. They are specific to these captures.
The outdoor clip has no comparable minimap. A trophy notification is
part of that recording.

Errors are mean absolute differences across the three 8-bit color
channels. A large error exceeds 24 levels on average at a sample.
The region counts overlap. The midpoint work timer ends before CPU
scoring, while the display interval includes it.

## PS5 Slim results

The [measured regions](ps5-v33-quality.csv) cover one run. Both regular
phases reached 59.445 flips/s. The final real and generated signatures
matched Lab 32 for each clip. On stable samples, mean deviation was
3.12 levels outdoors and 1.59 in the garage. In the garage map rectangle,
0.107% of stable samples deviated by more than 24 levels.

For the stress test, lower mean absolute error is better. Each whole
grid row covers 972,000 samples across 30 withheld images.

| Region | LSFG | Average | Change in error |
| --- | ---: | ---: | ---: |
| Outdoor, whole grid | 12.30 | 18.71 | −34.3% |
| Garage, whole grid | 5.78 | 12.91 | −55.2% |
| Outdoor edges | 48.94 | 50.25 | −2.6% |
| Garage edges | 23.37 | 24.74 | −5.6% |
| Garage status bars | 9.34 | 9.13 | +2.3% |
| Garage minimap | 7.84 | 7.14 | +9.7% |

The largest remaining errors were at outdoor edges. On high-change
samples, LSFG reduced the share of large errors from 72.15% to 34.81%
outdoors and from 50.16% to 14.28% in the garage. The minimap showed
the opposite pattern, with 7.56% large errors versus 6.68% for averaging
across the full rectangle. The bars had slightly higher mean error but
fewer large errors. A separate host preview of the first garage holdout
showed a bright reflection crossing the bottom map border. This single
crop does not measure artifact frequency on the console.

All 180 midpoints were confirmed without fallback. Each phase had one
two-refresh interval. The two short stress phases reached 58.958 and
58.957 flips/s. The display was blanked, the process exited and the
restored Hangar image matched the original SHA-256. A useful follow-up
is to compare HUD protection against the unmodified graph using the
same regions and check for regressions outside them.

## Reproduction

Use the private [Lab 32 input files and prerequisites](surface32.md#reproduction).
Set `OF_REPLAY_DIR` to the same absolute directory. The optional
`OF_PREVIEW_DIR` must be an existing private directory with no prior
`mid0.bgra` or `mid1.bgra`. It receives the host's first reconstructed
frame of each holdout phase. Compare each with decoded frame 1 at byte
offset 8,294,400 in the corresponding clip. Keep media and packages local.

```sh
bash games/present/check.sh
python3 -B games/present/test_analyze_lab9.py
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench33
OF_SURFACE33=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab33 < viewer.log > lab33.csv
```

For the optional Hangar slot, verify idle state, backup and installation
by readback. Confirm process exit before restoring and checking the
original SHA-256. The host smoke test exercises selected pairs. Only
the console run covers all four phases.
