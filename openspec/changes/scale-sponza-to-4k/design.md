# Design

## Context
Build 7 presents 1080p after synchronous readback. Both the effects and tiled output now need larger allocations.

## Goals / Non-Goals
Aim for 30 real and 60 presented FPS. Keep the corrected jitter convention. Exclude display-panel measurements and changes to other games.

## Decisions
Use a 1920×1080 viewport, full 3840×2160 SDR VideoOut and a native UHD reference. Avoid redundant raster readback on the effects path. Separate capture writes from timed windows. Compare FSR and FG independently and together.

The first UHD run lost a refresh waiting for the previous real flip. Overlap that wait with the next render while retaining a single outstanding tag. Consume the confirmation before the next submission, a profile reset or shutdown. The generated image still waits for its own flip. CPU tiling uses full cache lines and streaming stores.

## Risks / Trade-offs
Memory pressure, CPU tiling and synchronous flips can limit performance. Preserve build 7 for rollback. Report actual cadence and failures.
