# Proposal
## Why
The guarded midpoint already reconstructs the current real image. Repeating that reconstruction costs GPU time.
## What Changes
Write both outputs during one dispatch and measure them as one interval.
## Capabilities
### New Capabilities
- `compact-pair` presents the guarded pair together.
### Modified Capabilities
None.
## Impact
Opt-in diagnostic Vulkan presentation, Hangar RT packaging, profiling and validation. No public SDK change.
