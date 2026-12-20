# Tasks

## 1. Offscreen test and baseline kernels

- [x] 1.1 Add the opt-in CMake target, shader build and Vulkan dispatch/readback harness under `tests/`. Register it with CTest, verify the default configuration needs no Vulkan SDK and document the enabled build and device diagnostics.
- [x] 1.2 Implement copy and RGB8 blend. Compare against the C baselines on all 50 eligible protocol 5 pairs and check the odd-sum control, output packing, padded 127×73 layout and rejection of a short stride or range.

## 2. Half-pixel reconstruction

- [x] 2.1 Implement reconstruction with supplied displacement and a footprint mask. Compare with the CPU reference on all eligible pairs and check known rounding, signed offsets, reversed endpoints, borders, corners and padded dispatches in CTest.
- [x] 2.2 Verify that a deliberately mismatched result produces a failing test and reports the first kernel, case, location and expected and actual values.

## 3. Integration checks

- [x] 3.1 Run `pnpm run spec:check` and the default host checks. Run the documented Vulkan parity command with synchronization validation on a named software implementation, and record the case counts, byte comparison results and validation status.

## Workflow follow-up

- Run the parity test on a named physical GPU before collecting performance data. Use that evidence to plan motion estimation and Hybrid synthesis. Evaluate PS5 compatibility and real-time playback on suitable hardware.
