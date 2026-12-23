![OpenFrame — Frame Generation SDK for PlayStation 5](docs/media/openframe.svg)

**OpenFrame** is an experimental frame generation SDK for PlayStation 5
homebrew. It generates an intermediate frame between two rendered frames
while your Vulkan renderer keeps control of the queue, HUD and presentation.

[Integrate with Vulkan](docs/fg-vulkan.md) · [C example](examples/fg_vulkan.c) · [PS5 measurements](openspec/changes/migrate-viewers-embedded-fg/results.md) · [Build from source](docs/fg-vulkan.md#reproduce-from-the-source-tree)

| Hangar RT · FG Compact | Sponza · FSR 3.1.6 + FG |
|:---:|:---:|
| [![Generated frame of a spacecraft and its reflection in the hangar](docs/media/hangar-mid.jpg)](docs/media/hangar-mid.jpg) | [![Generated frame of moving rotors in the Sponza atrium](docs/media/sponza-mid.jpg)](docs/media/sponza-mid.jpg) |

Both images are generated frames captured on PS5. Open either for the 4K JPEG.
[Capture details and credits](docs/media/README.md)

## Native AGC SDK 0.4 preview

[Lab 79](docs/handoff-0.4.md) used two existing Hangar RT color images
on PS5 at 1080p SDR. Flow 33 X2 sustained 59.94 displayed FPS over 9,000
pairs at 29.97 real FPS with 24 MiB of tracked incremental GPU memory.
The renderer retained its existing BGRA presentation pass.

The [C99 AGC SDK](sdk/README.md) generates a single X2 midpoint from
caller-owned 1080p, 1440p or 4K surfaces in SDR or HDR. Query the profile
before allocation and read GPU timings after generation. See the
[synthetic Flow comparison](games/present/surface75.md),
[1080p SDR scene comparison](games/present/surface76.md),
[Flow 33 profile matrix](games/present/surface78.md) and the earlier
[4K HDR hardware report](games/present/surface70-72.md)
for Hangar RT and Sponza. This separate GPL-3.0-or-later component needs
local shader inputs. The MIT Vulkan library and its installation stay independent.

## FG Compact on PS5

Both demos used the same static library to process **1080p** frames and
present **4K SDR** output. At 29.97 rendered frames per second, each generated
midpoint brings the display rate to **59.94 FPS**. Simulation stays at 29.97 Hz.

| Homebrew demo | Test scenes | Display FPS | GPU time per pair | Tracked peak |
|---|---|---:|---:|---:|
| [Hangar RT](games/hangar/README.md) | 4 lighting modes | 59.94 | 4.52 ms | 170.98 MiB |
| [Sponza](games/sponza/README.md) | 6 camera views | 59.94 | 4.98 ms | 187.85 MiB |

GPU time covers resolve, interpolation and presentation work, excluding scene
rendering. Memory includes SDK and extra viewer resources, excluding existing
renderer inputs, display buffers and driver allocations. These results cover
one run per scene. [Baseline details](openspec/changes/migrate-viewers-embedded-fg/results.md) · [Three additional runs per demo](docs/ps5-repeatability.md) · [Repeat the benchmark](docs/compact.md#repeatability-check)

For an isolated VideoOut test, [Present Lab](games/present/README.md)
compares repeated and synthetic intermediate frames on 2, 3 and 4 buffers.

## Technical specifications

| Component | Details |
|---|---|
| Language | C99 implementation with a [C API](include/openframe/fg_vulkan.h) callable from C and C++ |
| Graphics | Vulkan 1.2 with a compute queue and transfer support |
| Frame generation | FG Compact uses FSR 3.1.6 optical flow and interpolation independently of the full upscaler |
| Renderer inputs | Color, depth and motion vectors. See the [image contract](docs/fg-vulkan.md#image-contract) for formats and masks. |
| Output | 720p or 1080p texture with embedded Vulkan, or paired 4K display frames from 1080p inputs with FG Compact |

## Integrate

- **Already own presentation?** [Embedded Vulkan](docs/fg-vulkan.md) records into your command buffer. Start with the [example adapter](examples/fg_vulkan.c).
- **Need paired 4K output?** [FG Compact](docs/compact.md) writes both frames to tiled UHD display slots.
- **Testing LSFG 4.0 X2?** [Build the Sponza reference and connect a cooperating renderer](docs/lsfg-integration.md).
- **Exploring on a PC?** Run `docker compose run --rm --build dev` for portable CPU checks with synthetic inputs. See [native builds and CMake integration](docs/development.md).

OpenFrame requires renderer integration. It does not intercept frames or
enable FG in retail games. [Host requirements](docs/fg-compatibility.md)

## Community contributions and technical references

We thank the authors and contributors of three projects that informed our
research into doubling the display frame rate (X2) in GTA VI on PS5.

- **[HSgod and the ViceTuner contributors](https://github.com/HSgod/ViceTuner#frame-generation)** document how Smooth 2x uses the game's motion vectors and depth to interpolate frames and how Low-Latency 2x predicts the next view.
- **[Swordpdf and the FGNG contributors](https://github.com/Swordpdf/ps5-fgng)** document how [LSFG 4.0](https://github.com/Swordpdf/ps5-fgng/blob/lsfg4/docs/LSFG4.md) works from finished frames alone and where that approach can introduce artifacts in the HUD and across scene cuts.
- **[Lilpez and the LPZ Framegen contributors](https://github.com/Lilpez/LPZ-Framegen)** describe how Guard treats stationary text separately from moving HUD elements. This distinction informed the [Lab 34 static HUD experiment](games/present/lab34/README.md#static-hud-experiment).

Our [FGNG compatibility audit](games/present/fgng-audit.md) separates
third-party reports from what we verified on our PS5.

[Completed color source](docs/frame-source.md) · [AGC integration and Lab 79 results](docs/handoff-0.4.md)

## Further reading

[FSR reference](docs/fsr31-reference.md) · [PS5 Vulkan backend](docs/ps5-radv.md) · [Quality lab](docs/quality-lab.md) · [Roadmap](docs/roadmap.md) · [MIT license](LICENSE)

Independent homebrew project. Third-party shaders and scene assets retain their own licenses.
