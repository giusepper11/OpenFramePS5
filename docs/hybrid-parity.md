# Vulkan Hybrid parity reference

This records the withdrawn 64×48 design for an optional offscreen test.
Only [kernel and motion parity](vulkan-compute.md) have been demonstrated.
The [scope review](vulkan-compute.md#hybrid-scope-review) explains which
controls apply to a future scalable path. All inputs here are synthetic.

## Context

The Vulkan runner already records the Robust block search, compensated global scoring, and global reduction in a fenced submission. The CPU path in `tests/quality` runs Local, Adaptive, Robust, and then Hybrid. Local uses a separate motion search to establish exact correspondences and support for visibility. The shared Vulkan fixture loop currently skips the marked cut before calling the pair checker, while the CPU lab clears history there and at scene startup.

## Goals / Non-Goals

**Goals**

Chain GPU-produced motion into visibility and synthesis on the same queue. Preserve the CPU's integer arithmetic, stage order, and temporal eligibility. Compare intermediate visibility on focused controls and compare the final RGB and diagnostic labels against full Hybrid CPU.

**Non-Goals**

Keep the experiment at the CPU oracle's 64×48 extent with one submission in flight. Caller-managed queues and resources, a ring of in-flight slots, presentation, and performance work belong to later backend changes.

## Decisions

### Compute exact Local support separately from Robust confidence

Reuse the validated Robust and global dispatches and their record layouts. Add a separate 8×8 Local search over midpoint offsets `dx, dy ∈ [-4, 4]` and the same clipped interior per candidate. Compare `A(p−d)` with `B(p+d)`, rank by more exact RGB matches, lower absolute channel error, shorter squared offset, then ascending `dy, dx`. Support requires at least half the compared pixels to match. The resulting midpoint offsets and support feed visibility. The existing Robust search yields full endpoint displacements and confidence for later recovery. Substituting its records for Local support would change the visibility decision on ambiguous blocks.

### Keep the claim and reconstruction stages ordered

| GPU pass | Inputs and decisions |
| --- | --- |
| Local correspondence | Read the Local block field. Preserve stationary pixels and visit the remaining pixels' current block and eight neighbors in CPU order. Skip unsupported blocks and zero offsets. A moving sample is usable if its coordinate is in bounds and the two endpoints differ at that coordinate. Remember the first candidate with exactly one usable sample. When both samples are usable, unequal colors contribute no choice and the first exact match ends the search. That match writes A and B claim bits at the source coordinates with integer atomic OR. If there is no exact match, use the saved one-sided sample if available, or keep unwarped A. |
| Adaptive visibility and Robust fallback | Resolve Local fallback pixels using the completed claim map. Count all supported blocks in the clipped 5×5 neighborhood, including those with zero offset. Require at least two winning votes and `2 * winning_votes > total_supported`, both proposed coordinates in bounds, and exactly one claimed source. Choose the unclaimed sample. Retain all other Local decisions. For remaining fallbacks, apply Robust half-pixel recovery or unwarped blending and emit the original block confidence for every pixel. |
| Hybrid global reconstruction | Read the Robust result and the compensated global winner. For a reliable winner, reconsider `FALLBACK`, `BLENDED`, and qualifying periodic stationary pixels. Apply the footprint and residual rules below and write the post-global snapshot. |
| Hybrid finalization | Read the immutable post-global snapshot and stationary count. A unique zero displacement and a strict stationary majority enable bidirectional 3×3 patch revalidation of interior `KEPT` one-sided choices. This gate is independent of global reliability. Correct to the opposite unwarped endpoint when exactly one endpoint has moving support. Apply the eligible temporal tie rule and emit one final RGB word and diagnostic word per pixel. |

Use 8×8 pixel workgroups and a single writer for each output pixel. Use dispatch boundaries to make claims and stationary counts visible across workgroups. In the global pass, use integer `atomicAdd` on the cleared counter once per pixel whose post-global decision is `STATIONARY`. Compare the counter with the count of that label in the CPU `RECOVER_BORDER` snapshot. For the finalization control, hold the endpoints, unique zero winner, and an eligible one-sided patch fixed while varying an unrelated pixel in the snapshot to exercise 1,536 and 1,537 stationary labels. Only the latter enables revalidation. Retain intermediate snapshots for focused checks while keeping the final result on the GPU through all passes.

Keep arithmetic in signed or unsigned 32-bit integers as appropriate. Match complete half-pixel footprint checks, including last integer texels, and round a four-tap sample as `(sum + 2) / 4`. Robust's strong-block fallback retains fallback if either footprint is incomplete. Its complete pair must satisfy the CPU residual bound to replace fallback with resampling.

A periodic stationary pixel has the Robust labels `STATIONARY` and `AMBIGUOUS` and a reliable nonzero global displacement with zero cost and zero exposure. Replace it only when both footprints are complete and the residual is zero. Otherwise preserve its Robust RGB, decision and confidence and retain `KEPT`. For `FALLBACK` or `BLENDED`, average two accepted samples down. In a strong block the sum of absolute compensated residuals must be at most `12 * CHANNELS` to accept the pair. With exactly one complete footprint, clamp the signed doubled value `2×A + exposure` or `2×B − exposure` to `[0, 510]` before integer division. With neither footprint, retain the Robust result. Check `cue_loss` target 1 at (0,0), where only B is available and RGB (64,64,0) and all three labels must be preserved.

### Keep temporal metadata on the host and temporal selection on the GPU

Keep separate history records for the CPU oracle and the Vulkan sequence. Extend the shared fixture traversal to deliver scene startup, marked cut, and eligible-pair events, preserving existing pixel and motion parity counts. Drive these events from the existing fixture and planner metadata. Handle cuts before command recording, clear the sequence's prior record, and never feed predicted color into either endpoint.

Check continuity using host 64-bit microsecond arithmetic. Require the prior end time to equal the current A time, pair intervals to differ by at most one microsecond, and the previous reliable shift to be nonzero and in range. Pass the eligible shift and a validity flag to the shader. When the current global runner-up cost is zero, look up the prior shift in the current GPU candidate table. Zero compensated cost and zero exposure together imply zero raw cost on the same sample grid. This supplies the CPU's raw-fit check using the existing candidate records. Apply the temporal choice only to ambiguous stationary pixels with two complete, equal half-pixel samples.

For the exposure-only control, seed both test histories with a valid contiguous prior shift `(6,0)`. Fill A with RGB 128 and B with RGB 120 except for the top four rows, where both equal 128. Verify zero global runner-up cost, zero compensated cost and exposure −8 for the prior shift, and an ambiguous stationary pixel at (32,0) with two complete, equal samples. The output must contain zero `TEMPORAL` labels. Set B to 128 everywhere for the positive control with the same prior. The same pixel must receive `TEMPORAL` even though its RGB is unchanged.

After the fence and readback succeed, use the current GPU global winner and reliability to establish history for the next pair. A tied winner has false reliability, so evidence expires after use. An incompatible gap disqualifies the prior and the current pair can establish its own evidence. Keeping timing and lifetime on the host fits the current single-in-flight runner and avoids requiring shader 64-bit support or a persistent GPU history buffer.

### Reuse the offscreen storage and synchronization path

Use the existing Vulkan 1.0 runner and packed RGB8 words with independent input and output word strides. Use one diagnostic word per pixel with separate byte fields for the CPU decision, confidence, and source ordinals. Clear unused bits and retain padding sentinels. The Hybrid host entry receives format and endpoint timestamps alongside geometry and ranges. Validate RGB8, extent, strides, declared ranges, and a representable midpoint with increasing endpoint times before command recording or mutation of outputs or history. Check descriptor and workgroup limits before recording. For each invalid input, start with sentinel RGB, maps and metadata and a valid prior record. Compare the unchanged outputs and all prior fields on return.

Use the existing Vulkan 1.0 barrier and staging helpers. Zero the claim and stationary count ranges before each pair. Fill the sentinel ranges separately and keep the two fill sets disjoint. Make transfer writes from uploads and both fills visible to compute. Order compute writes before reads of motion records, claims, intermediate outputs, and the stationary counter. Make GPU results and transfer-written sentinels available to the staging copies, then make staging writes visible to host reads. Flush noncoherent uploads before submit. Wait for the fence and invalidate noncoherent staging before reading or reusing the slot. Keeping all passes for a pair in one command buffer exercises each producer-to-consumer dependency in the validated run.

### Use the CPU path as the parity oracle

Run `predict_hybrid` with `USE_HISTORY` on the same real inputs, cadence and resets. Compare RGB channels and decoded decision, confidence, and source labels independently. Check midpoint time and the winning exposure against the planner and CPU diagnostics respectively. For focused checks, use the existing Local, Adaptive, Robust, and cumulative Hybrid stages as intermediate oracles. Keep reference pixels and scoring masks on the host.

Exercise occluder in both endpoint orders, conflicting claims, crossing, subpixel borders, lighting in both endpoint orders with increasing timestamps and opposite exposure signs, `cue_loss` cold and warm history, history invalidation, and a distinct-stride layout with sentinels. Use a focused reset between a reliable prior and a pair that otherwise uses it, so a stale prior can fail visibly even if the corpus cut's next output is insensitive to that prior.

Give deliberate Hybrid mismatches a distinct exit status and return it only after successful Vulkan execution and teardown. A Vulkan failure takes precedence over a prior mismatch, including a validation error detected while destroying resources. The CTest wrapper requires the mismatch status and diagnostic together. Test the wrapper with the expected diagnostic paired with a simulated Vulkan failure status to verify that combination fails. Keep the earlier parity modes and CPU protocol outputs compatible.

## Risks / Trade-offs

- **The two local searches disagree on units and tie order** → Reuse the Robust records for confidence and verify the separate Local field against CPU workspaces before checking visibility.
- **Claims or the stationary count survive a previous pair** → Clear pair-local state before compute, compare repeated submissions after unrelated input, and inspect barriers with synchronization validation.
- **An exposure-only fit triggers temporal reuse** → Include a compensated zero-cost, nonzero-exposure control and verify warm history, expiry and stale resets independently of final RGB.
- **A final match hides an earlier-stage mismatch** → Compare intermediate RGB and labels on focused controls, then require exact final parity for the entire corpus.

## Acceptance checks if revisited

- Preserve the existing pixel and motion modes. Check all 48 Local block
  records on translation, occluder and tied support. Compare intermediate
  RGB and decisions on reversal, competing claims, missing footprints
  and repeated submissions after unrelated input.
- Run all 50 eligible protocol 5 pairs per device. Compare 460,800 RGB
  bytes and 153,600 entries in each of the decision, confidence and source
  maps, including borders. Report focused controls separately.
- In cue_loss, require 0, 2,736 and 0 temporal labels at targets 1, 3 and 5.
  At the marked cut skip (2,4), reset to real frame 4 without synthesis
  or maps and compare (4,6) with a cold start.
- Inject RGB and map errors separately. Identify stage, scene, target,
  coordinate, field, expected and actual values. Include a simulated
  teardown failure alongside a matching diagnostic.
- Check CTest discovery and run the existing Docker host suite. Require
  clean synchronization validation on both Mesa Lavapipe and a native
  RTX 3080, recording device, driver, layer and counts. The commands in
  [Vulkan compute](vulkan-compute.md) currently cover earlier stages only.
  This test would require no change to the installed SDK.
