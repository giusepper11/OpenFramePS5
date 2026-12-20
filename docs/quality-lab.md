# Interpolation quality lab

`openframe_quality_lab` compares three baseline methods and optional local, adaptive, half-pixel and [hybrid](phase-5.md) CPU references against withheld synthetic frames. The C99 tool runs on the host. Its results describe RGB8 reconstruction on these fixtures only.

## Fixtures and timing

Protocol 1 generates six scenes with seven 64×48 RGB8 frames each, indexed 0 through 6. Frame pixels derive from the absolute index, so generation has no accumulated motion or timestamp drift. Coordinates start at the top left and positive y points down. Frame `i` has timestamp `floor(i × 1,000,000 / 60)` microseconds.

The `static`, `horizontal`, `vertical`, and `diagonal` scenes translate a deterministic texture by (0,0), (2,0), (0,2), and (2,2) pixels per 60 Hz step. The `hud` scene adds a white reticle to horizontal motion and scores its 44 unique pixels separately. The `cut` scene inverts every channel starting at index 3. Methods receive only successive even endpoint images and timing. Odd frames are withheld until scoring. At a cut, the pair spanning the transition is reset and skipped.

The rounded timestamps for frames 2 and 4 are 33333 and 66666 microseconds. Their planner candidate is 49999 microseconds, while the withheld frame 3 timestamp is 50000 microseconds. Scoring pairs by frame index preserves the intended target despite this one microsecond difference.

## Build and run

Run the following commands from the repository root with a single-configuration generator.

```sh
cmake -S . -B build/quality -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/quality --config Release
./build/quality/openframe_quality_lab
```

With a multi-configuration generator, the executable is under `build/quality/Release`. For example, with Visual Studio run `.\build\quality\Release\openframe_quality_lab.exe`.

After the default container check has built the tool, run it in the container.

```sh
docker compose run --rm -T dev ./build/check/sdk/openframe_quality_lab
```

To export images, use an existing writable directory. This example writes under the container's existing `/work/build` area.

```sh
docker compose run --rm -T dev sh -ec 'mkdir -p build/quality-images && ./build/check/sdk/openframe_quality_lab --dump build/quality-images'
```

Compose keeps build output in its `linux-build` volume. For host-side viewing, export from the native build into a dedicated directory. Existing images with matching names will be overwritten.

```sh
cmake -E make_directory build/quality/images
./build/quality/openframe_quality_lab --dump build/quality/images > build/quality/report.csv
```

## Reports and visual checks

Standard output is deterministic CSV with integer pixel metrics. The default protocol 1 run scores 17 eligible pairs and 51 predictions, with one skipped reset pair and 112 data rows total. Each prediction is compared directly with the withheld frame, without alignment. Each prediction has a full-frame score and an interior score excluding a four-pixel border. The HUD scene also has a separate reticle score. Discard partial results on failure.

`samples` counts RGB channels. `sae` is the sum of absolute channel differences, `sse` the sum of squared differences, and `max_abs` the largest absolute channel difference. Lower error sums and maxima indicate closer channel values. For optional summary metrics, calculate MAE as `sae / samples` and PSNR as `10 log10(255² × samples / sse)` dB. Zero SSE gives positive infinity. Keep regions separate because they can overlap.

The baselines are previous-frame repetition, a per-channel endpoint mean rounded down, and bounded global motion compensation. Motion searches integer half-displacements from −4 to +4 pixels on each axis over the fixed interior `[4,60) × [4,44)`. Equal costs prefer shortest displacement, then ascending y and x. It applies the winning sample mean across the frame with edge clamping. This small global search is a control, not a general motion estimator. The withheld answer, masks, and known fixture motion are unavailable to prediction methods.

Use `--dump DIR` to write binary P6 PPM images into an existing directory. Names follow `<scene>_<target>_<role>.ppm`, with roles `a`, `b`, `reference`, `repeat`, `blend`, `motion`, `repeat_error`, `blend_error`, and `motion_error`. Compare each prediction with its reference at identical scale. Inspect translated scene edges across the full frame and interior boundary, then inspect the HUD and its error image for overlay damage. These synthetic host results support repeatable comparisons only. They are not PS5 hardware measurements or evidence of perceptual quality on game captures.

