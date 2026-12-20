# Design

## Context

The scaled lab shares one 8×8 half-resolution search across up to four 8×8 full-resolution blocks. Each block refines the doubled vector within one pixel. At a clipped edge the shared search can have support even when an individual block contributes no samples.

## Goals / Non-Goals

Identify where neighboring samples change a background prediction and where the available samples cannot resolve motion. Keep the existing estimator and all default reports intact. Defer policy tuning, coarse global scoring and GPU work.

## Decisions

- Add an opt-in `--diagnose-shared-motion` report to the scaled runner. Preserve the original shared corrected prediction and use separate replay buffers. Keep half search and veto-only as context. The paired delta compares replay corrected against shared corrected.
- Partition each shared search by the unwarped coarse position into up to four 4×4 quadrants. Keep the same clipped common support and candidate order. Recentring a full 8×8 window would introduce samples from outside the group. Sum quadrant costs before ranking and check against the existing search.
- For each quadrant report its cost at the shared runner-up minus its cost at the shared winner. These signed contributions sum to the shared margin. Record ties explicitly, including shared ties. With no shared support mark the margin unavailable. For a unique independent winner differing from the shared choice, also compare those two candidates across all siblings.
- Rank each quadrant alone with the same confidence calculation using its actual support. Retain the standard tie order and zero seed with ambiguous confidence on empty support. Double the vector and rerun refinement, the 16-position policy and reconstruction with the frozen global estimate. Separate seed changes from confidence-only changes and unchanged results.
- After prediction, use fixture geometry at each endpoint to label the actual clipped 2×2 source footprints of the winning coarse samples. Follow the estimator's signed half-displacement rounding and mirror coordinates. Count each footprint once per endpoint. Keep midpoint masks separate for layer scoring.
- Report per-target totals and detailed traces for the existing crop groups and legacy blocks. Reuse the established ranking even if the replay shifts the worst error elsewhere.

## Risks / Trade-offs

- Smaller sample sets can reduce confidence even for consistent motion. Report support, ties and route changes before attributing a loss to neighboring motion.
- A centered background block can sample foreground at an endpoint. Show both footprints and retain unresolved cases.
- Additional work at 720p can slow routine tests. Keep the large suite explicit and process one group at a time.
