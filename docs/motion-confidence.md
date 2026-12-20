# Hierarchical confidence on synthetic pairs

## Reproduce the comparison

From the repository root run `docker compose run --rm --build dev`.
For isolated policies and threshold controls, run
`docker compose run --rm -T dev ctest --test-dir build/check/sdk -R motion_confidence_controls -V`.
For a native single-configuration build after `pnpm run check`, use a fresh
directory. Existing files with the same names will be overwritten.

```sh
cmake -E make_directory build/confidence/images
./build/check/sdk/openframe_motion_quality --confidence --dump build/confidence/images > build/confidence/scores.csv
ctest --test-dir build/check/sdk -R motion_ -V
```

The optional `--dump` writes 50 P6 panels named
`confidence_<scene>_<target>.ppm`. Enlarge with nearest-neighbor sampling.
Read left to right as withheld reference, half, original hierarchical and
corrected hierarchical. Below each prediction is its raw RGB absolute
error. Black means exact. The reference has a blank tile underneath.
Omitting `--confidence` retains the [original comparison](motion-quality.md).

## Fixed rule

Count the positions valid for all nine refinement shifts in an 8×8 block
before multiplying by three channels. Use the preselected minimum of 16.
Empty support cannot establish strong motion. Below 16, reject a strong
refinement if its coarse seed was weak or ambiguous. Use the existing
global rescue or repeat A if unsupported.

With at least 16 positions, inherit strong coarse confidence only when
the same shift uniquely wins refinement with weak confidence and a
runner-up gap of at least two per channel sample. A tie or different
winner cannot inherit. Preserve the raw costs, displacement, sampling
and full-size global estimate. No fixture identity, reference pixels,
scoring masks or previous predictions enter the policy.

The corrected full-frame rows partition 48 blocks into rejected,
inherited and unchanged. The five sampling decisions partition 3072
pixels. Global rescues overlap those decisions.

## Paired results

**Advance corrected confidence to larger host experiments.** Both known
failures meet the original limits. Each protected region matches half
search. The one full-frame loss against the original hierarchical method
is parallax 5. Keep it as a regression control. These are synthetic CPU
results at 64×48. No performance or game quality on PS5 was measured.

The report has 150 predictions on 50 pairs, 363 scored rows and one
unscored reset (cut target 3). Tables show **SAE / MAE** per method.
Sum absolute RGB errors over the selected region and divide by its
channel samples. Do not pool overlapping regions. Negative deltas favor
the correction.

| Sample | Half | Original | Corrected | Δ SAE vs original |
| --- | ---: | ---: | ---: | ---: |
| All frames | 9944404 / 21.5807 | 9690014 / 21.0287 | 9608226 / 20.8512 | -81788 |
| Without repeated | 2894164 / 6.6816 | 2639774 / 6.0943 | 2557986 / 5.9055 | -81788 |
| Interior | 7332673 / 21.8234 | 7181657 / 21.3740 | 7135481 / 21.2366 | -46176 |
| occluder 3 | 48858 / 5.3014 | 45852 / 4.9753 | 36014 / 3.9078 | -9838 |
| subpixel 1 | 384 / 0.0417 | 36004 / 3.9067 | 384 / 0.0417 | -35620 |
| transparency 1 | 26128 / 2.8351 | 61748 / 6.7001 | 26128 / 2.8351 | -35620 |
| parallax 1 | 172810 / 18.7511 | 140716 / 15.2687 | 131700 / 14.2904 | -9016 |
| parallax 5 | 229282 / 24.8787 | 144382 / 15.6664 | 152688 / 16.5677 | 8306 |

Four pairs improved, 45 tied and one worsened relative to original
hierarchical search. All changed full-frame scores appear above.
Repeated texture alone contributes 7,050,240 SAE to every method.
The corrected method reduces pooled SAE by 81,788 versus original and
336,178 versus half. Global recovery covers 47,424 / 45,956 / 46,208
pixels in table order.

### Protected regions and foreground

Numbers identify target indices. Reticle, ring and each one-sided strip
are checked independently against half search. Foreground is reported
separately. The control test injects one regional loss into an otherwise
improved result and verifies that it blocks advancement.

