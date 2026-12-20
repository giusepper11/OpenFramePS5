# Design

## Context

The [proposal](proposal.md) adds a consumer of the planner. The current
library borrows opaque handles and never reads image bytes. The laboratory
owns all pixels. See the [evaluation contract](specs/interpolation-evaluation/spec.md)
for observable results and the [Phase 0 review](../../../../docs/phase-0.md)
for the longer-term experiments.

## Goals / Non-Goals

Provide a small, portable correctness control with a reproducible answer,
a deliberately imperfect motion baseline and a human inspection path.
Exclude game captures, production optical flow, automatic cut or HUD
detection, perceptual ranking, GPU timing and simulation or display claims.

## Decisions

### Host-only execution

Build `openframe_quality_lab` under top-level `BUILD_TESTING` in
`tests/quality/`, linked to the existing library. Use private C99 helpers
for fixtures, methods, scoring and reporting. CTest runs the suite and
negative checks. No installed headers, adapters, image libraries or
additional container mounts are needed. A separate Python or FFmpeg
pipeline would add runtime and color-conversion variability.

Allocate fixed-size, tightly packed RGB8 buffers once per run. Pass methods
two immutable endpoint views and timing, with a distinct output buffer.
Keep scene identifiers, fixture parameters, masks and the reference outside
that interface. Use separate scorer tests that mutate only the answer.
Abort on planner errors or unexpected paths instead of counting them as cuts.

### Protocol 1 fixtures

Generate each frame from its absolute index. Use integer coordinates from
the top left with positive y down. Set time to `floor(i * 1000000 / 60)`
microseconds using wide integer arithmetic. Rounded endpoint times can
place a planner midpoint one microsecond before the reference. Pair by
index to avoid cumulative drift and report both times.

For pixel (x,y) at index i, set u = x + 64 − i·dx and v = y + 64 − i·dy.
Use the low eight bits of (17u, 29v, 7u + 13v) for RGB. The first two
channels distinguish shifts within the search window. This generated
texture extends beyond the viewport, so newly exposed borders are real
samples. Process scenes in table order.

| Scene | (dx,dy) per 60 Hz step | Modification |
| --- | --- | --- |
| static | (0,0) | None |
| horizontal | (2,0) | None |
| vertical | (0,2) | None |
| diagonal | (2,2) | None |
| hud | (2,0) | Paint white pixels on the union of x=31..32, y=18..29 and x=26..37, y=23..24. Score the 44 unique pixels as the HUD. |
| cut | (0,0) | Replace each channel c with 255 − c from index 3 onward. Reset at the first even endpoint after the cut. |

Call the planner with no previous frame at startup and reset. Require
`OF_PRESENT_REAL` at the current time. Otherwise use color-only descriptors
and check the planned midpoint. Never evaluate the cut pair or introduce
a synthetic input into the next pair.

### Tiny global motion control

Repeat A and compute the floor mean of A and B with widened sums. For
motion, search integer **half-displacements** d in [−4,4]². Minimize the
sum of absolute RGB differences between A(p−d) and B(p+d) for all pixels
in the fixed interior [4,60) × [4,44). Break ties by smallest squared
length, then ascending dy and dx. Apply the floor mean of the winning
samples to every pixel, clamping coordinates at the frame boundary.
Every candidate sees the same number of samples. No ground-truth shift
enters the search. A global translation has a cheap exact control while
leaving HUD and border failure visible. Local flow belongs in Phase 2.

### Report and inspection

Write CSV to standard output in scene, pair, method (`repeat`, `blend`,
`motion`) and region (`full`, `interior`, then `hud` when present) order.
Use this header and decimal integers. Use `synthetic-host` as the origin,
`scored` for predictions and `reset-cut` for the single skipped row.
Leave method, region and metric fields empty on reset. Record the real
plan time there. Omit startup rows, environment strings and timings.

```text
version,origin,scene,a,b,target,a_us,b_us,target_us,plan_us,outcome,method,region,samples,sae,sse,max_abs
```

Use signed differences and 64-bit sums. The 51 predictions produce 102
full and interior rows plus 9 HUD rows. With the reset there are 112 data
rows. Compare normalized line endings across platforms. Derive MAE as
SAE/N and PSNR as 10 log10(255² N/SSE) dB, with positive infinity for
zero SSE. Keep exact integers authoritative to avoid floating-point and
locale differences. Pool sums and sample counts only across disjoint
observations. Never combine overlapping regions into a single mean.

Support zero arguments or `--dump DIR` for an existing writable directory.
Use binary P6 PPM files named by scene, target index and role, including
the method for predictions and absolute per-channel errors. Check writes,
flushes and closes. Consumers must discard partial output on nonzero exit.
Keep test exports in a dedicated build directory. Inspect the full frame,
interior boundary and HUD against the reference using identical scaling.

## Risks / Trade-offs

- Smooth integer translations favor the global control → keep per-region
  failures visible and require a harder corpus before selecting an algorithm.
- Marked cuts disclose reset timing → report coverage and evaluate automatic
  detection separately on unmarked transitions.
- A white reticle is a minimal HUD → add text, translucent and animated
  overlays in later protocols. Preserve version 1 for comparisons.
- Exact RGB8 metrics ignore transfer functions and perceptual stability →
  limit conclusions to this synthetic protocol and retain visual inspection.

## Migration Plan

Add the test target and documentation together. Verify the normal test
path, a tests-disabled build and the existing installed consumer. Rollback
removes only test registration, private sources and their documentation.
No public API or data migration is required.
