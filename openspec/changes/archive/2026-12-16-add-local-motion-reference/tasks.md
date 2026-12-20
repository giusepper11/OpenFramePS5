# Tasks

## 1. Preserve the comparison baseline

- [x] 1.1 Pin protocol 1 in the existing CLI test. Verify the LF-normalized CSV digest, original 153 filenames and binary image digest from the design using only generated test outputs.
- [x] 1.2 Document the Phase 1 reticle and ring measurements in the lab guide. Add a C control that reproduces the 28 and 48 changed pixels and per-target ring sums from the existing global method.

## 2. Add visibility and motion controls

- [x] 2.1 Implement the split and occluder fixtures behind private scene selection. Test signed motion, rectangle coordinates, edges and background RGB at indices 0 through 6. Confirm default scene enumeration remains unchanged.
- [x] 2.2 Extend scoring with ring, upper, lower, foreground and two visibility masks. Test disjointness, channel counts and A/B orientation against independent projections. Verify a one-channel mutation changes only the applicable scores.
- [x] 2.3 Document the fixture geometry and computed visibility in the lab guide. Check the documented index 3 bounds against the C controls.

## 3. Implement the private CPU reference

- [x] 3.1 Add synchronous RGB8 views and reusable workspace under the existing top-level test guard. Test padded rows, short spans, invalid format, null storage, overlap, overflow, invalid times and insufficient scratch with sentinel outputs unchanged on rejection.
- [x] 3.2 Implement deterministic midpoint block search. Test both signs, exact support threshold, tie order, clipped edge blocks and opposite motion in the two halves.
- [x] 3.3 Implement stationary, matched, single-source and repeated-pixel fallback choices. Verify all five decisions using hand-checkable inputs, including a black-to-white pair, off-center stationary detail and one-sided borders.
- [x] 3.4 Run held-out controls in C. Require unchanged inputs, exact static and translation interiors, exact split interiors, zero reticle damage and lower local ring and full-frame SAE than global motion on every HUD target.
- [x] 3.5 Verify prediction and decision isolation across reordered calls, changed references and changed masks. Document the limits of exact matching with repeated texture and out-of-range motion examples and check their fallback counts.

## 4. Expose protocol 2 and diagnostics

- [x] 4.1 Add protocol selection and versioned reports. Test both option orders, missing, repeated and unsupported values, separate file prefixes, 23 scored pairs, 92 predictions, 269 data rows and a single unscored cut reset followed by normal recovery.
- [x] 4.2 Export predictions, absolute errors and decision maps. Test 276 PPMs, byte parity of shared baseline images, identical CSV with and without export, counts against all 23 maps and failures on unwritable output.
- [x] 4.3 Extend the guide with verified commands, class colors, regional metrics and visual inspection of the reticle, ring, split and occlusion boundaries. Report original-scene and expanded results separately, including failures.

## 5. Verify integration

- [x] 5.1 Run `pnpm run spec:check` and `docker compose run --rm --build dev`. Confirm strict validation and all CTest targets including the installed consumer. Check a clean tests-disabled install omits the lab.
- [x] 5.2 Compare normalized reports and image hashes between GCC in Docker and native Clang when available. Record toolchains, any unavailable checks and synthetic host scope. No PS5 measurement is required.
