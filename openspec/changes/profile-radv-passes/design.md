# Design

## Context
Both viewers submit the same compute backend on a single Vulkan queue. Their game rendering and imported VideoOut buffers have separate ownership.

## Goals / Non-Goals
Measure named GPU intervals and Vulkan resource allocations in bytes. Exclude whole-process RSS, game rendering and undocumented driver internals. Avoid public ABI changes.

## Decisions
Enable instrumentation at build time. Use consecutive GPU timestamps around recorded work, resolve after the existing completion wait and report valid samples. Record unique backing allocations referenced by each interval. Report live and peak bytes independently of this non-additive footprint. Group telemetry by camera or RT profile after warmup. Keep raw console files local.

## Risks / Trade-offs
Timestamp writes can affect scheduling. Pass intervals can include dependency stalls. Allocation sizes do not measure traffic or physical residency. A snapshot represents the measured workload only. Missing timing data must remain explicit.
