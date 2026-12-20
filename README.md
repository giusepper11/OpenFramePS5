![OpenFrame — Frame Generation SDK for PS5](docs/media/openframe.svg)

**OpenFrame** is an experimental C99 SDK for PS5 homebrew renderers. It uses
color, depth and motion vectors to generate a frame between two rendered
frames. Your Vulkan renderer keeps control of the queue, HUD and presentation.

[Integrate with Vulkan](docs/fg-vulkan.md) · [C example](examples/fg_vulkan.c) · [PS5 measurements](openspec/changes/migrate-viewers-embedded-fg/results.md) · [Build from source](docs/fg-vulkan.md#reproduce-from-the-source-tree)

| Hangar RT · FG Compact | Sponza · FSR 3.1.6 + FG |
|:---:|:---:|
| [![Generated frame of a spacecraft and its reflection in the hangar](docs/media/hangar-mid.jpg)](docs/media/hangar-mid.jpg) | [![Generated frame of moving rotors in the Sponza atrium](docs/media/sponza-mid.jpg)](docs/media/sponza-mid.jpg) |

Both images are generated frames captured on PS5. Open either for the 4K JPEG.
[Capture details and credits](docs/media/README.md)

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
one run per scene. [Timing, latency and image comparisons](openspec/changes/migrate-viewers-embedded-fg/results.md)

## Integrate

- **Already own presentation?** [Embedded Vulkan](docs/fg-vulkan.md) records into your command buffer and writes a 720p or 1080p RGBA16F midpoint. Start with the [image formats](docs/fg-vulkan.md#image-contract) and [example adapter](examples/fg_vulkan.c).
- **Need paired 4K output?** [FG Compact](docs/compact.md) writes both frames to tiled UHD display slots. It runs independently of the full FSR upscaler.
- **Exploring on a PC?** Run `docker compose run --rm --build dev` for portable CPU checks with synthetic inputs. See [native builds and CMake integration](docs/development.md).

OpenFrame requires renderer integration. It does not intercept frames or
enable FG in retail games. [Host requirements](docs/fg-compatibility.md)

## Further reading

[FSR reference](docs/fsr31-reference.md) · [PS5 Vulkan backend](docs/ps5-radv.md) · [Quality lab](docs/quality-lab.md) · [Roadmap](docs/roadmap.md) · [MIT license](LICENSE)

Independent homebrew project. Third-party shaders and scene assets retain their own licenses.
