# Proposal

## Why
Hangar RT captures show stepped diagonals, unstable reflections and alternating sharpness between real and generated frames. Compact has room for a small temporal resolve inside its 256 MiB budget.

## What Changes
- Add opt-in temporal anti-aliasing and reactive reflection filtering before interpolation.
- Balance generated frame sharpness during UHD presentation.
- Compare matched Hangar RT replays and timed sections against profiles 10 and 11.

## Capabilities

### New Capabilities
- `fg-compact-stability` covers temporal reconstruction and midpoint presentation in the stable Compact profile.

### Modified Capabilities
None.

## Impact
Shared RADV effects, viewer inputs, presentation shaders, diagnostic packages and capture tests change. The installed C99 API and existing profiles stay unchanged.
