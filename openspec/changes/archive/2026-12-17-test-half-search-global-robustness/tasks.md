# Tasks

## 1. Synthetic motion and exposure

- [x] 1.1 Add deterministic padded texture rendering and cases 1–8. Verify signed endpoint translations, exact static and even controls, and hand-calculated half-pixel horizontal, vertical and diagonal reference samples in C.
- [x] 1.2 Add cases 9–12 with both exposure signs. Test midpoint offsets, rounding, zero clipping at ±16 and nonzero clipping at ±96. Document fixture coordinates and exposure units in docs/scaled-motion.md.
- [x] 1.3 Add cases 13–16 and document both phases. Verify checkerboard cancellation, aligned and straddling stripe averages and partial 2×2 edges against hand-checked values.

## 2. Paired Half Search recovery

- [x] 2.1 Reuse a single Half Search local field across both global scales. Test known full-size winners, compensated exposure on unsaturated controls, even reduced output vectors, common support and ties. Verify changing withheld data leaves estimates and predictions unchanged.
- [x] 2.2 Compare both reconstructions in C. Verify unchanged stationary and local outputs, actual global rescue, bilateral and one-sided footprints, unreliable ties and repeat-A fallback. Reject invalid storage or timing before writing outputs.
- [x] 2.3 Add per-case motion, exposure, clipping and sampling diagnostics. Reconcile transition and region counts, signed gains, losses and equal-error pixels with direct frame scores. Test changed RGB with equal error and deterministic worst-case ordering.

## 3. Reproduction and decision

- [x] 3.1 Add --stress-half-global and document routine and --720p commands. Use CTest to check all 32 routine pairs twice, unknown options before scores, unchanged existing reports and stable crop selection.
- [x] 3.2 Run the 16 explicit 720p pairs and compare with both routine extents. Publish per-case results and worst regressions in docs/scaled-motion.md. Identify unused global estimates separately from visible differences and update docs/roadmap.md with an advance or hold decision and remaining limitations.

## 4. Integration

- [x] 4.1 Run docker compose run --rm --build dev and confirm strict OpenSpec validation, existing host protocols, stress tests and installed SDK consumption with Vulkan optional.
