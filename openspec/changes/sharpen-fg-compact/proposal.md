# Proposal

## Why
Hangar RT build 7 reduced temporal variation but softened fine geometry and reflected lettering. Build 8 should recover visible detail while preserving the stability and memory benefits of the Compact path.

## What Changes
- Add opt-in adaptive detail recovery for both real and generated images during GPU presentation.
- Compare the new Hangar RT profile with matched full FSR and stable Compact replays.

## Capabilities

### New Capabilities
- `fg-compact-detail` covers bounded enhancement during Compact scanout.

### Modified Capabilities
None.

## Impact
The shared RADV presentation shader, opt-in viewer builds and diagnostic checks change. The public SDK and existing profiles retain their behavior.
