# Proposal

## Why
An external observer could not report free ranges for a retail title. The cooperating viewers can record their own ranges and test artificial limits independently.

## What Changes
- Gate owned RADV allocations using Vulkan requirements.
- Run four isolated startup trials and monitor each viewer's own memory.
- Preserve the default renderer and distinguish measurement failure from a valid zero.

## Capabilities
### New Capabilities
- `viewer-memory-budget` covers local budget trials and in-process measurements.

## Impact
Private RADV backend, viewer diagnostics and host checks only. No installed SDK ABI or retail game changes.