## Protocol 1 observations

GCC 12.2 on Linux and Clang 23.1.7 on Windows produced identical CSV after newline normalization and byte-identical PPM files. Each full-frame result pools the sums and sample counts of 17 targets, including the static scene and both valid pairs in the cut scene. HUD results pool only the 44 reticle pixels at three targets.

| Method | Full-frame MAE | Full-frame PSNR (dB) | Reticle MAE | Reticle peak error |
| --- | ---: | ---: | ---: | ---: |
| Repeat | 30.6793 | 12.1963 | 0 | 0 |
| Blend | 18.3603 | 14.4199 | 0 | 0 |
| Global motion | 1.0722 | 29.1928 | 62.7121 | 254 |

In `diagonal_3_motion_error.ppm` the interior is black. The remaining errors lie along the edges where sampling clamps. In `hud_3_motion.ppm` the vertical stroke splits because the global shift moves the fixed overlay with the background. Inspect `hud_3_motion_error.ppm` to see damage both on and beside the reticle. The simpler methods preserve those 44 pixels but incur larger errors across the moving texture. This motivated the stationary candidate in protocol 2.

Global motion changes 28 of 44 reticle pixels and 48 of 112 neighboring pixels at each of targets 1, 3 and 5. The neighborhood is the square dilation by two pixels minus the reticle itself. Its absolute RGB error sums are 10412, 9644 and 7852 respectively. All 48 damaged neighbors have different endpoint colors, so copying stationary pixels alone leaves that damage in place.

## Protocol 2 fixtures

Protocol 2 keeps the first six scenes and adds two. The scorer uses the same reference index for all methods. Region coordinates are zero-based and half-open. Only the scorer knows the masks.

- **Split.** The texture moves two pixels right per reference step in rows [0,24) and two left in rows [24,48). The upper and lower interior regions each contain 1120 pixels.
- **Occluder.** The background moves two pixels left per step. A 16×16 opaque rectangle with inverted texture moves two pixels right. At index i its left edge is L = 12 + 2i. At target 3 the foreground covers x in [18,34) and y in [16,32). In those rows the background at x in [34,38) is visible only in A and that at [14,18) only in B. Each strip contains 64 pixels. For a midpoint background pixel at x, check foreground coverage at x+2 in A and x−2 in B.

The HUD report adds the 112-pixel ring. The split and occluder reports add their respective regions. Count every predicted pixel in the full frame, including fallback pixels. Region scores overlap the full-frame score and must be analyzed separately.

## Run the local reference

Use `--protocol 2` to add the local method. Omitting the option or selecting
`--protocol 1` reproduces the original CSV and PPM files. From a native
single-configuration build, run these commands.

```sh
cmake -E make_directory build/phase2/images
./build/quality/openframe_quality_lab --protocol 2 --dump build/phase2/images > build/phase2/report.csv
```

After the default Docker check, the following command writes images to
the Linux build volume and CSV to standard output.

```sh
docker compose run --rm -T dev sh -ec 'mkdir -p build/phase2-images && ./build/check/sdk/openframe_quality_lab --protocol 2 --dump build/phase2-images'
```

Expect 23 scored pairs, 92 predictions, 268 score rows and one unscored
reset. The 276 images use the `v2_` prefix. Each scored pair adds a
`local` prediction, a `local_error` absolute difference image and a
`local_decision` map to the original nine roles.

### Interpreting the decisions

For each 8×8 block the reference searches integer half-shifts within four
pixels of the midpoint. It tests A(p−d) against B(p+d) on the interior.
Rank shifts by exact RGB match count, then minimum absolute error, squared
length, vertical offset and horizontal offset. At least half the tested
pixels must match. Each output pixel considers its block first, then
neighbors in row-major order. A stationary pixel cannot supply moving
content. A two-sided match takes precedence over a single usable sample.

| Map color | Count column | Output |
| --- | --- | --- |
| White | `stationary` | The two unwarped colors agree |
| Green | `matched` | Both warped samples agree |
| Red | `a_only` | Only the warped A sample is usable |
| Blue | `b_only` | Only the warped B sample is usable |
| Magenta | `fallback` | No supported match, so repeat A at the original location |

