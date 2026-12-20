# Drift Gate v1 on PS5 Slim

## Scope

The [game](../games/drift-gate/README.md) is an original C99 homebrew.
Its terminal frontend accepts player input. The PS5 title runs the same
simulation and renderer with a deterministic steering replay. Two launches
of OpenFrame build 15 on a PS5 Slim, reported firmware 13.60, completed
all five modes. Each mode starts fresh, steers through one gate and scores
one point in 60 real ticks. The separate synthetic diagnostic runs first.

| Configuration | Evidence |
| --- | --- |
| Drift Gate v1, adapter v1, local SDK build 15, Slim 13.60, 1080p SDR VideoOut, default output mode | Measured replay for all five modes below |
| Base, Pro, other firmware, HDR, VRR, forced 120 Hz, other games | Unverified |
| Interactive PS5 controls, input-to-photon latency, physical panel output, sustained gameplay, production resolutions | Unverified |
| Portable install | C99 and C++ consumers, bypass only |
| Host Vulkan | Offscreen validation only |

The GPU reported RADV NAVI21, Vulkan 1.4.354, subgroup 64 and core
Synchronization2. The local archive uses classic 3.1.6 shaders targeting
Vulkan 1.2. The [native build](ps5-radv.md) pins the runtime and generator
inputs. The SHA-256 identifiers below refer to the actual measured build.

| Component | SHA-256 |
| --- | --- |
| Game source | `07a9fe6de636281779b250e3c66e5b5f7cc53c61a21c3a2f7569191c7b64465a` |
| Adapter source | `6f6a4e5599d5fcd60cae8c2f2df596aac1cfdc0b5a38cd50c798b576ca5839a0` |
| Native archive | `3bf66c4e32a44aa99ddc9f0691c6c3d50e34f16ecbc8de5874076ef4c12bfda1` |
| ELF | `3c7103e300e59b9dbc4e33c1ab9866a2e166aef688c630af2aa1693797c99d52` |
| exFAT | `bbec94d6eac93a4f34bf42ad285947630688697ec9b4232dd72e7c8fc6c24759` |

## Integration

The [adapter](../games/drift-gate/adapter.c) includes the installed public
contract through its own header. The title supplies the Vulkan handles,
clock, logging and VideoOut operations. The SDK owns dispatch, staging,
private history, fence polling and slot selection. To reproduce, follow
the link and staging instructions above, start the title once and collect
the three `drift mode=` lines per mode through shell exit. Require success
for compute, parity, display and game, plus a normal process exit.
`drift_run` accepts one mode per invocation. No game symbols belong to the
SDK archive.

- Colors and HUD use linear FP32 RGBA. The 64×64 raster supplies forward
  R32F layer depth and RG32F current-to-previous motion in render pixels.
  Road scroll gives (0, −1). The ship uses its previous minus current X.
  The orthographic game maps layer depth to the fixed SDK profile with
  near/far 1/100, π/2 vertical FOV, unit scales, no jitter or masks.
  The 16 ms source delta is simulation time. Replay proceeds at measured
  display speed. Each host-ready value equals its real ID.
- Bypass presents the game's nearest-neighbor 128×128 expansion. Native
  AA processes 64×64 before the same expansion. Upscale uses 64→128.
  External FG receives the expanded game scene and 64×64 depth and motion.
  Combined FG receives the SDK reconstruction. Both skip the first midpoint.
- The game composites the current straight-alpha HUD once at 128×128.
  FG uses the overlay callback. Other modes use the game's HUD directly.
  The CPU applies square-root encoding, clamps to 8-bit SDR and tiles a
  centered 1024×1024 image into 1920×1080 BGRA buffers. There are three
  16 MiB scanout allocations. CPU copies and readback are part of playback.

## Results

Each pair of values gives run 1 and run 2. The interval range combines
both runs. See the [measurements](drift-gate.csv) for exact counts and
microseconds. Each game replay had zero missed generated slots and zero
confirmations more than 16,684 µs late. The earlier synthetic probe
deliberately injects one missed slot and one failure separately.

| Mode | Real / shown per run | Real Hz | Shown Hz | Shown interval ms | Real latency ms | GPU µs per real | Peak Vulkan bytes |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 0 Bypass | 60 / 60 | 26.69 / 26.69 | 26.63 / 26.63 | 37.467–37.769 | 37.464 / 37.472 | No dispatch | 0 |
| 1 Upscale | 60 / 60 | 26.75 / 26.74 | 26.63 / 26.63 | 37.449–37.790 | 37.386 / 37.391 | 175.638 / 77.176 | 2,233,792 |
| 2 Native AA | 60 / 60 | 26.75 / 26.75 | 26.63 / 26.63 | 37.458–37.776 | 37.384 / 37.386 | 75.032 / 177.888 | 1,594,816 |
| 3 External FG | 60 / 119 | 30.06 / 30.06 | 59.94 / 59.95 | 16.465–16.784 | 33.263 / 33.261 | 392.286 / 358.645 | 2,326,016 |
| 4 Combined | 60 / 119 | 29.83 / 29.83 | 59.94 / 59.94 | 16.449–16.814 | 33.526 / 33.527 | 440.012 / 447.988 | 3,658,688 |

The game requests each real slot 27 ms after starting its tick. It prepares
the CPU surface ahead of submission. The scheduler inserts midpoints between
targets. Vsync, polling and work per tick affect the next start. The real
cadence differed between paths, so the rate ratio cannot isolate an FG
speedup. The short runs include first-frame costs. GPU averages varied
substantially between launches for the two temporal-only modes.

Real Hz is 60 divided by elapsed seconds from loop entry through the last
retirement. Shown Hz uses the number of intervals divided by the span from
the first to last confirmed flip. Latency runs from before the simulation
step through observation of the corresponding real flip argument. GPU time
uses Vulkan timestamps bracketing effects, excluding upload, readback and
CPU presentation. Peak bytes track effect and staging allocations. The
adapter also reserves 1,556,672 host bytes. These figures exclude driver
internals, pipeline caches, the other probe allocations and process overhead.

## Image checks

Both runs gave identical counts. Before HUD composition the mean absolute
real RGB difference from the game's expanded image was zero in bypass and
external FG, 0.003798 for upscale and combined, and 0.002498 for Native AA.
Native AA clipped 1,260 post-composition channel values per run out of
2,949,120. Other modes clipped none. No invalid components were reported.

Of 2,899,968 generated RGB components per FG run, 176,448 differed from
the current game image for external FG and 2,643,642 for combined FG.
Respectively 244 and 35,855 lay outside the range between the two original
game endpoints by more than 0.05 in linear RGB. This flags potential edge
artifacts for inspection. Motion, disocclusion and reconstruction can also
produce those deviations. Neither endpoint supplies true midpoint ground
truth. Ghosting and visual acceptability on a panel remain unverified.
