# Design

## Context

The scaled lab has separate corrected and veto-only paths. The shared
diagnostic already partitions coarse costs, but its replay also changes
the refinement seed. In native 64×48 target 5 that replay helped four
blocks while adding 31,530 SAE across the frame. The workload model ties
global extent to local search extent. The CPU comparison keeps global
scoring full-size. Both differences matter for the next GPU decision.

## Goals / Non-Goals

Identify the effect of each change and their interaction on comparable
inputs. Deliver a reproducible recommendation even if all candidates
regress. Preserve the public SDK, existing experiments and default paths.
Leave Vulkan implementation, physical device tests and console work separate.

## Decisions

1. Add an opt-in scaled report. Reuse the shared coarse field and partition
   before scoring. Only suppress an existing inheritance action. A checks
   empty support, B checks unique strong disagreement, C checks either.
   Keep the refined vector and raw confidence when suppression applies.
   The independent replay remains a diagnostic control.
2. Run seven local methods at two global scales. First compare A/B/C
   against corrected under full-size scoring. Then compare each method
   against itself with reduced scoring, including half search. Contrast
   policy deltas between scales to expose interactions. Compute each global
   result once per pair. Reuse rounded box-filter inputs, including partial
   edge samples. Double signed displacement, preserve exposure in RGB units
   and check both output footprints. Skip empty interiors before histogram
   evaluation. A fixed ±8 search at half size changes physical reach to
   ±16 and excludes odd output vectors. Report this limitation explicitly.
3. Use paired signed RGB SAE and counts per target, orientation, layer and
   protected region. Separate zero support from disagreement, global rescue
   and repeat A. Recheck legacy and scaled controls, including the six
   frozen crops. Only scoring receives the withheld midpoint and labels.
4. Model one pipeline at a time. Extend the optional workload report with
   independent global dimensions. A derives support geometrically. For B/C
   accumulate component costs during shared search, rank supported
   quadrants and carry the decision through refinement. State record sizes,
   local scratch, peak overlap and read/write assumptions. Keep shared RGB
   comparisons distinct from additional ranking work. Check 64-bit totals
   and explain any differences from the existing budget tables.
5. Use half with full-size global scoring as quality baseline. Flag every
   per-target regression against half and original. Recommend a restriction
   only if it reduces the 24 background regressions without increasing the
   worst loss, preserves corrected foreground gains and protected controls,
   and fits provisional budgets. Assess reduced scoring separately against
   the same method at full scale. Document any trade-offs and retain the
   baseline when evidence is insufficient. No automatic default switch.
6. Update the roadmap and architecture together. Map all pending Vulkan
   tasks to evidence and record keep, defer or revise with rationale.
   Preserve exact Hybrid parity as a separate objective from testing a
   simplified candidate. Keep unsupported decisions pending and explicitly
   record which checks would reopen them. Do not mark Vulkan tasks complete.

## Risks / Trade-offs

- Aggregate gains can hide foreground damage. Publish worst cases and
  separate the seven pure losses, combined case and mixed cases.
- Reduced global scoring changes both support and candidate spacing.
  Include odd shifts, exposure, ties and border controls.
- Modeled bytes cannot establish device timing or occupancy. Identify
  unmeasured reductions and synchronization costs before GPU adoption.
