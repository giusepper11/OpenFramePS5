# Tasks

## 1. Synthetic reference and planner boundary

- [x] 1.1 Register a private C99 test target under top-level `BUILD_TESTING` and verify CTest discovers it alongside the existing planner and example.
- [x] 1.2 Generate the six protocol 1 scenes under `tests/quality/`. Add C tests for fixed RGB samples, translation direction, 44 HUD pixels and the transition at index 3.
- [x] 1.3 Feed only even endpoints to the planner. Test startup, all three pair indices, the 49999/50000 microsecond rounding case, cut reset, recovery and failure on unexpected plans.
- [x] 1.4 Document the synthetic fixtures and index convention in the laboratory guide. Check its timestamps against the C tests.

## 2. Baselines and scoring

- [x] 2.1 Add private repeat and blend methods. Test byte-exact static output, 0/255 rounding, 255/255 overflow safety and unchanged inputs.
- [x] 2.2 Add bounded global motion compensation. Test zero-motion ties, direction, clamped borders and exact interior recovery for all translation controls, including nonzero errors for repeat and blend.
- [x] 2.3 Implement full, interior and HUD metrics. Test channel counts, a single error of 3, maximum contrast, invalid dimensions and empty or out-of-range regions.
- [x] 2.4 Prove reference isolation in a repeatable test by changing only the withheld answer and checking identical predictions with different scores. Document the search limits and metric units alongside these controls.

## 3. Reports and visual evidence

- [x] 3.1 Add the CSV runner and a CTest comparison of two runs. Check the header, ordering, 17 scored pairs, 51 predictions, 112 data rows and one unscored reset with no cross-cut prediction.
- [x] 3.2 Add optional P6 exports into a build directory. Test dimensions, representative pixels, difference values, absence of reset images and identical CSV with and without export.
- [x] 3.3 Test nonzero exit and diagnostics for unknown options, missing directory arguments and an invalid output destination such as a regular file used as a directory.
- [x] 3.4 Link the guide from the README and verify its native and container commands, CSV interpretation and visual comparison on a translated edge and the HUD. Label results synthetic and host-only.

## 4. Integration checks

- [x] 4.1 Run `pnpm run spec:check` and `docker compose run --rm --build dev`. Confirm strict validation, laboratory checks, original tests and the installed C++ consumer pass with read-only sources.
- [x] 4.2 Verify a fresh `BUILD_TESTING=OFF` build omits the laboratory and a clean install contains only the existing SDK deliverables.
- [x] 4.3 Compare normalized CSV from two available host toolchains and record any unavailable platforms separately. No console run is required for this change.
