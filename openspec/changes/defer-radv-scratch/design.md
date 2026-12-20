# Design

## Context
The measured 4K baseline allocates 1,530,676,496 bytes per viewer, plus external VideoOut.

## Goals / Non-Goals
Reduce live memory without changing shaders, precision, resolution, timing policy or history quality. Track lifetime peak separately from steady state. Leave overlapping and multi-frame history resources dedicated.

## Decisions
Borrow the FG result image for the FSR output. RCAS or the bypass copy consumes the entire result before the existing all-commands dependency in FG preparation. The owner initializes and releases this image once. The next submission waits for the prior pair. Allocate readback for linear output and validation probes only. Keep correction resources only for active layered FG. Verify the same PS5 workload and compare reference pixels outside measurement.

## Risks / Trade-offs
Transient feature switches incur allocation and pipeline setup. First-use validation may set a higher peak. Differences in motion and hardware scheduling require matched frame indices. Do not infer physical residency from allocation counts.
