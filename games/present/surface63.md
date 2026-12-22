# Lab 63 — Vulkan UHD PQ, Flow 33 X2

See [Lab 64](surface64.md) for the standalone AGC comparison.

Prepare all three [private FP16 packs](../../docs/lsfg-integration.md#experimental-fp16-packs-for-hangar-rt)
for inventory validation. Only Flow 33 runs. Use the [viewer toolchain](viewers.md#reproduction)
and leave other lab switches unset. Keep the image and private shaders local.

```sh
bash games/present/check_hdr63.sh
OF_SURFACE63=1 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
```

The package reuses PPSA99321. Its synthetic Vulkan scene replaces the Hangar
renderer at runtime. It animates a highlight over a moving background at
30 source samples per second, with one interpolated frame per pair.
Source buffers are full-range BT.2020 PQ A2R10G10B10 at 3840×2160.
The graph uses linear FP16 with 80 cd/m² per unit. Check this scaling
against the intended LSFG content before drawing quality conclusions.
The real frame is copied to tiled scanout without decoding. The midpoint
is encoded directly at UHD resolution.

Use a 60 Hz HDR sink. The [Lab 46](surface46.md) experimental status and
format assumptions apply. The diagnostic skips presentation unless the
startup range is 2. Check for build=63, range 2 after flips, the top row
of 0, 10, 100, 203 and 1000 cd/m² patches followed by red, green and blue,
120 pairs, blank confirmation and normal process exit. Verify UHD HDR at
the sink. The software checks cannot establish HDMI metadata, panel
luminance or actual channel order. No console settings are changed.

The host test uses two consecutive pairs and checks every tiled midpoint
pixel against a second, linearly stored shader output. This verifies layout,
not optical-flow accuracy. The console reports elapsed midpoint time including
submission and fence wait, excluding source rendering and flip confirmation.
Divide intervals times 1,000,000 by duration_us for observed flips/s.
Late intervals exceed 25,025 µs.

Memory counters cover tracked Vulkan resource allocations and two imported
32 MiB display slots. The host includes an extra linear reference allocation
in auxiliary bytes. Subtract readback from the host peak before adding video
for a comparable resource inventory. Driver overhead, command and pipeline
internals, executable and other process memory are outside these counters.
Host allocations do not predict exact PS5 alignment or available memory.
