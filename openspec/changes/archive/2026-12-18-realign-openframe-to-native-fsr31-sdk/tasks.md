# Tasks

## 1. Establish the release baseline

- [x] 1.1 Update README, roadmap, architecture and technology review to prioritize the native port. Check that each entry point distinguishes planned modes, current planner behavior and historical host evidence.
- [x] 1.2 Verify AMD's release tag, commit and classic component headers against the latest public 3.1 line. Publish a dependency manifest covering both effects, optical flow, shared includes, tools, modifications and redistribution decisions. Verify each selected file's hash and notices.
- [x] 1.3 Stage reviewed upstream inputs behind an optional build target. Document acquisition and test absent, mismatched and valid sources. Confirm the default install needs no AMD or console tools.

## 2. Deliver the adapter contract on the host

- [x] 2.1 Add versioned C descriptors, statuses and capability queries alongside v1. Document mode requirements and test unsupported native features, version mismatches and unchanged planner behavior in C.
- [x] 2.2 Implement mode validation and metadata conversion. Test all five modes, missing buffers, invalid formats, extents, timing, camera data and synchronization. Assert no recording, output mutation or history advance on rejection.
- [x] 2.3 Implement per-view lifecycle and completion handling. Use a recording backend to test readiness, reset, resize, mode switches, interleaved views, in-flight destruction and partial failures. Document resource ownership.
- [x] 2.4 Install a public adapter template with setup, submission, fallback and teardown examples. Build external C99 and C++ consumers against the install. Keep Docker inputs current and run docker compose run --rm --build dev.

## 3. Establish comparison and native feasibility

- [x] 3.1a Generate reproducible HLSL permutations for the audited classic passes. Record compiler, options, bindings and hashes. Test clean rebuilds and invalid inputs. Document reproduction.
- [x] 3.1b Implement an optional offscreen Vulkan reference backend. Verify module integrity, reflected bindings and device capabilities. Exercise dispatch, barriers and readback with pinned AMD shaders and test rejection of incompatible inputs.

- [x] 3.1 Build an optional host reference runner using the pinned AMD effects. Freeze synthetic inputs, per-pass tolerances, masks and frame identities. Verify repeated runs and deliberate out-of-tolerance failures. Document reproduction.
- [x] 3.2a Target RADV Vulkan 1.4 with Vulkan 1.2 shaders. Implement Synchronization2 and legacy fallback. Verify selection and identical compute readback on the host and cross-compile the probe.
- [x] 3.2b Build the pinned RADV runtime and link the standalone PS5 probe application. Verify archive provenance, entry point and imports. Document reproduction and the remaining console checks.
- [x] 3.2c Stage the local RADV application for ShadowMount Plus. Check eboot.bin, title metadata and the runtime companion. Document the PS5 Slim 13.60 test and distinguish staging from hardware verification.
- [x] 3.2 Implement a minimal native backend probe. Document toolchain requirements and verify shader compilation, reflected bindings and required format and subgroup capabilities against the port inventory.
- [x] 3.3 On PS5, run a known texture through compute, barriers, completion and readback. Record expected and observed bytes, queue and display access, available timestamps and missing features on a named configuration.

## 4. Port the AMD effects

- [x] 4.1 Implement native allocation, resource binding, transitions and pipeline creation. Check pass layouts against the source manifest and test cleanup after injected allocation and compilation failures.
- [x] 4.2 Port temporal upscaling and Native AA. Document jitter, masks, exposure and depth handling. Compare recorded pass order and constants with the host reference for equal and unequal extents.
- [x] 4.3 On PS5, compare upscaling and Native AA outputs against the frozen reference across camera motion, resets, thin geometry and disocclusions. Record error and peak allocation by mode.
- [x] 4.4 Port AMD optical flow and scene detection. Document intermediate formats and verify pipeline bindings and pyramid extents against host traces.
- [x] 4.5 Port FG preparation and interpolation for external and SDK-upscaled real frames. Test dispatch traces for real-only history, single preparation and no duplicate upscale. Document the external image contract.
- [x] 4.6 On PS5, compare optical flow, cut decisions and intermediate images for both FG paths against the frozen reference. Report deviations and reject modes outside tolerance.
- [x] 4.7 Synchronize scene divergence reductions. Verify normalized histograms on host and PS5, audit the replacement reference against the rejected capture and repeat both FG comparisons with unchanged tolerances.

## 5. Integrate presentation and qualify distribution

- [x] 5.1 Implement bounded scheduling, game presentation callbacks and HUD composition. Document outcomes and test synthetic clock traces for missed deadlines, failed work, resets, exact ordering and single overlay composition.
- [x] 5.2 On PS5, verify resource retirement, real-frame fallback and HUD placement during concurrent rendering. Record display order, missed slots and queue depth across resets and mode switches.
- [x] 5.3 Integrate one game adapter outside the SDK using only the installed public contract. Document per-game mappings and demonstrate independent mode selection and bypass without core edits.
- [x] 5.4 On PS5, compare enabled modes with real-only playback on the identified game build. Publish frame intervals, rendered and displayed rates, latency, GPU costs, memory, artifacts and missed slots. Mark unmeasured configurations unverified.
- [x] 5.5 Rebuild the distribution from documented inputs. Inspect packaged files and notices against the manifest, rerun strict specs and host tests in Docker and verify clean installed consumers and native adapter linkage.