These five counts appear on the local full-frame row and sum to 3072.
They describe the sampler's choices. The independent `visible_a` and
`visible_b` masks measure true visibility for the synthetic background.

Two additional C controls demonstrate failure modes outside the report.
Alternating black and white columns moving one pixel per step produce
identical endpoints and an inverted midpoint. All 3072 pixels are
classified stationary, with no fallback, yet every channel is wrong.
For a ten-pixel horizontal translation between inputs, the required
half-shift exceeds the search bound. All 3072 pixels fall back to A.
Neither decision frequency nor exact matching establishes confidence on
noisy, fractional or real-world motion.

## Protocol 2 observations

The synthetic Linux Docker run with GCC 12.2 and the native Windows run
with Clang 23.1.7 produced identical LF-normalized CSV and matching SHA-256
hashes across all 276 PPMs. The protocol 1 CSV and 153-image manifest
retained their original hashes. No GPU or console was tested.

Pool SAE, SSE and channel counts across `full` rows for each method before
computing MAE and PSNR. The six original scenes contribute 17 targets.
Adding split and occluder brings the total to 23. Both sets exclude the
marked cut at target 3.

| Method | Original six MAE | Original six PSNR (dB) | All eight MAE | All eight PSNR (dB) |
| --- | ---: | ---: | ---: | ---: |
| Repeat | 30.6793 | 12.1963 | 30.3411 | 12.2331 |
| Blend | 18.3603 | 14.4199 | 18.0189 | 14.5289 |
| Global motion | 1.0722 | 29.1928 | 3.8663 | 21.9221 |
| Local motion | 0.0376 | 40.8214 | 0.3067 | 31.6166 |

| Region MAE over three targets | Repeat | Blend | Global | Local |
| --- | ---: | ---: | ---: | ---: |
| HUD reticle | 0 | 0 | 62.7121 | 0 |
| HUD ring | 25.2262 | 17.2698 | 27.6865 | 0 |
| Split full frame | 28.6753 | 16.2778 | 16.2478 | 0 |
| Occluder full frame | 30.0900 | 17.8251 | 7.3178 | 2.1380 |
| Background visible only in A | 29.6111 | 32.4132 | 49.2431 | 29.6111 |
| Background visible only in B | 73.0139 | 39.9965 | 47.9861 | 73.0139 |

Inspect the following exports at the same integer zoom. Black in an
error image means exact agreement.

- In `v2_hud_3_local_decision.ppm` the stationary reticle is white.
  Red and blue samples beside it recover the moving background. Both
  the reticle and the ring are exact on all three targets.
- In `v2_split_3_local_decision.ppm` the single-source colors swap sides
  at row 24. The local error map is black in both halves.
- In `v2_diagonal_3_local_decision.ppm` the two opposite magenta corners
  contain eight pixels per target with no usable sample.
- In `v2_occluder_3_local_error.ppm` the foreground is exact. The two
  error strips coincide with 128 magenta fallback pixels in each decision
  map. Copying A fares particularly poorly in the strip visible only in B.
  The lower full-frame error hides this regression relative to global
  motion and blend.

The three occluder targets account for 384 of the 408 local pixel errors.
The remaining 24 are diagonal corners. These fixtures favor integer motion
and exact RGB comparisons. Protocol 3 isolates visibility selection
on the two strips while keeping the existing controls fixed.

## Protocol 3 adaptive visibility

The adaptive predictor runs the local method with an extra 3072-byte
array, one byte per coordinate. Two bits identify samples claimed in
A and B. An exact moving match at position p and midpoint shift d
claims A(p-d) and B(p+d). Freeze the claims before revisiting fallback
pixels. All other local decisions and colors stay intact.

For a fallback pixel, count supported shifts in the surrounding 5 by 5
block window, clipped at the image edges. Require at least two votes and
more than half of all supported votes for one shift. Project that shift
into both endpoints. If both coordinates are valid and exactly one sample
is claimed, use the free sample. Otherwise repeat unwarped A and retain
the magenta fallback label. The method receives no visibility masks.

This rule assumes the dominant motion describes the hidden background.
A large foreground can dominate the vote. Repeated texture can create
false matches and noise can remove exact matches. One available color
alone does not prove visibility. A control with a single changed channel
and two unclaimed samples keeps fallback despite strong motion support.
The black-to-white control retains all 3072 fallbacks.

