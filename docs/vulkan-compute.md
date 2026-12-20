# Experimental Vulkan compute

This is an optional host test suite. The [roadmap](roadmap.md) retires
the unimplemented full Hybrid port while scalable recovery is evaluated.
The visibility and synthesis passes below remain design notes.
Existing parity checks remain useful regression tests. Neither software Vulkan
nor the RTX 3080 establishes console compatibility or frame time.

[Protocol 5](phase-5.md) supplies the synthetic endpoint pairs. The opt-in
offscreen suite compares copy, blend and half-pixel reconstruction with
the CPU primitives. It also compares block and global motion estimates
with the estimators used by Hybrid on the same endpoints.

## Run kernel parity

From the repository root, run the optional Docker service. It uses Mesa
Lavapipe and requires a software CPU device.

```sh
docker compose run --rm --build vulkan
```

For a native run, install Vulkan headers and loader, `glslangValidator`,
the Khronos validation layer and a Vulkan implementation with a compute
queue. Set `OPENFRAME_VULKAN_SOFTWARE=1` in the environment to require a CPU
device for CTest. The Docker service sets this automatically. For physical
GPU parity, leave it unset and verify the selected device in the CTest log.
Use `vulkaninfo --summary` to record the driver version for that device.

```sh
cmake -S . -B build/vulkan -DOPENFRAME_ENABLE_VULKAN_TESTS=ON -DBUILD_TESTING=ON
cmake --build build/vulkan --config Release --target openframe_vulkan_parity
ctest --test-dir build/vulkan -C Release -R '^vulkan_' -V --no-tests=error
```

CTest enables Khronos synchronization validation. A missing device,
initialization or submission error, validation error, or mismatch fails
the test. `vulkan_parity` checks the pixel kernels and `vulkan_motion_parity`
checks motion. Each has a companion mismatch case that deliberately changes
a CPU expectation and checks the diagnostic and nonzero exit status.

The runner dispatches copy and blend once per pair and reconstructs with
supplied offsets `(0,0)`, `(3,-1)`, `(-1,0)` and `(0,3)`. For the 127×73
control it also checks `(1,1)` and reverses the endpoints with `(-1,-1)`.
Complete A and B footprints set bits 0 and 1 respectively. With two valid
samples the shader averages the rounded colors. With one it uses the
available sample. With neither it copies the unwarped A pixel. Padded rows,
trailing guards and invalid layouts exercise dispatch bounds.

## Synthetic host results

### Software Vulkan

On Debian 12 with Mesa Lavapipe (`llvmpipe`, LLVM 15.0.6, Vulkan 1.3.230),
all 50 eligible protocol 5 pairs and the padded control matched the C
reference. The harness skipped the pair across the marked cut. The Khronos
layer reported zero synchronization or other validation errors.

### Physical GPU

The native Windows x64 run on 2026-12-16 used an NVIDIA GeForce RTX 3080
(discrete GPU, PCI ID `10de:2216`) on Windows 26H2 build `26300.10251`.
The proprietary NVIDIA driver was `610.88` in both `vulkaninfo` and
`nvidia-smi`. The parity runner reported Vulkan `1.4.341` and raw driver
version `0x98960000`.

The run used Clang 23.1.7 in C99 mode and Khronos Validation Layers 1.4.309
from the Vulkan SDK 1.4.309.0. `VK_LOADER_LAYERS_DISABLE=~implicit~` excluded
the host's implicit layers for the test process. Synchronization validation
was enabled, and the run reported zero validation errors. Both
`vulkan_parity` and `vulkan_mismatch` passed. The latter verified the
expected failure and diagnostic for a deliberately altered RGB byte.

### Compared output

Both devices matched the CPU reference byte for byte on the same 50
eligible synthetic 64×48 pairs and the padded 127×73 control. Each run
skipped one cut and checked the same footprint masks, row padding and
trailing guards.

| Kernel | Dispatches | RGB bytes | Footprint words | Padding and guard words |
| --- | ---: | ---: | ---: | ---: |
| Copy | 51 | 488,613 | 0 | 1,233 |
| Blend | 51 | 488,613 | 0 | 1,233 |
| Half-pixel reconstruction | 206 | 2,010,078 | 670,026 | 13,396 |
| Total per device | 308 | 2,987,304 | 670,026 | 15,862 |

These results establish kernel parity on the two tested implementations.
Real-time playback and PS5 compatibility require separate measurements.

