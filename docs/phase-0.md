# Phase 0 — Feasibility and prototype architecture

**Decision, 2026-12-16.** Start with a deterministic host laboratory and
run a small console feasibility investigation in parallel as access permits.
Keep the existing C99 planner stable. Defer the production algorithm and
public renderer ABI until experiments identify the necessary resources.
See the [technology review](technology-review.md) for source revisions,
alternative implementations and license boundaries.

## Baseline and audit

At `dceac6d`, `docker compose run --rm --build dev` passed strict OpenSpec
validation (one spec), Release tests `planner` and `minimal`, installation
and the separate C++11 `installed_sdk` test. This was an incremental Linux
host run with synthetic descriptors. No pixels or hardware were tested.

| Existing boundary | Strength | Gap before rendering |
| --- | --- | --- |
| [Planner](../src/plan.c) and [spec](../openspec/specs/frame-planning/spec.md) | Stateless validation, output preserved on errors, overflow-safe integer midpoint, resize and explicit reset | No scene detection, gap limit or scheduling. The caller must choose resets. A non-null pointer establishes presence only. |
| [C interface](../include/openframe/openframe.h) | C++ linkage, borrowed handles and version check | Version 1 has no descriptor byte size or extension mechanism. No format, transfer, view, jitter, depth convention, vector scale, device or readiness information. A richer path cannot yet imply usable data. |
| [CMake](../CMakeLists.txt) and [checks](../cmake/check.cmake) | Standalone static library and external installed consumer | The example checks success codes. The consumer covers startup. Neither verifies pixel results or asynchronous lifetime. Installation reuses a prefix, so check a clean prefix before shipping packaging changes. |
| [Compose](../compose.yaml) and [CI](../.github/workflows/ci.yml) | Read-only inputs, separate Linux build volume, native and Docker jobs | New top-level inputs need mounts. Keep the laboratory under the existing tests mount and write outputs only to the build tree. |

No functional planner defect was identified in this review. Preserve the
[integration contract](integration.md), including error precedence on resize
and the rule against feeding generated frames back into history.

## First prototype

1. **Laboratory, test target only.** Generate synthetic 60 Hz reference
   frames, withhold odd indices and call the planner on even endpoints.
   Keep reference images, scene metadata and masks private to the scorer.
   Compare repeat, equal blend and a small global motion baseline. Save
   exact error counts and optional images for inspection. Keep the tool
   out of installed targets and downstream builds.
2. **CPU reference.** Add a private synchronous function over read-only
   image views and caller-owned output and scratch space. Validate extent,
   stride, byte range and format before writing. Start with one pair at a
   time. Allocate once per configuration. Use integer fixtures to catch
   direction, rounding, border and channel errors. Replace global motion
   with local search only after the comparison works.
3. **GPU experiment.** Give a backend the same fixtures and an explicit
   output. Start with an integer copy and blend. Keep command recording
   separate from submission and presentation. One context per view owns
   its history, pipelines and bounded scratch ring. The adapter owns input
   and output resources and keeps them alive through completion. Require a
   ready dependency, explicit transitions, a completion signal and a reset
   on incompatible changes. Never recycle a slot still in flight.
4. **Integration after evidence.** Retain v1. Introduce separately versioned,
   size-checked C descriptors when there is a renderer consumer. Intersect
   validated pair inputs with backend capabilities. Level 1 needs only
   timed color. Level 2 adds interpreted depth, Level 3 scaled motion and
   transforms, Level 4 jitter, exposure, masks, UI and other native metadata.
   Downgrade missing optional inputs with a recorded reason. Reject malformed
   required data. Reset history on cuts and resize. On uncertain motion or
   a missed deadline, record the fallback and preserve the real frame.
   Keep upscaling and UI composition independently switchable.

