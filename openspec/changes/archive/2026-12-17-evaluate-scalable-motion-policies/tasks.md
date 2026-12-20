# Tasks

## 1. Support-aware inheritance

- [x] 1.1 Implement A, B and C in the optional CPU comparison. Test empty support, ties, weak and strong disagreement, agreement, existing vetoes and unchanged shared seeds and refinement in C.
- [x] 1.2 Add paired scores and sampling counts against half, original, corrected and veto-only. Verify gains, losses, equal pixels, global rescue, repeat A, direct totals and independence from scoring inputs.
- [x] 1.3 Add CTest coverage for deterministic output, invalid requests and unchanged reports and crops. Run and document routine and 720p commands in docs/scaled-motion.md. Reproduce +8,306 at 64×48 and 24 background regressions including +515,072 before comparing policies across all 48 cases, six crops and protected regions.

## 2. Global search resolution

- [x] 2.1 Add compensated reduced global scoring and output-space reconstruction. Test actual support, odd extents, signed odd and even motions, tied minima, signed exposure, empty interiors and incomplete footprints against independent controls.
- [x] 2.2 Pair all seven methods at both scales. Check unchanged local estimates and decisions on local-only paths, full-scale parity, route totals and deterministic CLI output with CTest.
- [x] 2.3 Run both suites and publish per-target layer changes, protected scores, fallback changes and worst cases in docs/scaled-motion.md. Compare each method across scales and isolate interactions with A/B/C. Document reproduction commands and displacement limits.

## 3. Architecture and budgets

- [x] 3.1 Extend the opt-in workload comparison with separate global dimensions, quadrant ranking work, traffic and storage lifetimes. Test hand-counted small and odd extents, invalid inputs, overflow and concurrent slots.
- [x] 3.2 Check all 42 policy, scale and extent combinations at 720p, 1080p and 2160p twice using CTest. Verify the original nine rows and document the commands, assumptions and budget deltas in docs/ps5-architecture.md.
- [x] 3.3 Reconcile host quality and synthetic cost tables. Record a recommendation or hold for inheritance and global resolution separately. Verify against foreground gains, protected regions, regression counts, worst losses and provisional budgets.

## 4. Vulkan scope and roadmap

- [x] 4.1 Review all 13 tasks of add-vulkan-hybrid-synthesis against the selected architecture. Record a keep, defer or revise decision for each with supporting evidence and outstanding checks in docs/vulkan-compute.md. Cross-link the review from the pending design and preserve its separate parity objective and unchecked implementation tasks.
- [x] 4.2 Update docs/roadmap.md and affected README links. Verify that the roadmap, architecture, experiment results and pending Vulkan plan agree on the next step and distinguish synthetic estimates from device validation.

## 5. Integration

- [x] 5.1 Run docker compose run --rm --build dev and verify strict OpenSpec validation for both changes, existing host protocols, new tests and installed SDK consumption with Vulkan optional.