## Motion estimation parity

The motion test submits three passes together on one compute queue.

1. Search full signed endpoint displacements on 8×8 blocks using RGB
   absolute differences. Edge blocks use the same clipped support for
   every candidate.
2. Score 289 global displacements on the four-pixel interior. Find the
   lower median of the signed B-minus-A channel differences and sum
   absolute deviations from that exposure offset.
3. Reduce the global costs in ascending `dy`, then `dx` order. Preserve
   equal-cost runner-ups and report the winner, gap, tie count, and
   reliability. The block pass uses the same tie order and reports
   strong, weak, or ambiguous confidence.

A compute dependency makes the global scores visible to the reduction.
After the transfer and fence, the runner compares every block field, each
candidate's exposure and cost, and the global summary with the Hybrid CPU
estimators. The motion diagnostics identify the pass, pair, record and
first differing field. Visibility, temporal tie resolution and Hybrid
synthesis are deferred.

### Synthetic host results

`docker compose run --rm --build vulkan` ran on Debian 12 with Mesa
Lavapipe 22.3.6 (`llvmpipe`, LLVM 15.0.6, Vulkan 1.3.230, raw driver
version `0x00000001`) and Khronos Validation Layers 1.3.239.

The native Windows x64 configure, build and `ctest -R '^vulkan_'` commands
above ran on an NVIDIA GeForce RTX 3080 (`10de:2216`) with NVIDIA driver
610.88 (Vulkan 1.4.341, raw driver version `0x98960000`) and Khronos
Validation Layers 1.4.309. The run used Clang 23.1.7 and set
`VK_LOADER_LAYERS_DISABLE=~implicit~` for the test process.

All four Vulkan CTest cases passed on each device, with synchronization
validation enabled and zero validation errors. Both devices matched the
CPU on every compared integer field. The protocol run skipped the one
marked cut. The controls covered distinct endpoint strides, reversed
lighting, repeat after an unrelated submission, the lower median, a full
tie, and the local confidence thresholds. Six invalid layouts were also
rejected before dispatch on each device.

| Per device | Compared pairs | 8×8 block records | Global candidates | Global summaries | Output guard words |
| --- | ---: | ---: | ---: | ---: | ---: |
| Protocol 5 | 50 | 2,400 | 14,450 | 50 | 1,050 |
| Focused controls | 8 | 384 | 2,312 | 8 | 168 |

## Proposed backend

The following passes and bindings describe a future host backend. The
parity runner owns its device and uses one dispatch in flight.

## Ownership and data layout

The caller owns real inputs A and B, the destination, the queue, submission
and completion tracking. The backend records commands into a caller-provided
command buffer. One context per view owns pipelines, descriptors and a
bounded ring of scratch allocations. Reject incompatible extents, strides,
overlap and insufficient capacity before recording. Return busy when every
slot is in flight. Hold resources through completion.

Use storage buffers first. Pack a pixel as an unsigned 32-bit word with R
in bits 0–7, G in 8–15 and B in 16–23. Clear the high byte. Specify row
strides in words and guard every access. Pack the decision, local
confidence and source labels similarly using their C ordinal values.
Convert to P6 on readback. Keep reference pixels and masks on the host.

| Binding | Contents | Lifetime |
| --- | --- | --- |
| 0, 1 | Read-only real frames | Through submission completion |
| 2, 3 | RGB result and diagnostic words | Through readback |
| 4 | Per-block local and robust shifts, support and confidence | One slot |
| 5 | 289 global costs and signed exposure offsets, winner and gap | One slot |
| 6, 7 | Visibility claim bits and preliminary pixel decisions/colors | One slot |
| 8, 9 | Previous and next motion evidence in separate records | Per view, ordered by real pair |

Pass dimensions, strides and reset state explicitly. Validate timestamps
and continuity on the host, including microsecond rounding. Carry a
generation number through submission so completion of an old view cannot
restore history after reset. Discard history on cut, resize, view change or
incompatible timing. Never use synthesized RGB as a real endpoint.

## Proposed dispatch order

1. **Copy and blend.** Establish readback parity with unsigned integer
   arithmetic. Start with 8×8 groups if supported. Round dispatch sizes
   up and guard the partial groups on a 127×73 control.
2. **Local search and global cost.** Write one record per 8×8 block and
   one per global candidate in independent dispatches. For each global
   displacement reduce a 511-bin signed difference histogram, find the
   lower median and sum absolute deviations. Bound scratch per group and
   check accumulator range before scaling beyond the 64×48 fixtures.
