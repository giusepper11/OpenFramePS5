# Design

## Context
Compact produces real and interpolated endpoints at 1080p and performs spatial scaling during presentation. The Hangar replay already records paired UHD images and four moving crops.

## Goals / Non-Goals
Target 30 real frames and 30 midpoints per second. Keep the original Compact and full FSR paths available for comparison. Native 4K interpolation and changes to the installed SDK are outside scope.

## Decisions
- Gate the profile with `SP_COMPACT_STABLE`. Use subpixel projection jitter and reproject the previous resolved real image with motion vectors. Validate depth and constrain history to nearby colors to reduce trails. Use the reactive mask to adapt accumulation on reflections.
- Reuse endpoint history and track extra resources through the allocation gate. Full UHD histories would consume much of the remaining budget. Exclude borrowed inputs, imported VideoOut, driver overhead and CPU capture buffers from owned effects totals.
- Adjust midpoint detail during spatial scaling to avoid a separate UHD surface. Composite the HUD afterwards.
- Compare measured sections separately from replay. Use matched profiles 10 (full) and 11 (Compact), including the same 34 consecutive samples in four 512×320 regions. Inspect diagonal edges, reflections, shadow boundaries and disocclusions.

## Risks / Trade-offs
Reflections can move independently of surfaces. Check for ghosting as well as flicker. Smoothing may hide detail, so inspect sharpness on real and generated frames separately. The short replay cannot establish long-term stability or uniform display pacing.