| Sample | Half | Original | Corrected | Δ SAE vs original |
| --- | ---: | ---: | ---: | ---: |
| hud1 | 0 / 0.0000 | 0 / 0.0000 | 0 / 0.0000 | 0 |
| ring1 | 10412 / 30.9881 | 10412 / 30.9881 | 10412 / 30.9881 | 0 |
| hud3 | 0 / 0.0000 | 0 / 0.0000 | 0 / 0.0000 | 0 |
| ring3 | 9644 / 28.7024 | 9644 / 28.7024 | 9644 / 28.7024 | 0 |
| hud5 | 0 / 0.0000 | 0 / 0.0000 | 0 / 0.0000 | 0 |
| ring5 | 7852 / 23.3690 | 7852 / 23.3690 | 7852 / 23.3690 | 0 |
| foreground1 | 29490 / 38.3984 | 21978 / 28.6172 | 21978 / 28.6172 | 0 |
| visible_a1 | 3984 / 20.7500 | 3984 / 20.7500 | 3984 / 20.7500 | 0 |
| visible_b1 | 17720 / 92.2917 | 17720 / 92.2917 | 17720 / 92.2917 | 0 |
| foreground3 | 6938 / 9.0339 | 13142 / 17.1120 | 6938 / 9.0339 | -6204 |
| visible_a3 | 10000 / 52.0833 | 10000 / 52.0833 | 10000 / 52.0833 | 0 |
| visible_b3 | 5192 / 27.0417 | 8826 / 45.9688 | 5192 / 27.0417 | -3634 |
| foreground5 | 30464 / 39.6667 | 22952 / 29.8854 | 22952 / 29.8854 | 0 |
| visible_a5 | 3072 / 16.0000 | 3072 / 16.0000 | 3072 / 16.0000 | 0 |
| visible_b5 | 15510 / 80.7813 | 15510 / 80.7813 | 15510 / 80.7813 | 0 |

### Isolated corrections and threshold sensitivity

| Policy | Minimum | SAE | SAE without repeated | Rejected | Inherited | Protected losses vs half |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Neither | 16 | 9690014 | 2639774 | 0 | 0 | 1 |
| Sparse veto | 16 | 9618774 | 2568534 | 13 | 0 | 1 |
| Inherit | 16 | 9679466 | 2629226 | 0 | 11 | 0 |
| Both | 16 | 9608226 | 2557986 | 13 | 11 | 0 |
| Both | 8 | 9608226 | 2557986 | 5 | 11 | 0 |
| Both | 32 | 9608226 | 2557986 | 28 | 11 | 0 |

At 16, 2,376 of 2,400 blocks kept their original confidence. The other
two thresholds change rejection counts without improving pooled error.
Keep 16 for replication. This corpus cannot establish an optimum.

### Visual inspection

- **Subpixel and transparency 1.** In both lower corners the incorrect
  (−12,8) shift has only six common positions on the left and three on
  the right. Rejecting both promotions removes the colored corner patches.
  Subpixel global rescues rise from 2,942 to 3,068. The transparent disk
  retains its own residual. Each target saves 35,620 SAE.
- **Occluder 3.** The blocks starting at (16,16) and (16,24) keep (+4,0)
  through inheritance. The B-only strip at x=14…17, y=16…31 saves 3,634
  SAE and the foreground saves 6,204. Residual errors remain at the edge.
- **Parallax.** Five inherited blocks help target 1. At target 5 four
  inherited blocks in the rightmost column add 8,306 SAE. The corrected
  result still beats half on that pair. Inspect color bleeding along the
  moving rectangle before generalizing the rule.
- **Split and crossing.** Split keeps the original improvement over half
  (138,824 SAE). Crossing 3 retains errors at the overlapping edges.
  Static pixels and even translation interiors remain exact.

Outside the corpus the ±12 horizontal shifts remain exact in the 48×32
center. Reversed occluder SAE is 74,816 / 60,248 / 60,248.

### Reproducibility

Two Windows runs agreed with Linux Docker on the normalized CSV and
all 50 P6 files. SHA-256 of the LF-terminated CSV is
`b04ce2ae0a2dc3c4ff809886d4daedb15293ecf1aee7daa5ccb7740ca4c3ea35`.
The LF-terminated manifest from `sha256sum confidence_*.ppm | LC_ALL=C sort`
hashes to `58a829d6f02a45932342511cee4b5410d60b45fb9dd1a4bafcf049a654f2f209`.
CTest also checks the prior three-method report and panel digests.
