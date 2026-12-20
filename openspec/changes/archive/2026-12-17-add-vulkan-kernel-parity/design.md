# Design

## Context

The [Vulkan design](../../../docs/vulkan-compute.md) proposes packed storage
buffers and a single queue. The quality lab already provides repeat and
blend baselines, `sample_half()` and the protocol 5 synthetic endpoints.

## Goals

- Verify shader arithmetic, bounds and readback before adding search passes.
- Keep each dispatch independently comparable with the CPU reference.
- Keep the runtime inside the test harness. Motion estimation, exposure,
  visibility, history, presentation and a reusable recording backend belong
  to later milestones.

## Decisions

- Add an opt-in top-level test under `tests/`, gated by `BUILD_TESTING` and
  `OPENFRAME_ENABLE_VULKAN_TESTS`. Find Vulkan and a GLSL-to-SPIR-V compiler
  only inside the enabled target. Compile shaders during the build, and
  run the parity executable through CTest. The public SDK target keeps its
  existing source and dependency graph.
- Use one compute-capable queue and one dispatch in flight. The harness
  owns the device, pipeline objects, buffers and fence. Use separate
  upload, storage and readback ranges. Order upload and destination
  initialization before dispatch, shader writes before transfer readback,
  and transfer writes before host reads. Wait for the fence and handle
  flush and invalidate for noncoherent mapped memory. This tests the
  synchronization path described in the Vulkan design without scratch or
  history slots.
- Use RGB8 in 32-bit storage words, with red in the low byte, followed by
  green, blue and a cleared high byte. Pass dimensions and independent
  row strides in words. Use 8×8 workgroups and return before reading or
  writing from invocations outside the active extent. Check byte ranges,
  coordinate arithmetic and device limits on the host before dispatch.
- Supply one signed endpoint displacement per reconstruction case. Use a
  separate output word for the footprint mask with bit 0 for A and bit 1
  for B. Write a valid mask even when it is zero. Clear the output RGB
  high byte on all reconstruction paths. The single-footprint rule
  exercises the zero-exposure border path. Copying unwarped A when both
  samples are invalid gives the primitive a deterministic test result.
- Reuse protocol 5 fixture generation and cut eligibility. Compare copy
  and blend with the existing C baselines and reconstruction samples with
  `sample_half()` on 64×48. Use explicit zero, positive and negative
  offsets to exercise both axes and run reversed endpoints on a dedicated
  control. Use a deterministic 127×73 padded control with a CPU reference
  that addresses the supplied strides. Check known rounding values,
  RGB word packing, footprint masks and intact padding and guards.
- Document a repeatable software Vulkan run with synchronization validation
  enabled. Record the implementation and validation status in the result.
  Use the same checks for later runs on a named physical GPU.

## Risks / Trade-offs

- Software Vulkan establishes functional parity for the tested host and
  driver. Physical GPU execution, steady-state cost and PS5 compatibility
  each require separate evidence.
- The synthetic fixtures cover known arithmetic and dispatch cases. They
  cannot establish motion or interpolation quality for game captures.
- Padded control buffers expose indexing errors. Explicit invalid-range
  checks prevent malformed layouts from reaching the device.
