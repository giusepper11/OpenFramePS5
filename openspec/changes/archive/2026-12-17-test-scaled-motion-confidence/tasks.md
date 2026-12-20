# Tasks

## 1. Variable-size CPU controls

- [x] 1.1 Add private image views and reusable scratch. Verify invalid dimensions, timestamps, strides, ranges and overflow leave outputs unchanged. Test padded rows and guard bytes.
- [x] 1.2 Generalize sampling and motion bounds while preserving existing policy math. Check 64×48 predictions and diagnostics against the established comparison and independently enumerate support at partial edges.
- [x] 1.3 Add native-size controls at 127×73 and 320×180. Check 40 coarse and 160 output blocks at 127×73, all active pixels, exact static and even translations, empty support, fallback and masked-reference isolation.

## 2. Parallax diagnosis

- [x] 2.1 Reproduce the original and mirrored 64×48 target 5 in CTest. Verify inherited shifts, support and layer SAE against the design table, including the +8,306 original regression.
- [x] 2.2 Generate independent parallax, HUD and occlusion fixtures at both routine extents with documented textures, phases and horizontal reflections. Check mask coverage, orientation and disjoint foreground/background totals.
- [x] 2.3 Compare half, original, corrected and veto-only predictions. Verify each layer delta and block decision against direct scoring. Inject one background loss amid a pooled improvement and confirm it is flagged.

## 3. Reports and validation

- [x] 3.1 Add a host runner with optional aligned crops and reproduction commands. Check identical scores across repeat runs, lossless pixels, deterministic worst-region selection, invalid options and output failures.
- [x] 3.2 Run the separate 1280×720 comparison. Publish per-extent scores, protected-region changes and worst crops alongside the smaller cases. Record remaining losses and the next decision in the roadmap without applying Vulkan synthesis.
- [x] 3.3 Run `docker compose run --rm --build dev` and verify strict OpenSpec validation, new CTests, unchanged original reports and panel digests, workload tests and installed consumer. Label all results synthetic and separate from console measurements.
