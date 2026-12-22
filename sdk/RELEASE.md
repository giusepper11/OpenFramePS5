OpenFrame v0.2.0 introduces the experimental **native AGC SDK, ABI 1**, for cooperating PS5 homebrew renderers.

- Generate a single 4K HDR midpoint from linear or uncompressed 64 KiB R_X RGBA16F endpoints.
- Supply your own allocator, control history and generation, and handle bypass and uncertain completion explicitly.
- Reproduce the Hangar RT and Sponza runs and compare sample signatures against the linear baseline.

Both scenes completed 30-minute runs on PS5. Hangar RT reached 39.79 fps with uneven presentation intervals and visible midpoint differences during fast occlusion. Sponza reached 59.94 fps. Each client tracked 170 MiB outside the display and scene allocations, including 128 MiB of shared input surfaces.

Start with [the SDK guide](https://github.com/giusepper11/OpenFramePS5/blob/v0.2.0/sdk/README.md) and [the PS5 report](https://github.com/giusepper11/OpenFramePS5/blob/v0.2.0/games/present/surface70-72.md).

The attached ZIP contains selected SDK sources and local build instructions. The native component is GPL-3.0-or-later and remains separate from the MIT library. The build requires the pinned external tools and locally prepared private shader inputs. The release excludes the generated library, proprietary packs, scene assets and console images. SDR and other resolutions use caller fallback. Arbitrary tiled or compressed render targets are unsupported.
