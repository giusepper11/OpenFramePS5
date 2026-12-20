# Proposal

## Why

Build 2 reconstructs only 1024×576 before scaling again for VideoOut. Comparing full HD outputs requires matching the effect and scanout sizes.

## What Changes

- Draw Sponza at 960×540 and run the classic FSR and FG passes at 1920×1080.
- Cover incomplete workgroups and verify the last output rows.
- Preserve the four comparison modes, controller and separate rates.

## Capabilities

### New Capabilities

- `sponza-output` defines the native comparison resolution and pixel mapping.

### Modified Capabilities

None.

## Impact

Private Vulkan paths, Sponza, host tests and the local PS5 title. Depends on integrate-sponza-fsr31.
