## Context

The upstream kit compiles the 32 shaders and writes `lsfg4.ngp` in its own
directory. The OpenFrame graph importer already defines the expected pack
hashes for the three supported profiles.

## Goals / Non-Goals

**Goals**

- Produce the selected compatible pack from explicit local inputs.
- Preserve the original inputs and allow independent builds in distinct
  output directories.
- Verify the pack before making it visible at its requested destination.

**Non-Goals**

- Reimplement shader translation or console compilation.
- Install files on a console or change the existing Vulkan build path.

## Decisions

- Require the published v2 kit archive by its documented SHA-256. Extract
  from the same open file that was verified into a temporary directory
  beside the output. Use a temporary copy of a DLL or of the 32 prepared
  resource and disassembly pairs as input to the upstream build script.
- Use the upstream build command once for the chosen profile. Compare
  the result with `ngp_inventory.PROFILES`, which the Vulkan importer also
  uses. Flow 33 is the default for the OpenFrame integration workflow.
- Write `lsfg4.ngp` and `build.json` to a new directory after verification.
  The JSON records input mode, fixed resolution, profile, kit digest, pack
  digest and size. The DLL digest is present in DLL mode. The report carries
  no machine paths or timestamps.

## Risks / Trade-offs

- The pinned kit requires x86-64 Linux or WSL. DLL input uses the kit's
  Windows shader disassembler through WSL interop. Prepared inputs provide
  a native Linux entry point with the same expected pack hash.
- A native pack build verifies file compatibility. Console execution
  and integration with a cooperating game renderer require separate tests.
