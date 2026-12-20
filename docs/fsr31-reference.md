# Vulkan host reference

## Generate shader permutations

Use Node 24, DXC with SPIR-V support, spirv-val and spirv-cross on PATH.
Start with the [unmodified checkout](fsr31-inputs.md) and run from the root.
The tools and generated modules stay local. No shader build runs during
installation. The first argument can also point at the staged fsr31 tree.

```sh
node tests/fsr31/shaders.mjs build/amd build/reference-a
node tests/fsr31/shaders.mjs build/amd build/reference-b
cmp build/reference-a/modules.json build/reference-b/modules.json
```

Each run verifies all source hashes, copies only reviewed files to a fresh
include tree and builds compute entry CS for Vulkan 1.2. The reference uses
FP32, render-resolution motion without jitter, no forced wave size and
forward and inverted depth for upscaling and interpolation. Flow uses one
depth-independent variant. This gives 49 modules across 28 passes. Some
depth-independent passes compile to identical bytes. The manifest records
DXC identity, defines, flags, SHA-256 and SPIRV-Cross reflection for each
module. Compare with identical tool versions. A missing or changed source
must fail generation. Use a fresh destination and discard failed builds.

This direct HLSL path bypasses AMD's C++ shader blob tables and generated
Git metadata. It never loads signed effect DLLs. The source hashes cover
the HLSL and includes, not the external compiler or derived SPIR-V.
The development tools and outputs are excluded from redistribution.

## Offscreen dispatch

Use CMake 3.21+, C++17, Vulkan-Hpp, a Vulkan 1.2 loader and a compute
device. Supply trusted locally generated modules and their manifest.
The Node driver checks hashes against this manifest, checks descriptor
slots and workgroup sizes against SPIR-V and feeds the executable on stdin.
The executable uses the first enumerated device, checks its capabilities,
uploads images, dispatches once and reads storage resources after a fence.
This synchronous path is for inspecting passes. Its timings include process
startup and transfers. It has no presentation or console capability.

```sh
cmake -S . -B build/reference -DOPENFRAME_FSR31_REFERENCE=ON -DBUILD_TESTING=OFF
cmake --build build/reference --target openframe_reference
node tests/fsr31/probe.mjs build/reference-a build/reference/tests/fsr31/openframe_reference
```

For Linux software Vulkan use the existing Compose profile after generating
the modules. The validation layer must be available for this command.

```sh
docker compose run --rm --build -v "$PWD/build/reference-a:/modules:ro" vulkan sh -ec '
  cmake -S . -B build/reference -DOPENFRAME_FSR31_REFERENCE=ON -DBUILD_TESTING=OFF
  cmake --build build/reference --target openframe_reference
  export VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation
  node tests/fsr31/probe.mjs /modules build/reference/tests/fsr31/openframe_reference'
```

The probe submits a synthetic 32×32 red, green, blue and black pattern to
AMD optical flow luma preparation. Expect repeating unsigned values of
54, 182, 18 and 0. Corrupt code, changed bindings and an incompatible
output format must all fail before dispatch.

## Reproduce the synthetic sequences

After building the dispatcher, run the following in the same environment
as the probe. For the Compose example replace build/reference-a with
/modules inside the container.

```sh
node tests/fsr31/reference.mjs build/reference-a build/reference/tests/fsr31/openframe_reference build/reference/trace
```

Alternatively register both tests by configuring with
`-DBUILD_TESTING=ON -DOPENFRAME_FSR31_REFERENCE=ON -DOPENFRAME_FSR31_MODULES=/modules`.
Build both openframe_reference and openframe_probe_host and run
`VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation ctest --test-dir build/reference/tests/fsr31 -V --no-tests=error`.
Use the local module directory in place of /modules outside Compose.
The additional [RADV pipeline test](ps5-radv.md) uses a host loader shim
and Vulkan 1.3+ headers to test Synchronization2 and legacy readback.

The [fixture](../tests/fsr31/sequence.mjs) fixes two linear real images,
IDs 1 and 2, 16 ms apart with reset on ID 1. A rectangle moves four render
pixels over a checkerboard and reveals a thin vertical line. Motion points
toward the previous frame. Use a square 64-pixel render extent, zero jitter,
unit pre-exposure, forward depth, no HUD, a 90 degree vertical FOV and
near/far distances of 1 and 100. The four independent runs are:

| Mode | Display | Processing | Captured resources |
| --- | --- | --- | --- |
| aa | 64×64 | Native AA | 50 |
| upscale | 128×128 | Temporal reconstruction | 50 |
| external | 128×128 | External scene and FG | 139 |
| combined | 128×128 | Reconstructed scene and FG | 189 |

The runner schedules the pinned HLSL directly. It uses FP32 intermediate
views, zero-initialized scratch space and explicit transfers between passes.
The generator expands the interpolation
RGB storage declaration and write to RGBA32F and selects RGB on load.
The fourth lane is padding. The independent mask carries the original
fourth value.

The generator also inserts ten unconditional workgroup barriers in the
two shared-memory reductions in ffx_opticalflow_compute_scd_divergence.h.
Each reduction now synchronizes after the 32, 16, 8, 4 and 2 lane steps.
A smaller set of active lanes still has to wait for all producers from
the preceding step. Dispatch divergence as 9×1×1. Each tile now computes
its three shifts in order 0, 2, 1. Only the last iteration clears the
source and publishes the central histogram. A workgroup barrier separates
iterations. This prevents another shift reading updated history mid-pass.
The 27 contributions, threshold, bindings and score packing stay unchanged.

[FP32 helpers](../tests/fsr31/scd-math.hlsl) implement reciprocal refinement,
a range-reduced series for the log ratio and a range-reduced polynomial
for 1-exp(-d). The two KL terms share the same ratio with opposite signs.
This preserves the mathematical score while changing FP32 evaluation,
including explicit zero divergence for uninitialized history. It avoids
cancellation near zero and fixes operation order before integer truncation.
These are local portability changes to the AMD shader. They do not imply
bitwise equivalence to AMD's distributed binaries or to all Vulkan devices.

After divergence the dispatcher checks all nine 256-bin histories for
positive probabilities and a sum within 1e-6 of one. The fsr31_scd test
uses an independent double-precision calculation for both external pairs,
two near-threshold pairs, a full cut and unchanged input. Run it with
`node tests/fsr31/scd.mjs MODULE_DIR RUNNER`. The control compares packed
scores, cut bits and completion counters exactly.

The manifest records original and adapted hashes for both temporary
headers. The checkout and staging target retain the originals. Rebuild
older module directories before generating or comparing captures.

The first run writes trace.json and numbered raw little-endian buffers.
The second replays from fresh history. Compare mode, order, pass, dispatch
dimensions, level, constants, frame ID, reset, output identity, extent and
format exactly. Compare every integer word exactly, including packed
fields. Check finite floats with absolute error at most 0.000001 for
optical flow and 0.00001 for reconstruction and interpolation. Check all
pixels and channels except the padding lane of interpolation rw_output.
The separate inpainting mask participates. Require the reset counter to
advance and the final generated RGB to differ from both real endpoints.
A deliberate +1 float error must fail. A fresh run replaces the trace,
so preserve captures separately before comparing a future candidate.

The software Vulkan run with validation enabled matched 428 outputs across
two executions. This checks repeatability of the host dispatch sequence.
It does not establish parity with AMD's packaged desktop runtime, image
quality in a game, native PS5 support or timing.