3. **Reduction and visibility.** Reduce best and runner-up costs in
   deterministic shift order, retaining ties. Clear claim bits before
   recording exact local correspondences. Combine overlapping claims
   using atomic OR. Keep the claim map immutable during hole resolution.
4. **Adaptive and robust synthesis.** Resolve claims, sample half-pixel
   footprints with explicit integer rounding and write preliminary
   decisions. Reduce stationary counts separately before revalidation.
5. **Hybrid synthesis.** Read both motion fields, prior evidence and
   immutable preliminary decisions. Apply the CPU selection rules, patch
   checks and tie handling. Write one result and diagnostic word per
   pixel. A single writer publishes next-pair evidence.

## Dependencies and validation

Use a single queue initially. Establish transfer-write to compute-read
dependencies for uploads and scratch clears, compute-write to compute-read
dependencies between producers and consumers, and compute-write to
transfer-read dependencies before copying results to staging. Make staging
writes visible to the host, wait for completion and invalidate noncoherent
readback ranges. Flush noncoherent uploads before submission. Order the
next history read after the previous publication. Test slot wraparound,
late completion, reset and forced busy returns. Keep presentation outside
this experiment.

Run validation layers and a software implementation first. Compare every
RGB byte and label with the CPU, including corners, reversed input order,
cut reset, cue expiry and all 50 valid pairs. On mismatch record the
first pass, pair, coordinate, candidate and channel. Re-run on a named
physical GPU before collecting timing or memory evidence. Track upload,
dispatch, readback and peak live bytes separately. Performance, pacing
and PS5 compatibility require independent hardware measurements.

## Hybrid scope review

The original `add-vulkan-hybrid-synthesis` proposal targeted exact
64×48 CPU parity. It was withdrawn before implementation. Porting all
stages would test that oracle without resolving the [global comparison
budget](ps5-architecture.md#policy-workloads) for scalable synthesis.
The table preserves the original task numbers for reference. Keep marks
validation controls worth retaining, defer marks work awaiting evidence,
and revise distinguishes the two paths. A simplified result cannot
establish full Hybrid parity. See the [reference design](hybrid-parity.md)
for pass ordering, synchronization, test vectors and failure handling.

| Task | Decision | Evidence and outstanding check |
| --- | --- | --- |
| 1.1 | Defer | Half had lowest total SAE. Revisit duplicate Local search on split or occlusion failures and verify all 48 support records for exact parity. |
| 1.2 | Defer | Strip scores matched across variants. Check competing claims, reverse occlusion and synchronization before adding atomics. |
| 2.1 | Revise | Separate simplified fallback from the exact Robust stage. Compare subpixel borders, ties and confidence maps with each respective CPU path. |
| 2.2 | Revise | Reduced scoring lost odd-motion recovery. Keep full compensated scoring for exact Hybrid and verify signed exposure, one-sided recovery and stationary counts separately. |
| 2.3 | Defer | No strip regression justified a patch pass. Reopen on crossing or unilateral failures and check the 1536/1537 boundary. |
| 2.4 | Keep | Enlarged displacement reach stresses bounds. Verify layout, timing, guard bytes and untouched history on rejection. |
| 3.1 | Defer | Independent pairs give no temporal evidence. Verify cue loss, stale history, exposure exclusions and cut resets before enabling temporal recovery. |
| 3.2 | Keep | Layer SAE cannot prove parity. Require all 50 Hybrid pairs, exact RGB and maps, synchronization validation and cold restart after the cut. |
| 3.3 | Keep | Equal error can hide label differences. Inject RGB and label faults and verify teardown failure takes precedence. |
| 3.4 | Revise | Distinguish experimental scale comparisons from Hybrid results in commands and test names. Verify discovery with CTest. |
| 4.1 | Keep | The SDK remains independent. Require strict specs, CPU protocols and installed consumer checks without Vulkan. |
| 4.2 | Keep | CPU evidence leaves synchronization untested. Require exact Lavapipe results, driver details and clean validation. |
| 4.3 | Keep | Modeled traffic leaves device behavior unresolved. Repeat exact checks on the named RTX 3080 and record driver and validation versions. |

Deferred stages remain necessary for any claim of complete Hybrid parity.
Measure their incremental cost and quality before adding them to the
simplified path. This review ran no GPU or console experiments.
