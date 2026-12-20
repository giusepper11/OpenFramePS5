# Tasks

## 1. Original-grid sampling

- [x] 1.1 Separate Half Search preparation from control scoring in the scaled host lab. Run existing CTest controls and compare reports and crop selection before and after the split. Verify endpoint-only prediction with changed oracle data, withheld images and labels.
- [x] 1.2 Implement the two fixed diagnostic patterns and both frozen hash seeds. Test exact coordinates, common support for all 289 shifts, signed odd displacements, edge cells at 127×73 and padded stride guards in C. Document masks and support in docs/scaled-motion.md.
- [x] 1.3 Add direct sparse scoring. Compare lower medians, raw costs, tie order and reliability against independent enumeration on small inputs with both exposure signs. Verify each sparse minimum cost per shift is at most its full cost even when medians differ.

## 2. Conservative recovery

- [x] 2.1 Rank sparse candidates and recompute up to twelve full costs from endpoints. In C test the first omitted bound, zero and duplicate zeros, displaced winners, ordering ties, early exits, the 9S and 2S boundaries and one unit outside each. Verify actual rereads and the hard cap.
- [x] 2.2 Integrate certified reconstruction. Test exact accepted displacement, exposure, cost and confidence against the independent full table. Check stationary and local invariance, bilateral and unilateral rescues, repeat A and untouched outputs on invalid storage, timing or budget. Document acceptance and abstention.
- [x] 2.3 Add marker translations at all four phases, periodic ambiguity and a moving patch over static detail. Verify independent midpoint samples and compare evidence lost to sampling against full scores. Include a constructed inconclusive search with a thirteenth zero bound and a missed rescue with unchanged RGB.

## 3. Workload bounds

- [x] 3.1 Extend the standalone workload model for full, direct and verified scoring with checked counts, ranking costs, rereads, traffic and peak lifetimes. Test odd cells, 0 through 12 rereads, unsupported counts, invalid layouts and overflow. Cross-check actual lab counts against the formula.
- [x] 3.2 Add --compare-sparse-global to openframe_workload. Check deterministic 720p, 1080p and 2160p rows and budget margins in CTest, including 76,302,192 comparisons at 720p. Preserve the nine default and 42 policy rows. Document assumptions and results in docs/ps5-architecture.md.

## 4. Paired evidence and decision

- [x] 4.1 Report estimates, bound status, observed ties, comparisons, rescue use and fallback transitions by case and seed. Test signed SAE changes, equal-error RGB changes, region and transition reconciliation and stable worst-case order against direct frame totals.
- [x] 4.2 Add --compare-sparse-global to openframe_scaled_motion with separate --720p selection. Use CTest to compare two routine reports for all 80 base pairs plus focused controls, reject incompatible or unknown flags before scores and preserve existing reports and crops.
- [x] 4.3 Run the 40 explicit 720p base pairs and focused controls. Recheck preliminary mask differences, report all 120 base pairs across extents, both seeds, missed rescues and worst regional losses in docs/scaled-motion.md. Include reproduction commands and record the decision against every design gate in docs/roadmap.md.

## 5. Integration

- [x] 5.1 Run docker compose run --rm --build dev and verify strict OpenSpec validation, existing protocols, new C and CTest controls and installed SDK consumption without requiring Vulkan.
