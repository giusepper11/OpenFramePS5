# Tasks

## 1. Confidence evidence and policy

- [x] 1.1 Expose common support counts to the test-only candidate without changing the original fields. Verify independent pixel counts for interior, mirrored edge, corner and empty blocks in C tests.
- [x] 1.2 Add the sparse-support veto. Test zero, 15, 16 and 17 valid positions, signed odd shifts and fallback without a reliable global match. Check both lower corners and the target 1 frame limits for subpixel and transparency.
- [x] 1.3 Add coarse confidence inheritance. Test agreement, ties, weak seeds, disagreement and insufficient support. Verify the two (+4,0) blocks, B-only strip and full-frame limits on occluder target 3.
- [x] 1.4 Run each correction alone and together. Compare support thresholds 8, 16 and 32 separately. Document the initial rule and check static, even translations, ±12 shifts, reversed occlusion, invalid pairs, prior-pair independence and scorer isolation.

## 2. Paired evidence and decision

- [x] 2.1 Add the opt-in confidence report. Check 150 predictions, 363 scored rows, one reset, cold restart, 48 policy decisions and 3072 sampling decisions per prediction. Verify global rescues independently and preserve the default CSV digest.
- [x] 2.2 Export distinct lossless confidence panels and document reproduction. Test all 50 images against predictions and raw errors, identical scores with and without export, invalid arguments, unwritable output and unchanged original panel hashes.
- [x] 2.3 Publish paired SAE and MAE, isolated correction effects, threshold sensitivity, per-target protected regions and worst regressions. Inspect border, occlusion, split, parallax and crossing panels. Verify a single protected-region regression prevents promotion even when the pooled result improves.
- [x] 2.4 Record the decision and remaining failures in the roadmap using the predeclared criteria. Confirm half remains the baseline if any check fails and keep Vulkan synthesis pending.

## 3. Integration

- [x] 3.1 Run `docker compose run --rm --build dev` and confirm strict OpenSpec validation, confidence tests, original comparison, protocols 1–5, workload estimator and installed consumer. Report synthetic host evidence separately from any console measurements.
