# Protocol 5 — Hybrid motion research

This host experiment extends [protocol 4](quality-lab.md#protocol-4-motion-confidence).
It is a lab protocol. The [roadmap](roadmap.md) has separate
milestones for compute parity and sustained playback.

## Reproduce

From the repository root, run `docker compose run --rm --build dev`.
Then run the lab and the cumulative stage comparison in the build volume.

```sh
docker compose run --rm -T dev ./build/check/sdk/openframe_quality_lab --protocol 5
docker compose run --rm -T dev ctest --test-dir build/check/sdk -R quality_hybrid -V
```

For native single-configuration builds after `pnpm run check`, use a fresh
output directory. Existing files with matching names will be overwritten.

```sh
cmake -E make_directory build/phase5/images
./build/check/sdk/openframe_quality_lab --protocol 4 > build/phase5/v4.csv
./build/check/sdk/openframe_quality_lab --protocol 5 --dump build/phase5/images > build/phase5/v5.csv
```

Seven methods run on 50 eligible pairs. Expect 350 predictions, 847 scored
rows, one reset at cut target 3 and 1200 P6 images. The default remains
protocol 1. The CLI tests compare all common rows and 893 shared images
against protocol 4 and check their prior digests.

## Inspect a prediction

Each `v5_<scene>_<target>_hybrid` export includes the prediction,
absolute RGB error, final decision, local block confidence and recovery
source. Decision and confidence colors follow protocol 4. The confidence
describes the original block even when the global candidate wins. Each
map has independent counts on the hybrid full-frame row totaling 3072.

| Source column | Color | Meaning |
| --- | --- | --- |
| `kept` | Dark gray | Retain robust output, including unresolved fallback |
| `global_pair` | Cyan | Average two global samples |
| `border_a` | Red | Use the complete A footprint |
| `border_b` | Blue | Use the complete B footprint |
| `rechecked` | Orange | Select the stationary background after patch checks |
| `temporal` | Purple | Resolve a current tie using the previous displacement |

## Selection and visibility

Search integer endpoint displacements D in [-8, 8] on each axis on the
same four-pixel interior as the robust reference. Compare A(p−floor(D/2))
with B(p+ceil(D/2)). The lower median of 6720 signed B−A channel differences
estimates a single exposure offset. Minimize the sum of absolute deviations
from that offset. Accept a mean cost up to 9 with a runner-up gap of at
least 2 per channel, or a unique zero-cost match. These experimental limits
were chosen on synthetic scenes and need independent evaluation.

Start with robust output. Reconsider fallback and blending. For strong
local blocks require a mean compensated difference at most 12 before
replacing a rejected bilateral sample. A unique exact translation with
zero offset may also resolve ambiguous stationary pixels when both warped
colors agree. Sample at p±D/2 using protocol 4 rounding. Average two
samples down. With only one complete footprint, add half the offset to A
or subtract half from B, floor and clamp. With neither, retain robust.

When zero displacement uniquely wins and most pixels are stationary,
recheck earlier one-sided choices. For each endpoint search the opposite
image for a moving 3×3 patch within eight pixels. Require an exact center
and four or more matching neighbors. If exactly one endpoint has moving
support, take the other unwarped color. Otherwise keep the earlier choice.
This heuristic can still fail when both layers move or have similar colors.

## Temporal control

`cue_loss` translates the [stress texture](stress-scenes.md) three pixels
right per frame with horizontal coordinates 64 + ((x − 3i + 18) mod 6)
and vertical coordinates y + 64. A white stripe covers 54 ≤ x − 3i < 57.
It identifies the first displacement and then leaves the search interior.

Keep only a reliable displacement and its timing from real endpoints.
Require a shared endpoint time and pair durations within one microsecond.
On a zero-cost tie, require zero raw cost for the prior and identical
bilinear samples on ambiguous stationary pixels. Expire the prior after
the tie. Startup, scene changes and cuts clear it. Predictions, withheld
images and masks never enter the history.

## Synthetic host results

Pool full-frame SAE, SSE and RGB channel counts before deriving MAE and
PSNR. Exclude the unscored cut. Compare the same 47 pairs and keep the
three new cue-loss pairs separate.

| Group | Pairs | Global MAE | Robust MAE | Hybrid MAE | Robust PSNR (dB) | Hybrid PSNR (dB) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Original | 23 | 3.8663 | 0.0278 | 0.0278 | 42.1342 | 42.1342 |
| Stress | 24 | 36.4822 | 38.0250 | 33.4103 | 8.7652 | 8.9935 |
| Shared | 47 | 20.5212 | 19.4306 | 17.0741 | 11.6821 | 11.9104 |
| Cue loss only | 3 | 31.9653 | 47.5633 | 19.8962 | 11.3904 | 15.2330 |

| Stress scene | Global MAE | Robust MAE | Hybrid MAE |
| --- | ---: | ---: | ---: |
| Subpixel | 3.5000 | 4.4395 | 0.0571 |
| Repeated | 255.0000 | 255.0000 | 255.0000 |
| Low contrast | 0.8970 | 0.8328 | 0.2607 |
| Noise | 7.5549 | 8.3939 | 4.2290 |
| Lighting | 4.2762 | 18.1654 | 0.8708 |
| Transparency | 5.5655 | 9.7439 | 2.8168 |
| Crossing | 7.1578 | 5.0119 | 1.4353 |
| Parallax | 7.9062 | 2.6124 | 2.6124 |

All 23 original predictions match robust byte for byte. In subpixel,
each target retains 2760 exact bilateral samples, gains 308 exact border
pixels and still lacks both footprints at four pixels. In lighting,
the median offset is +24 on all three pairs. Revalidation selects
678 pixels in crossing and leaves residual errors where layers overlap.
The original occluder remains exact.

The cumulative C test reports absolute sums. Divide by 221184 channels
for the stress group and 27648 for cue loss. Each row includes the stages
above it. The differences depend on this order.

| Last stage enabled | Stress SAE | Stress MAE | Cue loss SAE |
| --- | ---: | ---: | ---: |
| Robust control | 8410516 | 38.0250 | 1315030 |
| Global selection | 8319904 | 37.6153 | 945688 |
| Exposure | 7896901 | 35.7029 | 945688 |
| Border recovery | 7488701 | 33.8573 | 927772 |
| Visibility recheck | 7389814 | 33.4103 | 927772 |
| History | 7389814 | 33.4103 | 550090 |

History contributes only on cue-loss target 3. It resolves 2736 pixels
and reduces MAE from 48.0148 to 7.0336. At target 5 the prior has expired
and MAE returns to 45.7396. On target 1 the global control still beats
hybrid (2.1415 versus 6.9154). Repeated contributes 7050240 of 7389814
hybrid stress error units because every observed endpoint is identical.
Excluding that control only as a sensitivity check gives 7.0285 robust
and 1.7546 hybrid MAE on the other seven stress scenes.

Windows Clang 23.1.7 and Linux Docker GCC 12.2.0 produced identical
LF-normalized CSV and matching SHA-256 manifests of all 1200 PPMs.
The thresholds were evaluated on these synthetic 64×48 fixtures. Game
quality, GPU cost and PS5 performance remain unmeasured. The next
[compute experiment](vulkan-compute.md) starts with integer parity.
