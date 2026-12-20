# Classic FSR source inventory

The [SHA-256 manifest](../cmake/fsr31.sha256) uses repository-relative
paths and raw Git bytes from [AMD v2.4.0](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/tree/7539ae8b6568ad29ed78a753404351daf3b5cca7).
The [release list](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/releases)
showed this as latest on 2026-12-17. Recheck before updating the pin.

| Root under Kits/FidelityFX | Selection and revision |
| --- | --- |
| upscalers/fsr3 | ffx_fsr3upscaler.h reports 3.1.6. Host dispatch and ten HLSL passes include FSR1 helpers and SPD. |
| framegeneration/fsr3 | ffx_frameinterpolation.h reports 3.1.6. Host dispatch and eleven interpolation passes plus ffx_opticalflow.cpp and seven flow passes including scene detection. Pin flow by commit. |
| api and other include directories | Shared CPU and GPU utilities, API types and conditional includes, including platform declarations, denoiser and radiance cache headers. No additional effects selected. |

Start at the three dispatch sources and 28 pass files. Follow quoted
includes recursively, resolving SPD under each effect's own include/gpu.
For each of the 111 files we matched the Git blob ID, computed SHA-256,
checked the AMD copyright, permission, inclusion and warranty notices
and found its path in both exception lists ([root](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/docs/license.md),
[kit](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/Kits/FidelityFX/docs/license.md)).
All entries share one policy. Keep the MIT notices intact, use unmodified
local copies and distribute no AMD files with the portable SDK. Review any
new paths and derived binaries separately before packaging.

The DX12 swapchain provider defines 3.1.7 and serves only as a pacing
reference. Exclude desktop backends, provider implementations, samples,
ML libraries, shader blobs, compression libraries, FidelityFX shader
compiler, DXC and platform SDKs. No tools or binaries are redistributed.
The inventory is for source staging. A host build must independently
supply its compiler, platform headers, generated git_hash_branch.h and
shader permutations. The conditional GLSL and Xbox includes
ffx_core_glsl.h and ffx_api_framegeneration_xbox.h are absent from the
tag and outside the selected CPU/HLSL paths.

## Local acquisition

Use a separate checkout with Git line ending conversion disabled.

```sh
git -c core.autocrlf=false clone --depth 1 --branch v2.4.0 https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK.git build/amd
git -C build/amd rev-parse HEAD
cmake -S . -B build/port -DOPENFRAME_FSR31_SOURCE="$PWD/build/amd"
cmake --build build/port --target openframe_stage_fsr31
cd build/port/fsr31 && sha256sum -c ../../../cmake/fsr31.sha256
```

Expect commit `7539ae8b6568ad29ed78a753404351daf3b5cca7`. The explicit
target checks every hash on each run. Test an empty source setting and
a scratch checkout with a changed header to confirm rejection. Use a fresh
build directory when switching revisions. Default builds and installs
skip this target.

The [optional Vulkan reference](fsr31-reference.md) compiles a temporary
copy with RGBA storage for interpolation and synchronized shifts,
reductions and stable FP32 math for scene detection. Its generation manifest records both modified header
hashes. Staged inputs remain
byte-identical to the reviewed originals.
