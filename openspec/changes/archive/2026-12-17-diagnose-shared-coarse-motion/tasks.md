# Tasks

## 1. Shared search evidence

- [x] 1.1 Partition the common coarse positions by output block. Add C tests comparing every candidate sum, support, winning vector, ties and confidence with direct shared search on full, odd, clipped and empty groups.
- [x] 1.2 Report signed contributions to the shared margin and compare competing independent winners. Test agreement, a sibling reversing a unique choice, equal minima and unavailable margins with known costs.
- [x] 1.3 Classify source footprints after prediction. Verify both endpoint counts against hand-checked mirrored and partial 2×2 samples, including negative odd shifts and a pure background midpoint with foreground endpoint coverage.

## 2. Independent replay

- [x] 2.1 Replay refinement and reconstruction from each quadrant with fixed full-size global scoring. Test changed seeds, confidence-only changes, missing support, ties, global rescue and repeat-A fallback. Confirm the shared buffers remain intact.
- [x] 2.2 Accumulate paired layer scores by composition and evidence category. Check signed gains, losses, unchanged pixels and sampling counts against direct frame and layer scores. Trace all four native 64×48 target 5 blocks and preserve the shared +8,306 SAE regression against original.

## 3. Reproduction and integration

- [x] 3.1 Add `--diagnose-shared-motion` to the scaled runner and document routine and 720p commands in `docs/scaled-motion.md`. Use CTest to verify deterministic reports, unchanged default and inheritance outputs, stable crop selection and rejection of unknown options before scoring.
- [x] 3.2 Run all 48 synthetic host cases and document the six crop traces. Reproduce the shared 24 regressions against original, including +515,072 at 720p, and account separately for the seven pure-background losses and the combined case. Identify unresolved effects without requiring the replay to improve scores.
- [x] 3.3 Run `docker compose run --rm --build dev` and verify strict OpenSpec checks, existing host protocols and the installed SDK with Vulkan optional.
