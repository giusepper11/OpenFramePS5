# Design

## Context

The archived progressive comparison used 289 full-resolution shifts. In the extrema-first reports, 123 pairs completed one shift and 15 completed two zeros. Every observed winner was the first complete candidate. At 127×73, L4 mirrored and L9 native and mirrored exceeded the comparison limit by 38, 4,779 and 4,728 visits. All three had full cost above 9S.

## Goals / Non-Goals

Isolate a single change to partial-candidate pruning on the host. Preserve full scoring as the independent reference and existing extrema-first as the cost baseline. Keep the pilot, phase order, median, local field, renderer and earlier reports fixed. Exclude GPU implementation, production selection and changes to confidence thresholds.

## Decisions

### Bound only the partial rival

Use a separate --compare-confidence-pruning mode in openframe_scaled_motion with optional --720p. Share endpoint preparation across three paths. Compute each progressive estimate independently before evaluating the full control. Reuse the extrema pilot, stable cost/dy/dx ordering and 64 phases in progressive.c. Always finish the first candidate. Keep the current final confidence function independent of the new prune predicate.

Let N = (W−8)(H−8), S = 3N, b the lowest complete cost and L the current subset SAE minimized over one shared exposure. This raw minimum cannot decrease as samples accumulate. Use wide arithmetic and the existing host bounds.

- If b = 0, discard only at L > 0. Two complete zeros prove ambiguity.
- Otherwise discard at L ≥ min(b,9S) + 2S. This changes only searches with b > 9S. Finish every unresolved candidate, including those that could spoil a later margin.

For any acceptable winner w, w ≤ b and w ≤ 9S. A discarded rival costs at least w + 2S. Conversely, any accepted complete winner has that gap against every earlier discard, since the best complete cost only falls. The unique-zero exception needs only positive rivals. If no eligible complete winner exists, no discarded shift could supply one. A rejected path may have a different observed leader. Report such differences separately and keep exact rejected diagnostics on the full path.

A 9S cutoff could hide a rival at 11S−1 when a later 9S candidate appears. Test the production decision logic with ordered monotone partial costs against independent exhaustive ranking, including equality, one unit either side and leader changes. Keep these arithmetic tests separate from rendered evidence.

### Freeze inputs before measuring

Keep the original 92 routine and 46 explicit 720p pairs. Add three separately labeled routine controls at 127×73.

1. Use the existing textured static stress input A and reference A. Start B as A. Independently enumerate the frozen extrema-first pilot midpoints p for (−8,−8). Plant B[p−(4,4)] = A[p+(4,4)]. The first canonical shift now has a zero pilot. Verify its full cost exceeds 9S and the reliable (0,0) winner arrives later. Report whether any cap pruning occurred before replacement. Only fixture generation uses this construction.
2. Use constant A = (128,128,128), B = (127,128,129). Every shift costs 2N. This exposes low-contrast positive ambiguity.
3. Keep A constant and use B = (115,128,142). Every shift costs 27N = 9S. Both progressive paths must traverse all candidates. Use A as the scoring target for both constant controls.

### Attribute cost and decide

Use the existing progressive workload model for both serial paths with actual visits, including pilot replay, ranking, extrema scan and histogram traffic. Count cap-specific stops where the old predicate would continue at that prefix. Compare actual paired totals directly since pruning can change subsequent incumbents. Record the pilot rank of the best completed shift, leader changes, counts reaching each phase, maximum phase depth and signed differences in visits and logical bytes. Keep diagnostic counters outside modeled algorithm storage.

Count candidate starts with two finite complete costs 0 < b ≤ 9S and c−b < 2S as opportunities for a future ambiguity rule. Leave processing unchanged. No such state appeared in the prior 138 extrema runs. Defer frozen-threshold parallel batches until phase counts justify modeling the extra simultaneous histograms and delayed early exits.

Require exact decision and rendering parity everywhere. For the frozen corpus require G ≤ floor(3 × 289N / 10) and lower logical traffic than full per pair, retain published block and peak limits and flag any work increase versus extrema-first. Report mean, nearest-rank p95, max and each excess by extent. Evaluate the same cost limits separately on adversarial inputs. Report any frozen-suite success separately from overall readiness. Keep deployment on hold for any quality or cost failure, including the known positive-tie worst case.

## Risks / Trade-offs

The bound preserves decisions but may save no entire phase. Early pruning can also leave a higher observed incumbent. Measure both effects. The unchanged worst case is the pilot plus 289N. Serial visit counts cannot establish GPU throughput or PS5 timing.

## Migration Plan

Keep the experiment opt-in. Verify legacy reports and crop selections against pre-change controls. Removing the new mode leaves public consumers and prior comparisons unchanged.
