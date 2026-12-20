# Tasks

## 1. CPU scoring

- [x] 1.1 Classify active midpoint pixels in clipped 8×8 blocks after estimation. Add C tests for pure and mixed masks, mirrored boundaries, partial tiles and padding exclusion.
- [x] 1.2 Accumulate layer and inheritance groups with corrected and veto-only SAE, pixel counts and signed gain, loss and zero bins. Test cancellation and empty classes and reconcile each target with independent direct scores.
- [x] 1.3 Trace veto-only to corrected sampling transitions with support, vectors and action. Check stationary, local, global and fallback counts against per-pixel evidence and verify the six crop selections retain their original coordinates.

## 2. Reproducible diagnosis

- [x] 2.1 Expose `--diagnose-inheritance` in the scaled runner and document routine, crop and separate 720p commands in `docs/scaled-motion.md`. Add CTest coverage for deterministic routine output, unchanged default output and rejection of unknown options before scoring.
- [x] 2.2 Include the native 64×48 parallax target 5 control. Verify its four inherited right-edge blocks and +8,306 SAE against original independently of veto-only. Recheck the B-only recovery and protected regions against half search.
- [x] 2.3 Run both documented suites with and without crop export. Compare diagnostic totals across runs and reproduce all 24 background regressions among 48 cases including +515,072 at 720p against original. Document mixed and pure contributions per target, explain the six crop traces and identify any unexplained losses.

## 3. Integration

- [x] 3.1 Run `docker compose run --rm --build dev` and confirm OpenSpec validation, host tests, existing protocol outputs and installed SDK checks pass with Vulkan optional.
