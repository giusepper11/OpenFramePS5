# Motion search quality on synthetic pairs

This report preserves the original comparison. The subsequent
[confidence experiment](motion-confidence.md) tests two corrections
against the same frozen predictions.

**Keep half search as the reduced baseline.** Refinement lowered pooled
error but failed the protected-region check on occluder target 3. Full
search had the lowest pooled error. These 64×48 CPU results measure image
differences on synthetic inputs only. They establish no console frame time,
game quality or behavior at larger resolutions.

## Reproduce

Run `docker compose run --rm --build dev` from the repository root.
The two motion tests verify the controls, CSV and panels. To save the CSV
on the host, use the following command in a shell with byte redirection.

```sh
docker compose run --rm -T dev ./build/check/sdk/openframe_motion_quality > motion.csv
```

For local images after `pnpm run check` in a single-configuration build,
use a fresh directory. Matching files will be overwritten.

```sh
cmake -E make_directory build/motion/images
./build/check/sdk/openframe_motion_quality --dump build/motion/images > build/motion/report.csv
ctest --test-dir build/check/sdk -R motion_quality -V
```

Open `motion_<scene>_<target>.ppm` with nearest-neighbor magnification.
Each 256×96 panel shows withheld reference, full, half and hierarchical
from left to right. The lower row contains black under the reference,
then raw per-channel absolute differences. Black in an error tile means
an exact pixel. See the [search and sampling rules](quality-lab.md#motion-search-comparison).

Two native runs matched each other and the Linux Docker run for all 50 P6
files and the LF-normalized CSV. SHA-256 for the CSV including final LF is
`97b75865afab39ba14ea6d74c085a01d9db3fd52d087deb0e6f76df7c8d7fcf4`.
For the 50 files, hashing the sorted LF-terminated lines produced by
`sha256sum motion_*.ppm | LC_ALL=C sort` gives
`00fe8e1f5d4df9079823b01610d579d9be2984dc03b76c5c8f6529e892e2c725`.

## Matched results

The runner scored 150 predictions in 363 region rows on 50 pairs.
Cut target 3 produced only a reset. Pair (4,6) matched a fresh start.
Sum SAE and divide by the sum of RGB channel counts within the selected
region. Never add overlapping regions to the full-frame totals.
The first three columns give MAE in channel units (0–255). The last
column gives hierarchical minus half **SAE**. Negative favors refinement.

| Scene or subset | Full | Half | Hierarchical | Δ SAE |
| --- | ---: | ---: | ---: | ---: |
| static | 0.0000 | 0.0000 | 0.0000 | 0 |
| horizontal | 0.0000 | 0.0000 | 0.0000 | 0 |
| vertical | 0.0000 | 0.0000 | 0.0000 | 0 |
| diagonal | 0.2130 | 0.2130 | 0.2130 | 0 |
| hud | 1.0094 | 1.0094 | 1.0094 | 0 |
| cut | 0.0000 | 0.0000 | 0.0000 | 0 |
| split | 0.0000 | 9.6629 | 4.6418 | -138824 |
| occluder | 5.2959 | 6.9395 | 5.8145 | -31102 |
| subpixel | 0.0571 | 0.0571 | 1.3454 | 35620 |
| repeated | 255.0000 | 255.0000 | 255.0000 | 0 |
| low_contrast | 0.2611 | 0.2611 | 0.2611 | 0 |
| noise | 4.2290 | 4.2290 | 4.2290 | 0 |
| lighting | 0.9004 | 0.9004 | 0.9004 | 0 |
| transparency | 2.8289 | 2.8289 | 4.1173 | 35620 |
| crossing | 8.4251 | 8.4251 | 8.4251 | 0 |
| parallax | 9.5341 | 22.8249 | 17.1933 | -155704 |
| cue_loss | 47.3278 | 47.3278 | 47.3278 | 0 |
| All full frames | 20.1049 | 21.5807 | 21.0287 | -254390 |
| Excluding repeated | 5.1116 | 6.6816 | 6.0943 | -254390 |
| All interiors | 20.6741 | 21.8234 | 21.3740 | -151016 |

All full frames cover 460,800 channel samples per method. Absolute sums
were 9,264,338, 9,944,404 and 9,690,014. Global rescues covered 21,860,
47,424 and 45,956 pixels respectively. The repeated pattern alone adds
7,050,240 error units to each method. The observed endpoints are identical
and the withheld columns are inverted. Removing it leaves the ranking intact.

## Regional checks

Suffixes identify target indices. The HUD and its ring are scored
independently. For the occluder, visible_a and visible_b are the two
one-sided background strips. Each strip covers 64 pixels per target.

| Region and target | Full | Half | Hierarchical | Δ SAE |
| --- | ---: | ---: | ---: | ---: |
| hud1 | 0.0000 | 0.0000 | 0.0000 | 0 |
| ring1 | 30.9881 | 30.9881 | 30.9881 | 0 |
| hud3 | 0.0000 | 0.0000 | 0.0000 | 0 |
| ring3 | 28.7024 | 28.7024 | 28.7024 | 0 |
| hud5 | 0.0000 | 0.0000 | 0.0000 | 0 |
| ring5 | 23.3690 | 23.3690 | 23.3690 | 0 |
| upper1 | 0.0000 | 11.4738 | 7.7321 | -12572 |
| lower1 | 0.0000 | 11.7452 | 2.7238 | -30312 |
| upper3 | 0.0000 | 10.8500 | 6.7286 | -13848 |
| lower3 | 0.0000 | 12.0167 | 2.7917 | -30996 |
| upper5 | 0.0000 | 12.0167 | 6.5512 | -18364 |
| lower5 | 0.0000 | 11.2571 | 5.5607 | -19140 |
| foreground1 | 28.6172 | 38.3984 | 28.6172 | -7512 |
| visible_a1 | 20.7500 | 20.7500 | 20.7500 | 0 |
| visible_b1 | 92.2917 | 92.2917 | 92.2917 | 0 |
| foreground3 | 17.1120 | 9.0339 | 17.1120 | 6204 |
| visible_a3 | 52.0833 | 52.0833 | 52.0833 | 0 |
| visible_b3 | 45.9688 | 27.0417 | 45.9688 | 3634 |
| foreground5 | 29.8854 | 39.6667 | 29.8854 | -7512 |
| visible_a5 | 16.0000 | 16.0000 | 16.0000 | 0 |
| visible_b5 | 80.7813 | 80.7813 | 80.7813 | 0 |

## Visual review and decision

Against half search, hierarchical reduced full-frame SAE on nine pairs,
tied on 39 and increased it on two. Rank by signed MAE change, breaking
ties by fixture order and target index.

- **Largest gain.** At parallax 5 the error over the blue rectangle recedes
  but vertical streaks remain around it. SAE falls by 84,900 (9.2122 MAE).
  Split 3 follows with 48,372 fewer units. The full control recovers split
  exactly. Static and the even translation interiors pass for all methods.
- **Largest losses.** Subpixel 1 and transparency 1 each gain 35,620 error
  units (3.8650 MAE). The two lower corners show the same patches.
  At subpixel 1 both bottom corner blocks promote a (−12,8) seed to strong
  confidence, missing the correct (3,−1) shift. Global rescues drop from
  3,068 to 2,942. An injected (2,−2) seed recovers (3,−1) in the focused
  test, so the small search window can recover an odd shift near its seed.
- **Occlusion veto.** At occluder 3 the frame improves by 3,006 SAE but
  the B-only strip at x=14…17, y=16…31 worsens by 3,634. The two blocks
  starting at (16,16) and (16,24) keep (+4,0) but change from strong to
  weak. With no reliable global rescue the reconstruction repeats A there.
  The foreground also worsens. The reticle stays exact, while its ring
  retains visible residuals. At crossing 3, the overlapping colored edges
  show similar residuals across all three methods.

The decision rule requires exact controls, lower pooled SAE and no increase
on any reticle, ring or one-sided strip. The last condition failed.
Investigate confidence near occlusions and small border support before
promoting refinement. Leave Vulkan synthesis pending.

## Separate controls

Outside the corpus, horizontal endpoint shifts of +12 and −12 pixels
yield center 48×32 SAE of 296,888 and 297,692 for full and zero for both
reduced variants. This measures the wider coarse range. On reversed
occluder endpoints (2,0) with increasing times, full-frame SAE against
target 1 is 52,736 / 74,816 / 60,248 in full / half / hierarchical order.
