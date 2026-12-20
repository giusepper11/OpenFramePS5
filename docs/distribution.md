# Portable SDK distribution

Build the portable package from the OpenFrame source tree with CMake 3.21 or
later and C99 and C++11 compilers. The package contains the OpenFrame
static library, public headers, CMake export, adapter example, adapter
guide and MIT license. It requires no FidelityFX source or native runtime.
The library reports bypass for active effects until a native backend is
available. Build with the target toolchain for each intended consumer.

Run the complete distribution check from the repository root.

```sh
docker compose run --rm --build dev
```

With a local CMake toolchain, build the portable archive from a fresh
build tree.

```sh
cmake -P cmake/distribution.cmake
```

The command prints the archive path under `build/distribution` and its
SHA-256 digest. Docker keeps this path in the `linux-build` volume. The
check independently verifies the exact file inventory and compares the
installed license, documentation, example and public headers byte for
byte with their sources. It checks repeat packaging from the same
compiled inputs, extracts the archive into a fresh directory and builds
and runs independent C99 and C++ consumers against that extracted SDK.

Reproducible packaging uses the same compiler, platform, source checkout
and CMake environment. The repeat check fixes file ordering and timestamps.
It compares two installs of one compiled library and does not certify
byte-identical libraries across different toolchains.

The experimental PS5 application has a separate build and local image
verification workflow. Its shaders, driver and runtime companion are
outside the portable distribution. See the pinned inputs and local
notices in the native build guide. [PS5 RADV probe](ps5-radv.md)

## Build 15 verification

The Linux x86-64 portable TAR built in the project Docker image had
SHA-256 `e6a4646484abbd78e645f26d9978f0ed4ae9fab8c2c89e2e5acab374f931238e`.
The standalone clean build and the SDK test build produced the same
archive. Both relocated consumer suites passed.

For the private PS5 profile follow [native linking](ps5-radv.md).
`tests/ps5/verify_sdk.py` checks the installed local tree against the
following manifest before the external game compiles.

| Path | Verification |
| --- | --- |
| include/openframe/fsr31.h, include/openframe/openframe.h | Byte match to public sources |
| lib/libopenframe-radv.a | Exact members plan, fsr31, validate, pass, temporal, flow, generation, playback, session |
| share/OpenFrame/LICENSE, share/OpenFrame/adapter.md | Byte match to OpenFrame sources |
| share/OpenFrame/FidelityFX.txt | Complete permission block from a pinned, hash-verified AMD shader |

Repeat the link in a fresh directory and compare the static archive and
`eboot.elf` with `cmp`. Both matched the [tested build](drift-gate.md).
To keep a local copy, run the following from the repository root on Linux.

```sh
tar --sort=name --mtime=2026-01-01 --owner=0 --group=0 --numeric-owner \
    -cf build/OpenFrame-RADV-local.tar -C build/ps5-radv/install .
```

This local package embeds compiled shaders. It excludes the game,
runtime, driver and platform tooling. No clearance to redistribute the
native archive or application is implied.