### Run the paired comparison

After the Docker check, run the following from the repository root.
The PPM files stay in the Linux build volume.

```sh
docker compose run --rm -T dev sh -ec 'mkdir -p build/phase3-images && ./build/check/sdk/openframe_quality_lab --protocol 3 --dump build/phase3-images'
```

For local viewing after the native build described above, run

```sh
cmake -E make_directory build/phase3/images
./build/quality/openframe_quality_lab --protocol 3 --dump build/phase3/images > build/phase3/report.csv
```

The 23 pairs and all region definitions are identical to protocol 2.
Each pair adds `adaptive`, `adaptive_error` and `adaptive_decision`
to the twelve prior image roles, all under the `v3_` prefix. The two
decision maps use the same five colors. Both methods report their own
counts on full-frame rows. Expect 115 predictions, 345 PPMs, 335 scored
CSV rows and one unscored reset at cut target 3.

### Protocol 3 observations

These measurements pool full-frame errors over 211968 RGB channel
samples per method. A changed pixel differs in at least one channel.

| Method | MAE | PSNR (dB) | Changed pixels | Fallback pixels |
| --- | ---: | ---: | ---: | ---: |
| Local | 0.3067 | 31.6166 | 408 | 408 |
| Adaptive | 0.0278 | 42.1342 | 24 | 24 |

| Occluder region over three targets | Local MAE | Adaptive MAE |
| --- | ---: | ---: |
| Full frame | 2.1380 | 0 |
| Foreground | 0 | 0 |
| Background visible only in A | 29.6111 | 0 |
| Background visible only in B | 73.0139 | 0 |

Compare the two decision maps for `v3_occluder_3`. The left magenta
strip becomes blue where B reveals the background. The right becomes
red where A still shows the background before occlusion. Each strip
contains 64 pixels. The adaptive error image is black on all three
targets. Reversing the endpoints with increasing times swaps the labels
while preserving colors. The C tests also exercise vertical motion by
transposing the middle pair outside the reported set.

All seven other scenes retain the local predictions. In particular,
`v3_diagonal_3_adaptive_decision.ppm` still shows two magenta corners.
Eight unavailable pixels per diagonal target account for all 24 residual
errors. Equality of error and fallback counts is specific to these inputs.

GCC 12.2 in Linux Docker and native Clang 23.1.7 on Windows produced
identical newline-normalized CSV and matching SHA-256 digests for all
345 PPMs. All 276 shared images matched the prior protocol 2 run.
These are synthetic host measurements only.

## Protocol 4 motion confidence

This run keeps the eight protocol 3 scenes and adds [eight stress
scenes](stress-scenes.md). All six methods receive the same 47 pairs.
The protocol 3 adaptive method also runs on each new scene so that
the comparison uses identical inputs.

The sixth method, `robust`, starts from the adaptive prediction. In each
8 by 8 block it searches integer endpoint displacements D from -8 to 8
on both axes. Over the block inside the four-pixel margin, compare
A(p-floor(D/2)) and B(p+ceil(D/2)) by RGB sum of absolute differences.
The best and second-best costs determine a motion label. Thresholds use
channel means with no integer truncation.

| Confidence | Map color | Rule in evaluation order |
| --- | --- | --- |
| Ambiguous | Purple | Runner-up cost minus best cost below 2 per channel, including ties |
| Strong | Green | Best cost at most 6 per channel after the ambiguity check |
| Weak | Orange | Remaining blocks |

Confidence measures block agreement. It cannot guarantee that a pixel is
visible or that a stationary prediction is correct. Keep every supported
adaptive choice. Revisit only fallback pixels.

- For strong motion, sample A(p-D/2) and B(p+D/2) bilinearly, rounding
  each channel to nearest with ties up. If either sample lies outside,
  retain unwarped A (magenta). Otherwise average the sampled colors down
  (cyan) when their mean absolute channel difference is at most 12.
- For larger differences, weak motion or ambiguity, average unwarped A
  and B down (yellow). All choices contribute to the scores.

### Reproduce the comparison

After the Docker check, export to the Linux build volume with

