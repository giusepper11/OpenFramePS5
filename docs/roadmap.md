# OpenFramePS5 roadmap

## v0.1.1 experimental preview

The [v0.1.0 measurements](../openspec/changes/migrate-viewers-embedded-fg/results.md)
cover one PS5 tour per viewer with 1080p processing and 4K SDR presentation.
The patch adds repeat-run analysis and keeps the SDK API and rendering path
unchanged. No speedup is claimed.

| Check | Results and follow-up work |
| --- | --- |
| Host regression | Synthetic trace tests, C tests, installed consumers and strict spec validation passed with `docker compose run --rm --build dev`. |
| Console repeatability | [Three tours per viewer completed](ps5-repeatability.md) with no measured intervals above 25 ms. Sponza midpoint metrics varied slightly. |
| Sponza interaction | [Manual verification](../openspec/changes/add-sponza-homebrew/tasks.md) of camera movement, tour, FG toggle and exit remains open. The timed tours suppress manual input. |
| Memory coverage | [Viewer telemetry](ps5-repeatability.md#timing-and-memory) covers all six launches. The separate [retail memory task](../openspec/changes/characterize-ps5-memory-budget/tasks.md) requires a manual session with operator context. |
| Spec maintenance | Review completed changes in dependency order, reconcile overlapping requirements, update links to moved reports and validate the archived tree. |

## Next experiment

For v0.2.0, compare the current single-fence submission with an overlapping
implementation. Alternate runs under the same conditions. Check image
equivalence, reset handling and missed flips before interpreting changes
in sample-to-flip time. Controller and panel latency require separate
instrumentation. Further work includes motion quality, a playable adapter
and evaluation of 120 Hz and VRR on compatible hardware.

## Historical native FSR 3.1 release plan

PS5 is the sole deployment target. The installed v1 planner selects
resources and a candidate timestamp. It cannot render or present frames.

1. Audit the [AMD sources](technology-review.md) and isolate optional
   build inputs. Keep the portable C99 package independently usable.
2. Test an installed C and C++ adapter contract for bypass, upscaling,
   Native AA, standalone Frame Generation (FG) and combined operation.
3. Freeze synthetic AMD host references and run the [console probe](phase-0.md#early-console-probe)
   on named hardware. Verify bindings, formats, subgroup operations,
   barriers and readback before relying on a native pipeline.
4. Compare native temporal reconstruction, optical flow and interpolation
   with those references. Test both external and SDK-upscaled real images.
5. Verify scheduling, HUD composition and fallback with a game adapter.
   Record SDK, adapter, game build, console and display configuration.
   Compare frame intervals, missed slots, rates, latency, GPU cost, peak
   storage and artifacts against real-only playback. Audit distribution.

[Drift Gate v1](drift-gate.md) records playback on Slim 13.60 for the
fixed FP32 profile. Base, Pro, other games and 120 Hz remain unverified.

## Historical color-only research

The following synthetic host results and original phases remain available
for comparison. Custom search budgets and pruning do not gate the port.


**Keep half search as the local baseline and hold inheritance.**
The [paired policy experiment](scaled-motion.md#policy-comparison)
reduced 24 background regressions to one under policy C but increased
foreground error in 16 cases. All three restrictions lost foreground
quality. Half search had the lowest total error and still needs
background scrutiny. Retain original, full search, the Hybrid CPU oracle
and the existing Vulkan kernel and motion controls.

- **Hold reduced global scoring.** The [Half Search stress comparison](scaled-motion.md#half-search-global-stress-results)
  lost reliable recovery in six odd-motion cases at each extent. Both
  scales rejected saturated and periodic cases. Retain full scoring as
  the quality control. Only reduced scoring meets the estimated
  [global budget](ps5-architecture.md#policy-workloads). Recovery within
  budget remains open. Synthetic host scores establish neither game
  quality nor PS5 performance.
- **Hold certified sparse scoring.** The [paired CPU study](scaled-motion.md#sparse-results-by-pair)
  passed the [comparison, local work and peak limits](ps5-architecture.md#sparse-global-comparison-budget)
  on both seeds. Every certified acceptance matched full scoring and
  all six odd-motion regressions recovered at each extent. The rescue,
  frame and regional quality gates failed. Each seed missed 35,584
  rescues in 320×180 parallax and another 24 on isolated markers across
  three sizes. Keep direct sampling diagnostic and full scoring as the
  control.
- **Hold both progressive schedules.** The [138 synthetic pairs](scaled-motion.md#progressive-results-by-pair)
  matched full decisions, accepted estimates, recovery routes and RGB
  exactly. Both fit the modeled [block and peak limits](ps5-architecture.md#progressive-scoring-envelope).
  Uniform exceeded 30% of full comparisons on 15 pairs and full logical
  traffic on four. Extrema-first reduced traffic on every pair and used
  6.929% of full comparisons on average at 720p, with a 23.716% maximum.
  Three rejected 127×73 parallax pairs still exceeded the comparison
  limit. Keep full scoring as the reference.
- **Hold confidence-bounded pruning.** The [synthetic comparison](scaled-motion.md#confidence-pruning-results)
  preserved decisions, accepted estimates, routes and RGB on all 141
  pairs. All 138 frozen pairs met the 30% comparison and lower traffic
  requirements. The bound saved work on 22 pairs and increased none.
  The planted late winner also passed. Both positive ties exceeded the
  comparison limit by 1,583,572 visits each and used 158,141,912 logical
  bytes against 80,107,064 for full. Block candidates and peak storage
  remain within the published limits. Investigate positive ambiguity
  before parallel batches. No PS5 throughput has been measured.
- Retire the unimplemented 64×48 Vulkan Hybrid proposal. Keep the
  [parity design and controls](vulkan-compute.md#hybrid-scope-review)
  for future reference. Select a scalable CPU path before porting its
  synthesis stages. Device validation remains outstanding for synthesis.

Protocol numbers identify lab datasets and methods independently of phases.

| Phase | Evidence needed to advance |
| --- | --- |
| 0 · Feasibility | [Planner audit](phase-0.md) and [technology review](technology-review.md). |
| 1 · Host lab | [Repeatable synthetic scenes](quality-lab.md), withheld midpoints, scores and exports. |
| 2 · CPU reference | [Hybrid comparison](phase-5.md) with local motion, visibility, fallback and history controls. |
| 3 · Initial GPU checks | [Kernel and motion parity](vulkan-compute.md) on software and physical host devices with synchronization validation. |
| 4 · PS5 GPU architecture | [Compare candidate pipelines](ps5-architecture.md), resource estimates and measurement plans. Identify global recovery that fits the comparison budget. |
| 5 · Scalable synthesis | Test selected passes on larger inputs. Check bounds, history, quality and memory growth against the reference. Explain intentional differences. |
| 6 · Optical flow | Compare hierarchical and bidirectional variants on identical inputs. Record cost, occlusion errors, HUD damage and fallback rates. |
| 7 · Console integration | Reproduce the console probe on a named configuration, then verify resource ownership, synchronization and recovery under concurrent rendering. |
| 8 · Color-only 30 → 60 | Demonstrate sustained playback on PS5. Compare missed slots, added latency and image quality with real-only rendering. |
| 9 · Pacing | Test queue depth, late frames and resets under load. Evaluate VRR and other rates only on supported display modes. |
| 10 · Adapters and SDK | Verify an adapter, packaging, licensing, C/C++ compatibility and the measured support matrix. |
