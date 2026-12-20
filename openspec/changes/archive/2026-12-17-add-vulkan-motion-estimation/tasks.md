# Tasks

## 1. Hybrid CPU reference

- [x] 1.1 Expose block motion records from the Robust estimator used by Hybrid. Extend the C tests to verify signed odd shifts, clipped supports, equal-cost runner-up and tie count, and the strong, weak and ambiguous threshold boundaries.
- [x] 1.2 Expose the compensated Hybrid candidate scores and global summary from the existing search. Extend the C tests to verify signed exposure, lower median, ranking with ties, and the unique zero-cost reliability exception. Run the existing Hybrid and protocol 5 regressions to check predictions, diagnostics and export bytes.

## 2. Vulkan passes and readback

- [x] 2.1 Add motion mode to the opt-in Vulkan target with packed endpoint storage and guarded output ranges. Verify that valid padded inputs are accepted and unsupported extents, short strides and short input or output ranges leave sentinels intact. Run the existing kernel parity tests to exercise the shared runner.
- [x] 2.2 Dispatch the 8×8 block search and read its records back through the existing transfer and fence path. Check all 48 block records on signed translation, full tie and confidence controls against the C estimator.
- [x] 2.3 Dispatch compensated global scoring and deterministic reduction in the same submission as block search. Add the compute-write to compute-read dependency and the final staging dependencies. Verify all 289 candidate records and the summary on median, signed exposure, tie and unique-match controls, with synchronization validation active.

## 3. Device suite and reproduction

- [x] 3.1 Register `vulkan_motion_parity` with synchronization validation. Run the shared fixture enumeration against both estimators and check the 2,400 block records, 14,450 global candidates, 50 summaries and one skipped cut. Check the padded, reversed and repeated-submission controls separately, including output guards.
- [x] 3.2 Register a motion mismatch test that perturbs one expected integer field. Verify the runner fails and reports the pass, pair, record location where applicable, field and both values. Keep the existing RGB mismatch test passing.
- [x] 3.3 Update `docs/vulkan-compute.md` with the motion passes, synthetic comparison scope, and Lavapipe and native RTX 3080 reproduction commands. Verify the documented CTest filter includes the motion parity and mismatch tests alongside the existing suite.

## 4. Integration verification

- [x] 4.1 Run `docker compose run --rm --build dev` for OpenSpec validation, CPU tests and the default SDK build. Confirm the Vulkan experiment remains opt-in and the existing protocol outputs pass their compatibility checks.
- [x] 4.2 Run `docker compose run --rm --build vulkan`. Verify the selected device is Mesa Lavapipe and that the full suite passes with exact motion parity and zero synchronization or other validation errors. Record the device, driver, validation layer, commands and synthetic counts in the Vulkan experiment documentation.
- [x] 4.3 Build the opt-in Vulkan target natively and run `ctest --test-dir build/vulkan -C Release -R '^vulkan_' -V --no-tests=error` on the NVIDIA GeForce RTX 3080. Verify the selected device, exact motion parity, mismatch test and zero synchronization or other validation errors. Record the device, driver, validation layer, commands and synthetic counts with the physical host results.
