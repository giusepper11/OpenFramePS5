# Surface Lab 15 — Midpoint quality

This opt-in experiment compares the three [Lab 14](surface14.md) flow
scales against real midpoint renders. It uses the same 1080p SDR Hangar
scene, ray-traced shadows and reflections, two Vulkan devices, internal
3840×2160 graph and X2 output. Extra rendering and CPU readback make
these runs unsuitable for throughput or latency comparisons.

## Reproduction

Use the [Lab 14 prerequisites](surface14.md#reproduction) with the
verified private kit. Set only surface 15. Use a fresh output directory.
Keep the graph, packages, generated headers and raw logs private.

```sh
bash games/present/check.sh
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench15
python3 -B games/present/test_analyze_lab9.py
OF_SURFACE15=1 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab15 < viewer.log > lab15.csv
```

The standalone C and parser tests use synthetic inputs. The short
lavapipe check exercises the reference path, tiled readback, graph
switches and replay. On an idle console verify a backup and read back
the installation before launch. Capture the automatic run without
pad input. Circle aborts. Confirm exit before restoring and verifying
the original image.

## Sampling

Each scale runs 120 pairs at each of two synthetic rates, including
the first pair after reset. Source IDs advance by two animation ticks
or eight ticks. Camera time in seconds is (tick modulo 480) / 60.
The second sequence
advances four times as far per input. These sequences cover different
portions of the animation. Compare profiles within each sequence.

For endpoints A and B, the producer first renders the exact middle
tick twice into the free B slot, once with shadows only and once with
both effects. It samples the renders after their fences, then overwrites
the slot with the actual B render before publication. Only A and B
reach LSFG. The consumer reads the tiled midpoint before the HUD,
checks its 48-point signature against the GPU and scores 8,040 sites
at 16-pixel spacing starting at (8,12). The grid is fixed across frames.
Each phase has 964,800 sample sites. Adjacent pixels to the right are
used for edge comparisons. The parser checks reference signatures,
mask counts and blend errors across scales.

## Reading the metrics

* RGB MAE is the mean absolute error per 8-bit channel against the
  midpoint with both effects. Blend uses the floor of the endpoint
  average in the same encoded space. PSNR uses pooled RGB squared
  error and a peak of 255. Large errors have per-site MAE of at least 32.
* Luma uses integer weights (77 R + 150 G + 29 B + 128) divided by
  256 and rounded down. The echo proxy selects sites with endpoint
  luma separation of at least 32. It counts generated values within
  6 of either endpoint and at least 24 away from the reference.
  This flags possible trails without identifying duplicated objects.
* Edges have absolute horizontal reference luma differences of at
  least 16. Loss counts generated differences below half that magnitude.
  Gradient MAE compares signed differences.
* Reflection sites change by at least 8 luma levels when reflections
  are disabled at the middle tick. Reflection MAE uses RGB on those
  sites. Variation measures absolute changes in signed luma error
  between consecutive midpoints where both masks are active at the
  same screen position. It does not track surfaces through motion.

Lower is better except for PSNR. These sampled diagnostics cannot
establish perceived quality, count ghosts or describe unsampled areas.

## PS5 Slim 13.60

The [phase CSV](ps5-v15-hangar.csv) contains raw sums and derived
metrics for 720 midpoints and 5,788,800 sampled sites. The step is
the number of animation ticks between source frames. Echo and loss
percentages use their respective masks as denominators.

| Flow | Step | MAE | Blend MAE | PSNR dB | Large % | Echo % | Loss % | Reflection MAE | Variation |
|---|---|---|---|---|---|---|---|---|---|
| 50 | 2 | 2.9113 | 4.3098 | 29.5028 | 1.5551 | 0.9517 | 65.9149 | 3.0203 | 3.1987 |
| 50 | 8 | 3.5664 | 10.6712 | 27.4561 | 2.2331 | 1.0597 | 68.5716 | 3.5277 | 4.4866 |
| 33 | 2 | 3.2229 | 4.3098 | 28.8569 | 1.8609 | 0.9577 | 71.7357 | 3.3349 | 3.5529 |
| 33 | 8 | 3.7956 | 10.6712 | 27.1243 | 2.4724 | 1.0926 | 71.6716 | 3.7626 | 4.7703 |
| 25 | 2 | 3.5382 | 4.3098 | 28.2384 | 2.1581 | 1.0786 | 76.0965 | 3.6435 | 3.8833 |
| 25 | 8 | 4.0737 | 10.6712 | 26.6722 | 2.7159 | 1.2716 | 74.4501 | 4.0404 | 5.0969 |

Flow 50 had the lowest RGB, edge and reflection errors in both
sequences. It reduced MAE relative to blending by 32.5% at step 2
and 66.6% at step 8. Even at Flow 50, about two thirds of the sampled
high-contrast horizontal edges lost over half their reference contrast.
This percentage applies only to the selected edges, not the full image.
The echo rates of Flow 50 and 33 were close. One deterministic trajectory
per speed cannot resolve the perceptual significance of that difference.

Keep Flow 50 as the quality reference and consider Flow 33 when memory
or GPU time is constrained. At step 8, Flow 33 increased RGB MAE by
6.4% relative to 50. [Lab 14](surface14.md) measured 1.120 ms less
MID p95 at the normal 7.5 ms offset. Moving from 33 to 25 saved only
another 0.067 ms in that test and increased error on both sequences.
No default was changed.

The reference hashes, mask counts and blend totals matched across
all three scales within each speed. CPU readback matched the GPU
probe on every midpoint. Every sampled REAL transition changed and
every MID passed the distinctness check. Under the additional reference
workload, 720 of 1,440 timed intervals were late. There were no holds,
blocked slots or timestamp fallbacks. The three slots confirmed 482
flips each including seeds, 1,445 retirements and a final blank.
Normal exit and restoration of the original Hangar by SHA-256 were
verified.
