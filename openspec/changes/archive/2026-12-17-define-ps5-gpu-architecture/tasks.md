# Tasks

## 1. Pipeline model

- [x] 1.1 Map motion, visibility, reconstruction and presentation in `docs/ps5-architecture.md`. Trace every buffer to an owner and last consumer, including reset, late completion and reuse.
- [x] 1.2 Add the test-only C99 workload estimator and document its formulas and reproduction command. Check full, half and hierarchical counts in CTest against hand calculations for 64×48 and 127×73.
- [x] 1.3 Add lifetime and logical traffic accounting. Test serial and overlapping slots, shared history, disabled diagnostics, padded strides, zero dimensions, zero slots, short rows and arithmetic overflow. Document excluded costs.
- [x] 1.4 Generate the synthetic 720p, 1080p and 2160p comparison. Verify two identical reports covering all nine combinations without Vulkan and publish the assumptions with the table.

## 2. Architecture decision

- [x] 2.1 Set provisional work and memory budgets per extent. Explain the rendering and composition time reserved in each scheduling assumption and mark unknown headroom explicitly. Check that no slot interval is reported as available GPU time.
- [x] 2.2 Document separate console probes for Wave32, LDS, FP16 and register pressure with controls, fallback variants and measurement fields. Include concurrent versus real-only pacing and latency. Label every untested configuration unverified.
- [x] 2.3 Recommend which Hybrid passes to retain, simplify or defer using the estimates and planned HUD, occlusion, cut and translation checks. Record the decision in the roadmap without applying the pending Vulkan change.

## 3. Integration

- [x] 3.1 Run `docker compose run --rm --build dev` and confirm strict OpenSpec validation, estimator tests, unchanged CPU protocols and installed consumer success without graphics dependencies.
- [x] 3.2 Run `docker compose run --rm --build vulkan` and confirm the existing pixel and motion suites still pass on software Vulkan. Report host results separately from any console evidence.
