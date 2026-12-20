# Design

## Context

See [proposal.md](proposal.md). The 64×48 motion controls use 48 blocks
and 289 shifts per block. Global exposure scoring visits the common interior
for each shift. The host suite does not model a renderer sharing the GPU.

## Goals / Non-Goals

Compare algorithmic work and peak storage at matched output sizes. Keep
device measurements separate. No renderer ABI, shader port, public API
change or change to the pending Vulkan proposal is required.

## Decisions

Use a small C99 test executable under `tests/quality` so CTest can check
the arithmetic without Vulkan. A static table alone would hide errors at
odd extents. Emit deterministic synthetic estimates using checked 64-bit
arithmetic. Round up dimensions per level and block counts per axis.

Compare full search, half-width and half-height search, and a two-level
variant with coarse search plus a 3×3 full-resolution refinement. Keep
output size fixed. Count block candidates separately from global pixel
comparisons. List the support region, displacement units and work omitted
from each estimate, including data-dependent visibility checks.

Use explicit lifetimes from first write through last consumer. Sum distinct
live allocations at each pass boundary, including simultaneous inputs and
outputs during a pass. Separate persistent history, borrowed images,
per-slot scratch and optional debug copies. Compare serial and overlapping
slots without assuming free reuse or asynchronous execution.

Document a separate console experiment for each optimization. Compare
Wave32 with the available default, LDS tiling with direct reads and FP16
with the integer control. Track register use, spills, occupancy and output
differences where tools permit. Preserve a baseline when a feature is unavailable.

## Risks / Trade-offs

- Logical reads can overstate hardware traffic. Report logical bytes and
  leave physical bandwidth unknown until profiled.
- Smaller motion fields can lose thin objects. Require HUD, occlusion,
  translation and cut controls before adopting a variant.
- A lower count may still miss a deadline. Compare real-only and concurrent
  rendering on the same console, including p95/p99 intervals, missed slots,
  peak bytes and added latency. Retain real frames on late completion.
