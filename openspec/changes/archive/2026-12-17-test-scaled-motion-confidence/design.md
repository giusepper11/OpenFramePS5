# Design

## Context

The [confidence experiment](../../../docs/motion-confidence.md) qualifies
the corrected policy for larger synthetic tests. Current image storage,
sampling bounds and motion arrays depend on 64×48 constants. Changing
those constants globally would invalidate the original comparisons.

A focused CPU probe used the existing parallax renderer, timestamps and
confidence policy. For target 5, classify x=19…56 and y=8…39 as foreground,
with the complement as background. Reflect x as 63−x for the mirrored
control. Recompute all predictions from reflected inputs.

| Orientation | Method | Background SAE | Object SAE | Total |
| --- | --- | ---: | ---: | ---: |
| Original | Original hierarchical | 110980 | 33402 | 144382 |
| Original | Corrected | 126706 | 25982 | 152688 |
| Mirrored | Original hierarchical | 110980 | 33402 | 144382 |
| Mirrored | Corrected | 99834 | 33402 | 133236 |

On the original pair, four blocks at x=56 and y=8,16,24,32 inherit (+6,0)
with 32 common positions each. Just one column of each block lies inside
the target object. At x=56 the error falls by 7,420. Across x=57…63
it rises by 15,726. The mirror instead inherits (+2,0) in four blocks
starting at x=48 with 64 positions. These observations motivate testing
orientation and alignment independently. They do not establish a cause.

## Goals / Non-Goals

Measure whether the fixed policy generalizes to larger inputs. Keep the
existing 8×8 blocks, ±8 coarse radius, nine refinement candidates and
16-position threshold. Exclude tuning, extra occlusion passes, GPU ports,
console performance conclusions and public API changes.

## Decisions

### Isolate variable-size storage

Add private C99 views with dimensions, byte stride and backing range.
Use checked arithmetic, heap scratch reused per configuration and wide
score accumulators. Share existing ranking and confidence logic. Verify
64×48 parity before interpreting larger images. Round coarse dimensions
and block counts up independently. Average only available 2×2 taps,
rounding to nearest with ties up. Intersect each block with active bounds
and common candidate support. Never read inactive lanes. Preserve global
recovery and the real fallback when support is empty.

### Render independent inputs

Use an opt-in test executable under `tests/quality`. Run 127×73 and
320×180 in CTest. Offer 1280×720 separately to keep exhaustive CPU search
out of routine checks. Render textures and geometry at each extent,
without resizing the old images. Use the same endpoint displacements in
pixels to isolate extent. Include static, signed translations, HUD,
occluder and a moving foreground against oppositely scrolling texture.
Vary the foreground's right boundary across block phases 0, 1, 4 and 7.
Mirror all images and scorer masks together. Include a second deterministic
texture with different spatial frequencies. Document seed and coordinates.

### Compare decisions and pixels

Run the three established methods plus a sparse-veto-only control using
the same endpoints, raw motion fields and full-resolution global estimate.
Keep the withheld frame and masks outside the estimator. Record signed
winner, support, gap, confidence action and local/global/fallback counts.
Compare corrected minus original and corrected minus veto-only errors
within each layer. Include HUD, ring and both one-sided occlusion strips
against half search. Normalize by active RGB samples within each extent.

For each orientation export aligned reference, prediction and absolute
error crops around the worst background change. Break ties by target,
then row and column. Record the crop origin and dimensions. Keep the
original regression as a positive detection control outside the new
suite's decision. Require exact controls and report any protected loss
or background regression individually before recommending further work.
An adverse result is valid experimental evidence.

## Risks / Trade-offs

- Right and left clipping may differ for odd shifts. Independently enumerate
  valid endpoint addresses and record support before blaming confidence.
- Single textures can alias with fixed search windows. Compare both textures
  and phase offsets without tuning thresholds on the new fixtures.
- CPU runtime grows with resolution. Report completed extents explicitly
  and keep missing results separate from passes.
