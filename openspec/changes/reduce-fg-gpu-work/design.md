## Context
The profiles use a fixed 1080p render size, UHD display, selective half storage and a complete optical flow search.

## Goals / Non-Goals
Reduce GPU work without changing the shaders, arithmetic, frame schedule or quality settings.

## Decisions
Exchange owned depth and motion resources after recording FSR in the synchronous viewer. Preserve layer depth rotation and independent FG uploads on bypass. Skip clears only for complete first writes by reconstruction, setup, interpolation and base luminance. Keep reset initialization, atomics and partial pyramids conservative. Resolve memory references by allocation identity before rotation.

## Risks / Trade-offs
Check rebinds after resets and layer toggles. Require exact host replay against phase 2 for Hangar. Compare PS5 real and midpoint RGB8 against the same FP32 references as phase 2, per image PSNR above 48 dB, MAE below 0.25 and less than 0.1% above eight codes. Review differences from phase 2, including known midpoint variation. Compare matching instrumented runs including all FG and optical flow passes, with layers separate.
