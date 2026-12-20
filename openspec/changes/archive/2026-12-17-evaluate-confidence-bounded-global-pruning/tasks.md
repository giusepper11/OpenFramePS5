# Tasks

## 1. Isolate confidence-bounded pruning

- [x] 1.1 Capture prior scaled, progressive, sparse and workload reports and six crop selections. Add a separate extrema-first pruning policy in the quality lab. Verify in C that the first shift always completes and the pilot, phases, tie order and final confidence test stay unchanged.
- [x] 1.2 Compare ordered partial-cost traces against an independent full ranking in C. Cover 9S, 11S and 2S with adjacent integer values, a late 9S winner after a 12S leader, positive ties, a moving median and unique and duplicate zeros. Document the proof and rejected diagnostics in docs/scaled-motion.md.

## 2. Validate paired evidence

- [x] 2.1 Implement the three 127×73 adversarial controls. Independently verify the planted pilot, expensive first full score, later reliable zero displacement and both analytic positive ties. Document fixture generation and reference pixels.
- [x] 2.2 Integrate both extrema paths with the independent full control and shared Half Search field. Test oracle isolation, invalid storage and timestamps before writes, accepted scores, every route and RGB byte, hidden missed rescues and fallback.
- [x] 2.3 Report cap-only stops, leader changes, pilot rank, phase counts, depth and positive ambiguity opportunities. Reconcile visits and signed traffic differences with the existing model in C, including the pilot plus 289N case. Document counters and their limits.

## 3. Measure and decide

- [x] 3.1 Add --compare-confidence-pruning to openframe_scaled_motion. Use CTest to verify identical repeated reports for 92 frozen pairs plus three distinct controls, incompatible flags before scores and unchanged legacy modes. Document commands including separate --720p selection.
- [x] 3.2 Compare two explicit 46-pair 720p reports. Publish all 138 paired results, per-extent mean, p95, maximum, individual overruns and changes at L4m, L9n and L9m in docs/scaled-motion.md. Report adversarial results separately and record parity, comparison, traffic, block and peak decisions in docs/roadmap.md.

## 4. Integration

- [x] 4.1 Run docker compose run --rm --build dev. Verify strict specs, host tests, installed SDK consumption and byte-identical pre-change reports and crops.
