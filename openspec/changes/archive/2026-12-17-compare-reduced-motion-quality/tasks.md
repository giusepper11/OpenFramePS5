# Tasks

## 1. Motion fields and shared reconstruction

- [x] 1.1 Add test-only C99 full and half estimators. Check 2×2 rounding, 12 coarse records mapped to 48 blocks, signed scaling, equal-cost ordering and agreement with the existing full estimator.
- [x] 1.2 Add 3×3 refinement on the shared doubled seeds. Verify nine candidates per block, the (2,−2) to (3,−1) control, the reverse shift, empty common support and border safety in C tests.
- [x] 1.3 Implement common reconstruction and count global rescues separately. Verify exact static and even translation interiors, partial footprints, unsupported fallback and all 3072 decisions. Check invalid timing and dimensions leave outputs untouched.
- [x] 1.4 Test prediction isolation by changing withheld pixels, masks and prior pairs. Exercise reversed occluder and fast signed translations separately. Document displacement units, range limits and the shared global control in the quality lab guide.

## 2. Paired reports and visual evidence

- [x] 2.1 Add the host-only comparison runner and CTest coverage. Verify 150 predictions, 363 matched score rows, named regions, one unscored cut and cold-start equality on (4,6).
- [x] 2.2 Add optional P6 panels. Check all 50 layouts and pixel differences against predictions and scores, identical CSV with and without export, and nonzero failures for invalid options, missing arguments and unwritable outputs.
- [x] 2.3 Document reproduction commands, panel order and score aggregation. Generate two reports and compare normalized CSV and panel digests. Publish per-scene and protected-region deltas with the largest gains and regressions.
- [x] 2.4 Inspect matched panels for odd shifts, HUD, crossing, occlusion and worst cases. Record the decision in the roadmap against the predeclared criteria, including inconclusive outcomes. Keep Vulkan synthesis pending.

## 3. Integration

- [x] 3.1 Run `docker compose run --rm --build dev`. Confirm strict OpenSpec validation, comparison CTests, unchanged protocols 1–5, workload reports and installed consumer. Label all evidence synthetic and separate it from console measurements.
