## Context

Host mocks cannot confirm visibility or display pacing.

## Decisions

Use the Hangar renderer, an explicit Vulkan fence and the existing BGRA scanout pass. Exercise acquisition and offscreen generation separately before alternating confirmed flips. Repeat recovery after output recreation.

## Risks

A stalled producer or unknown GPU completion invalidates a successful run. Never add a staging image to compensate.
