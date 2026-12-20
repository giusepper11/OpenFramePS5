## Why

Build 12 leaves exposed-background errors and unused time before presentation. Visible HUD output still requires CPU tiling.

## What Changes

- Schedule later FG input with adaptive headroom.
- Composite the HUD during GPU scanout and preserve the fallback.
- Improve background recovery and compare matched native references.

## Capabilities

### New Capabilities
- `radv-fg-hud` covers adaptive sampling, HUD scanout and exposed background.

### Modified Capabilities

## Impact

Private OpenFramePS5 RADV backend, viewer and validation tools. No public ABI change.
