## Context
The synchronous UHD viewers track live and peak owned Vulkan bytes. Imported VideoOut storage, game resources and driver overhead are separate.

## Goals / Non-Goals
Bound owned allocations and verify rollback. Exclude game instrumentation, quality changes and claims about another title's budget.

## Decisions
Check allocationSize before vkAllocateMemory with subtraction and an explicit unlimited default. Record the rejected request separately from actual Vulkan failures. A diagnostic session runs independent construction trials at 32, 64, 128 and 256 MiB before a separate unrestricted reference. Stop on unexpected errors or incomplete cleanup. Sample the viewer's pool, largest range at 64 KiB alignment and flexible memory separately. Record current and peak bytes alongside the samples.

## Risks / Trade-offs
Construction fits do not establish runtime feasibility. Startup trials can warm caches. Use diagnostic builds only for memory work. Missing or invalid range results are unknown.