```sh
docker compose run --rm -T dev sh -ec 'mkdir -p build/phase4-images && ./build/check/sdk/openframe_quality_lab --protocol 4 --dump build/phase4-images'
```

After the native build above, export to the host with

```sh
cmake -E make_directory build/phase4/images
./build/quality/openframe_quality_lab --protocol 4 --dump build/phase4/images > build/phase4/report.csv
```

Expect 282 predictions, 690 scored rows and one cut reset. Each pair
has 19 PPMs under the `v4_` prefix. New roles are `robust`,
`robust_error`, `robust_decision` and `robust_confidence`. Only full
robust rows populate the five appended columns. The first two extend the
decision counts with resampling and blending. The last three count strong,
weak and ambiguous pixels independently. Each set totals 3072 pixels.

### Protocol 4 observations

Pool the full-frame sums over channel counts before computing metrics.
The original group has 23 pairs. The stress group has 24. The last two
columns include all 47 pairs, including the repeated pattern.

| Method | Original MAE | Stress MAE | Combined MAE | Combined PSNR (dB) |
| --- | ---: | ---: | ---: | ---: |
| Repeat | 30.3411 | 55.8320 | 43.3577 | 9.5324 |
| Blend | 18.0189 | 44.2563 | 31.4167 | 10.5179 |
| Global motion | 3.8663 | 36.4822 | 20.5212 | 11.6184 |
| Local | 0.3067 | 53.5712 | 27.5056 | 10.9530 |
| Adaptive | 0.0278 | 53.2496 | 27.2049 | 10.9902 |
| Robust | 0.0278 | 38.0250 | 19.4306 | 11.6821 |

| Stress scene MAE | Global motion | Adaptive | Robust |
| --- | ---: | ---: | ---: |
| Subpixel | 3.5000 | 40.9256 | 4.4395 |
| Repeated | 255.0000 | 255.0000 | 255.0000 |
| Low contrast | 0.8970 | 1.3054 | 0.8328 |
| Noise | 7.5549 | 41.2037 | 8.3939 |
| Lighting | 4.2762 | 40.6808 | 18.1654 |
| Transparency | 5.5655 | 38.9460 | 9.7439 |
| Crossing | 7.1578 | 5.0119 | 5.0119 |
| Parallax | 7.9062 | 2.9234 | 2.6124 |

Inspect `v4_subpixel_3_robust_error.ppm`. All 2760 pixels with two
valid footprints are exact per target. The remaining 312 border pixels
repeat A. Global motion has lower full-frame MAE on this scene despite
its nonzero interior error. In `v4_transparency_3_robust_decision.ppm`,
yellow blocks around the moving disk mark blending. The lighting change
also triggers extensive blending. Global motion has lower MAE on the
stress group overall.

All methods fail on the alternating columns. The even endpoints are
indistinguishable from a stationary pattern. The robust confidence map
is purple everywhere and the decision map is white. This one scene
contributes 7050240 of the robust stress group's 8410516 absolute error
units. The crossing scene also shows that keeping supported choices
can preserve errors. None of these controls measure game or GPU performance.

Linux Docker GCC 12.2 and Windows Clang 23.1.7 produced the same normalized
CSV and SHA-256 hashes for all 893 images. All 345 shared images matched
the prior protocol 3 run.

## Motion search comparison

The [paired visual report](motion-quality.md) uses the same protocol 5
endpoints without changing the numbered protocols. All displacements run
from A to B in original pixel units. Full search tests ±8 pixels per axis.
Half averages each aligned 2×2 footprint with integer rounding, searches
±8 coarse pixels and doubles the result to even shifts within ±16.
Each coarse block seeds four 8×8 output blocks. Hierarchical tests the nine
neighbors including the seed, reaching ±17. Each block uses common valid
support over its candidates. Empty support provides no local estimate.

Preserve equal colors. Otherwise use a strong block shift or the same
reliable exposure-compensated full-size global estimate across all methods.
This control isolates local motion and differs from the workload model's
scaled global search. Average valid bilateral samples rounding down, use
one available endpoint with half-exposure correction for global recovery,
or repeat A without support. Global rescues overlap the sampling counts.
The experiment uses no history, visibility claims or patch rechecks.
