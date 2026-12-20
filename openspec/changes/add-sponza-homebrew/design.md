# Design

## Context

The existing console path presents small images via tiled VideoOut. The Windows Cauldron application depends on desktop services and DLLs.

## Goals / Non-Goals

Render the actual mesh on RADV with simple lighting, a tour and free camera. This first milestone excludes FSR integration, motion vectors, AMD effects parity and distribution.

## Decisions

Preprocess glTF transforms and DDS base colors offline. Use a versioned little-endian pack, indexed Vulkan drawing with a texture array and depth attachment, and copy the resulting BGRA image to tiled VideoOut. Reuse the renderer on the host to inspect poses before packaging. Keep platform glue and all generated data outside the library.

## Risks / Trade-offs

Readback and CPU tiling can limit throughput. Host rendering cannot prove console behavior. Keep the original game installed and check the new image independently.
