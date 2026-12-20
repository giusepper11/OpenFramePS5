# Design

## Context
Phase 1 shares the FSR output with the FG result. FG also rotates two real display endpoints. Shader storage formats must agree with their bound image views.

## Goals / Non-Goals
Reduce memory pressure for SDR 1080p to UHD FSR + FG without changing the history, depth, motion or confidence formats used for reconstruction. Keep arithmetic unchanged. Do not claim measured DRAM traffic from bindings.

## Decisions
Specialize typed storage images from one pinned inventory, with a separate image type for the FSR output so internal history stays FP32. Use matching presentation and layer shaders. Validate the SPIR-V and run both viewer workloads with the same camera sequences. Compare real and midpoint BMPs with absolute errors, large-error counts and PSNR. Initial screening targets per image are PSNR above 48 dB, mean absolute error below 0.25 RGB codes and fewer than 0.1% of pixels above eight codes. Inspect outliers and compare to prior midpoint variability before retaining a configuration.

## Risks / Trade-offs
Half rounding can affect optical flow and highlights. Keep the FP32 option, test native bypass separately and narrow the conversion if needed. A pair per scene cannot establish temporal equivalence across a whole game.
