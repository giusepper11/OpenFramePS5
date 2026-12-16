# OpenFramePS5

An experimental C SDK for frame generation in homebrew renderers and game
adapters, targeting PS5. The first milestone is 30 → 60 FPS using color alone.
Adapters that can supply depth and motion vectors share the same public API.

**Current scope** — A portable, CPU-only planner chooses an input path and
computes one candidate timestamp from two real frames. There is no GPU
interpolation, upscaling, FSR implementation or console backend yet.

## Build and run

Use CMake 3.21 or newer, a C99 compiler and a compatible build tool.
The host build needs no graphics SDK. From the repository root, run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix out
```

Run `./build/openframe_minimal` with a single-configuration generator.
With Visual Studio, run `.\build\Release\openframe_minimal.exe`.

The [minimal example](examples/minimal.c) uses synthetic resources. Two frame
timestamps of 1,000,000 and 1,033,333 microseconds yield a candidate at
1,016,666 microseconds. Resetting history returns the second real frame.
This checks arithmetic and input selection only.

## Developer checks

Run `cmake -P cmake/check.cmake` from the repository root with a C++11
compiler in addition to the build prerequisites. The same command runs in
CI. It builds the Release SDK, runs the planner and example, installs into
`build/check/install` and tests a separate C++ consumer against that install.
Any failed step stops the check.

For the [OpenSpec workflow](https://github.com/Fission-AI/OpenSpec), use
Node.js 24 and pnpm 11. The CLI is a local development dependency.

```sh
pnpm install --frozen-lockfile
pnpm run check
```

`pnpm run check` validates the specs and changes in strict mode before
running the host checks. Use `pnpm run spec:check` for validation alone.
The [frame planning spec](openspec/specs/frame-planning/spec.md) describes
the current contract. To propose a change, run
`pnpm exec openspec new change <change-name>` with a descriptive kebab-case
name, then `pnpm exec openspec status --change <change-name>`.

To enable the optional Codex integration on a fresh checkout, run
`pnpm run spec:setup` and reopen the project in Codex. This generates the
project skills under `.agents/skills/`. Use `$openspec-propose` to start
a proposal. No global CLI installation is needed.

## Use the SDK

Add the repository as a subdirectory of a CMake project with C enabled.
Replace `my_renderer` with the name of your target.

```cmake
add_subdirectory(external/OpenFramePS5)
target_link_libraries(my_renderer PRIVATE OpenFrame::openframe)
```

For an installed SDK, set `CMAKE_PREFIX_PATH` to the absolute installation
prefix and replace `add_subdirectory(...)` with `find_package(OpenFrame CONFIG REQUIRED)`.

Include [openframe/openframe.h](include/openframe/openframe.h) from C or C++.
The API is experimental. See the [integration guide](docs/integration.md)
for timing, resource ownership and fallback behavior.

## Development milestones

1. **Color-only interpolation** — Run a reference GPU implementation on PC.
   Drop alternate frames from a 60 FPS sequence and compare reconstructed
   midpoints with the withheld originals, including HUD text and camera cuts.
2. **PS5 feasibility** — Validate compute, synchronization and presentation
   with a standalone sample on hardware. Measure GPU cost, memory, presentation
   intervals and input latency alongside a real-frame baseline.
3. **Richer inputs** — Compare depth and motion assisted paths against the
   same sequences. Evaluate FidelityFX upscaling and frame generation as
   separate features after reviewing the source revision and its license.

Keep game-specific resource acquisition in adapters. The core consumes
caller-provided descriptors. See [LICENSE](LICENSE) for the MIT terms.