Prefer HLSL through [DXC to SPIR-V](https://github.com/microsoft/DirectXShaderCompiler/blob/main/docs/SPIR-V.rst)
for FidelityFX experiments. Test GLSL with glslang for a small control.
[glslang deprecates its HLSL frontend](https://github.com/KhronosGroup/glslang),
so a pinned legacy path is useful for reproduction only. Check SPIR-V,
bindings, formats and workgroup limits. Use [Khronos samples](https://github.com/KhronosGroup/Vulkan-Samples/tree/7cb24aacfb6e8a8a4f65f7ff8731cb9e9ea707ec)
and [synchronization examples](https://docs.vulkan.org/guide/latest/synchronization_examples.html)
as references. Run validation layers and software Vulkan for correctness,
then inspect PC GPU dispatches in RenderDoc. Use supported
[timestamp queries](https://docs.vulkan.org/samples/latest/samples/api/timestamp_queries/README.html)
for GPU time, checking queue support, valid bits and timestamp period.

## Timing and quality decisions

Simulation ticks advance game state. Rendered frames sample that state.
Presented frames include repeats and generated images. Count each separately.
At 30 rendered FPS the ideal source interval is 33.33 ms. At 60 presentations/s
the slot spacing is 16.67 ms. These are arithmetic intervals. The GPU also
has to render, transfer and compose within the available schedule.

For a pair A and B, the midpoint belongs at A + 16.67 ms in source time.
Two-sided interpolation needs B, nominally available at A + 33.33 ms
assuming zero render delay. This implies 16.67 ms of lookahead relative to
the midpoint in that model. Actual added input-to-display latency depends on
render completion, queueing and scanout. Measure against the same real-only
renderer. A causal extrapolator can avoid waiting for B but risks prediction
errors on reversals and cuts. Test it separately if latency dominates.

| Risk | Small experiment | Decision rule |
| --- | --- | --- |
| Wrong motion or misleading means | Withhold midpoints in static, pan, diagonal, HUD and cut scenes. Then add displacements of 0, 4, 16, 32 and 64 pixels per input pair on larger images, crossing layers and disocclusions. | Require exact static pixels, no cross-cut synthesis and exact recovery on the known in-range translation control. Compare per-scene and worst-region error to all baselines. Reject a gain that hides HUD damage. |
| Ghosting, flicker and false resets | Add rotation, parallax, foliage, particles, transparent edges, reflections, flashing lights and animated text. Compare midpoint-grid search, bidirectional consistency and zero-motion candidates one change at a time. | Report changed HUD pixels, missed cuts, false resets, rejection coverage and successive residual changes. Inspect blinded playback and worst crops. Keep PSNR, SSIM and later LPIPS secondary to exact controls and visible regressions. |
| Timing instability | Replay uniform and jittered intervals, missing frames, pauses and resizes. Log source ID, readiness, submission, completion and actual display time where available. | Require monotonic presentation, bounded queue depth and zero stale history. Count missed slots and repeated frames. Skip late candidates. Test 40→80, 45→90, 50→100 and 60→120 only with suitable display modes. |
| Insufficient headroom | Compare half/full flow resolution, one/two directions and serial/overlapped dispatch at fixed content. Record peak live bytes including history and swapchain. | Compare p50/p95/p99 GPU and display intervals against real-only runs. Require measured headroom under concurrent rendering before enabling a mode. Test VRR and low-framerate compensation separately. |

## Early console probe

Use only an authorized standalone application drawing its own patterns.
Record hardware model, system version, toolchain and driver revisions,
display mode, resolution and test build. Track Base, Slim and Pro separately.
All remain **unverified**. Stop at the first unmet prerequisite and keep
the PC laboratory usable.

1. Verify rights to build and distribute each component. Check that a
   permitted application can create a device, enumerate queue, format,
   subgroup and timing capabilities, and present a solid color. Keep any
   restricted integration outside the public repository.
2. Compile a small compute shader, bind a numbered checkerboard, dispatch
   on a non-multiple extent such as 127×73, barrier and read back. Require
   byte equality with CPU copy and integer blend, including edge pixels.
   Test additional storage formats and subgroup operations independently.
3. Alternate numbered real and synthetic frames with fences and bounded
   buffering. Exercise reset, resize and forced lateness. Check order and
   stale data using readback and observed display output. A present call
   alone cannot establish scanout.
4. After warm-up, record at least 1,000 intervals per mode with and without
   interpolation. Report misses, queue depth, GPU percentiles where supported,
   peak memory and external input-to-photon measurements when available.
   Label missing signals unavailable. Advance only the tested configuration.

## Revised roadmap

See the [current roadmap](roadmap.md) for phase status and exit criteria.
The prototype choices above record the original investigation. See the
[PS5 GPU architecture review](ps5-architecture.md) for the synthetic comparison.
