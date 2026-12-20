## Why
A second renderer should challenge temporal reconstruction with occlusion and view-dependent lighting under GPU pressure.

## What Changes
Build a standalone local Hangar viewer with Vulkan inline ray queries and repeatable VideoOut comparisons.

## Capabilities
### New Capabilities
- `hangar-rt` measures hybrid rendering with the existing OpenFrame pipeline.

### Modified Capabilities
None.

## Impact
New local asset packer and PS5 profile. No public library ABI changes.
