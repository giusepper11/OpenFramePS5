# Design

## Context

The motivation is in [proposal.md](proposal.md). `tests/vulkan` already has a Vulkan 1.0 offscreen runner with packed RGB8 storage buffers, staged transfers, a fence, and opt-in Khronos synchronization validation. It uses the same fixture generator as the CPU quality lab. `tests/quality/robust.c` computes the block estimate used by Hybrid, and `tests/quality/hybrid.c` scores and ranks global candidates. Both estimators are currently private to their translation units.

## Goals / Non-Goals

**Goals**

Keep the existing C estimators as the source of expected results. Define integer GPU records that can be read back before any pixel decisions. Reuse the opt-in Vulkan runner, single queue, and single in-flight submission.

**Non-Goals**

The experiment ends at pair-local motion records. The earlier Local predictor's exact-match support search, visibility claims and revalidation, temporal tie resolution and history, and Hybrid synthesis belong to later work. The test path accepts the CPU reference's 64×48 extent. Presentation and performance measurements are outside this change.

## Decisions

### Expose the CPU estimators through the quality test library

Extract test-internal entry points from the existing Robust block estimate and Hybrid global search. Keep the predictors on those same paths. Have them expose winning displacement, best and runner-up cost, gap, best-candidate count, and block confidence or global reliability. Provide optional per-candidate output for the global search so `predict_hybrid` still scores each candidate once. Preserve its uncompensated path for existing CPU stages and temporal logic. The GPU experiment exercises the compensated search used by full Hybrid. An independent C parity scorer would duplicate the arithmetic and could drift from the predictor.

### Use a fixed motion grid and three compute passes

Use the runner's packed RGB8 storage format and separate A and B strides in 32-bit words. Keep three disjoint storage ranges for row-major block records, global candidate records, and the global summary. Define the wire layout in 32-bit words with signed fields for displacement and exposure and explicit integer codes for confidence and reliability. Check record sizes and offsets on the host. The motion extent is fixed to the current CPU `Image` contract, which gives 8×6 blocks. The existing pixel kernels retain their 127×73 control.

Visit the 289 displacements `D = (dx, dy)` from `[-8, 8]` on each axis, with index `(dy + 8) * 17 + dx + 8`. `D` is the full signed A-to-B displacement, measured in integer endpoint pixels. At midpoint grid position `p`, compare `A(p - floor(D/2))` with `B(p + ceil(D/2))` componentwise. Express the signed floor explicitly because division truncates toward zero. Intersect each block with the four-pixel interior to give it the same support for every candidate.

| Pass | Work and output |
| --- | --- |
| Local block search | Dispatch one 8×8 workgroup per block. Lanes compute strided candidates and record their RGB sum of absolute differences in shared storage. After a workgroup barrier, one lane ranks the 289 costs in index order and writes the block record. |
| Global candidate scoring | Dispatch one 8×8 workgroup per candidate. Clear its 511-bin shared histogram, synchronize, and accumulate the 6,720 channel differences as `255 + B - A`. Synchronize before reading the histogram. One lane finds the lower median at cumulative count 3,360 and writes its signed offset and absolute deviation sum at the candidate index. |
| Global reduction | Give one invocation the 289 candidate records after a dispatch-level dependency. It ranks them in index order and writes the summary, including the winning exposure and reliability. |

For either ranking, the first minimum wins and the runner-up is the next order statistic with multiplicity. Report the count of all candidates at the minimum and the difference between runner-up and minimum. For a block with `N` RGB channel samples, `gap < 2*N` is ambiguous, otherwise `best <= 6*N` is strong and the rest are weak. Global reliability requires `best <= 9*N` and either `gap >= 2*N` or a unique zero-cost match. A global tie stays visible in the estimates even for cue-loss pairs. A fully tied search selects `(-8, -8)` and reports a zero gap.

Serial ranking keeps ties reproducible with 289 inputs. A parallel reduction would need to combine the first winning index, multiplicity, and runner-up across groups. Keep all arithmetic in 32-bit integers. At the fixed extent, the global cost is bounded by `6720*510`, and the local cost is bounded by `8*8*3*255`.

### Record the dependency chain in a single submission

Use the existing transfer and fence helpers. Validate extent, strides, buffer ranges, descriptor bounds, and workgroup limits before recording. Upload endpoints and fill output and guard ranges. Apply these Vulkan 1.0 dependencies in order.

| Producer | Consumer |
| --- | --- |
| Transfer writes from uploads and fills | Compute shader reads of inputs and writes of initialized outputs |
| Compute shader writes of the global candidate records | Compute shader reads in the global reduction |
| Compute shader writes of motion results and transfer writes of guard sentinels | Transfer reads for staging copies |
| Transfer writes to staging | Host reads after fence completion |

The local and global scoring passes share only read-only inputs. Flush noncoherent uploads before submission, wait for the fence before invalidating noncoherent readback ranges, and keep descriptors and storage valid until completion. Reuse the slot only after the fence. Uniform workgroup barriers cover the local costs and the global histogram. Separate submissions would add completion waits between passes and leave the producer-consumer barrier untested.

### Compare the full motion records in the opt-in runner

Add a motion mode to the existing Vulkan parity target and a separate CTest entry with validation enabled. Share protocol 5 pair enumeration and packing with the existing runner so CPU expectations use the exact endpoint bytes uploaded to Vulkan. For the 50 pairs, expect 2,400 block records, 14,450 global candidates, and 50 global summaries, with one cut skipped. Compare each field exactly. Compare global candidates before the summary so a bad cost points to its displacement. Ensure the negative test injects a motion field mismatch and checks the diagnostic and failing exit status.

Use the subpixel controls for signed odd offsets and corners, repeated and cue-loss pairs for ties, low-contrast controls for unique zero-cost matches with small gaps, and lighting plus reversed lighting for signed exposure. Include a pair with distinct middle differences to exercise the lower-median rule. Cover all three block confidence classes and their threshold boundaries with targeted controls. Run one case with separate padded endpoint strides and guard words, reverse endpoint order against its own CPU oracle, and repeat a pair after an unrelated submission to check reuse. Check unsupported extents, short strides and short input and output ranges before recording.

## Risks / Trade-offs

- **Reference drift** → Keep the predictor and oracle on shared C estimators. Run the existing protocol regressions after extracting them.
- **Sign and tie differences** → Check negative odd shifts, exact tie counts, both middle histogram values in an even sample set, and low-contrast unique matches.
- **Fixed extent and histogram contention** → Keep this a correctness experiment. Revisit larger extents and different workgroup mappings when there is a scaling goal.
- **Device substitution** → Use the Docker software device check and verify the selected Mesa Lavapipe device in the log. For the native run, select the RTX 3080 and verify its device and driver in the log before recording physical GPU evidence.

## Migration Plan

Build the motion shaders with the existing `OPENFRAME_ENABLE_VULKAN_TESTS` option and keep the copy, blend and supplied-offset checks in the suite. Extend the documented Docker Lavapipe and native Windows commands to cover the motion tests. This experimental test path introduces no installed SDK dependency or data migration.
