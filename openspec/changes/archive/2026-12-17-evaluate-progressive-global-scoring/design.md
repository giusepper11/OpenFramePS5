# Design

## Context

See proposal.md and docs/scaled-motion.md. The previous screen spent about 25% of full comparisons before any verification. A raw subset score can stay low through twelve finalists on mixed motion. A missed isolated marker can leave many zero bounds. Direct hash agreement on the base suite gives no proof for unseen pairs.

## Goals / Non-Goals

Preserve the full decision for each pair and measure the work needed to prove it. Keep Half Search, rendering and all existing modes fixed. Exact second place and tie multiplicity are control diagnostics. Exclude GPU code, deadline policies and changes to the installed library.

## Decisions

### Compare two frozen orders

Use a separate --compare-progressive-global mode. With N = (W−8)(H−8) midpoint positions and S = 3N channel samples, rank all 289 shifts by a small pilot's raw compensated SAE, then dy and dx. Use the centers of an 8 by 8 grid of strata per frame, choosing floor((2i+1) extent / 16) on each interior axis. Remove duplicate positions. This limits pilot size even at 720p.

For the second order prepend the first row-major minimum and maximum of each A channel over [8,W−8) × [8,H−8). Skip empty cores. Map each source coordinate a to midpoint a + floor(d/2) componentwise per shift and deduplicate. The grid supplies background evidence when extrema coincide. This targets isolated details without masks. Differences in pilot support affect scheduling only.

### Finish every unresolved decision

Fully evaluate the first shift. For each subsequent shift start a fresh 511-bin RGB difference histogram. Replay its pilot, then cover the remaining interior in 64 phases by x and y residues modulo eight relative to the interior origin, x fastest. Skip replayed coordinates. Recompute the lower median and raw SAE after replay and every nonempty phase. Count replay reads separately from the pilot. A single reusable histogram avoids saving 289 histograms between rounds.

For observed positions T, L(T) = min_e sum over T and channels of |B−A−e|. Adding nonnegative terms cannot reduce the minimum, even if the minimizing exposure changes. Never scale L to full support. With b the best complete cost, prune a partial rival only if L ≥ b + 2S or if b = 0 and L > 0. Since b only decreases, every prior prune stays safe. A zero winner requires strict positivity from each rival. Two complete zeros prove rejection immediately. Otherwise finish all unpruned candidates, maintaining full costs and canonical tie order.

Accept only for b ≤ 9S with all rivals at least b + 2S, or a unique zero. Use complete exposure for recovery. A close positive pair alone cannot prove rejection while another candidate could still win. Distinguish partial bounds from exact control values. Use checked 64-bit arithmetic for costs, thresholds and totals. Reject unsupported host sizes before invoking narrower reference code.

### Measure the full price

Let P be the sum of pilot positions across shifts, at most 289 × min(N,70) with extrema or 289 × min(N,64) without. Actual G = P + all progressive visits including replay. The conservative no-pruning envelope is P_max + 289N. Report pilot, replay, remaining visits, completed, pruned and skipped shifts, histogram reductions and sorting work. Reconcile them against actual traces. Keep oracle work separate.

Model the serial schedule with one live histogram, a 16-byte record per shift including rank, generated coordinates and bounded anchor storage. State temporary lifetimes, count ranking traffic, histogram updates and scans separately from surface traffic, and apply equivalent accounting to full. Charge four bytes per scanned A pixel and eight per pair visit. Keep Half Search and the published one-slot assumptions. Report the largest phase and serial dependency on the current best. Parallel dispatch, persistence and spills need separate evidence.

### Decide per variant

Run 46 pairs per extent (16 stress, 24 layer, 6 focus). Compare full decisions, reliable vector, exposure, cost, pixel routes and bytes independently of SAE. Reconcile regions and transitions. Report mean, nearest-rank p95, maximum and every budget excess by extent. Require zero mismatches, G ≤ floor(3 × 289N / 10) and lower total logical traffic than full on every pair, plus the published block and peak limits at 720p, 1080p and 2160p. Hold any variant failing a gate. Report worst-case excess separately even if all observed pairs pass. Passing supports further study only. Full remains the reference.

## Risks / Trade-offs

- Weak bounds can cost more than full scoring. Complete the search and report the overrun. If parallax dominates, investigate exact RGB block sums with shared exposure next. Their extra storage and cancellation on periodic textures need separate evaluation.
- Extrema may miss non-extreme or border details. Check both in adversarial tests. Spatial moments add another reduction and remain deferred.
- Smaller batches increase reduction work and serial dependencies. Count them explicitly. Synthetic comparisons cannot predict PS5 time.

## Migration Plan

Keep both CLIs opt-in. Preserve existing baselines and verify them before and after integration. Removing the optional modes leaves existing consumers unchanged.
