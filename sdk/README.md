# OpenFrame AGC SDK 0.4.0 preview · ABI 1

This optional C99 component is GPL-3.0-or-later. See COPYING in the
local package or games/present/native_graph/COPYING in the source tree.
The separate MIT OpenFrame library has its own CMake installation.

## Build a local package

From the repository root, prepare the pinned PS5_Vulkan toolchain and
platform headers as described in games/present/viewers.md. Use its
Prospero Clang 18 wrapper, llvm-ar, llvm-nm, Python 3.12+, Bash, Git,
spirv-val and a prepared private LSFG 4.0 kit as in docs/lsfg-integration.md.
The kit needs its bin, lib, data, tools, work/glsl and work/ngs directories.
Set OF_NGP_KIT to that directory. Set FGNG_SOURCE to the unmodified
Swordpdf/ps5-fgng checkout at 818e3108fc49ed38324f4fdb3623a7db08ff30a0.
Use PS5_VULKAN at 7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc with platform SDK
b83202be73e930050e00de0f1b4d9ec46c0391bf. Choose a fresh output directory.

```sh
export OF_NGP_KIT FGNG_SOURCE
bash sdk/build.sh "$PS5_VULKAN" build/openframe-agc
(cd build/openframe-agc && sha256sum -c SHA256SUMS)
```

The local archive embeds private shader data. Keep it and linked applications
local. The source release excludes generated packs, archives, tools, assets
and console images. No scene assets or Vulkan driver are needed to compile
this SDK. In the complete repository use cmake -P cmake/check.cmake. For a source
preview ZIP run the synthetic tests directly from its root.

```sh
cc -std=c99 -DLAB_SDK72 -Isdk/include -Igames/present/native_graph \
  sdk/agc.c sdk/example.c sdk/test_agc.c -o contract
./contract
```

## Borrow completed frames

The optional adapter uses <openframe/agc_source.h>. Link libopenframe_agc.a
then libopenframe_source.a and the platform libraries. The second archive
contains only the MIT source module. Omit it if the target already links
the full portable OpenFrame 0.4 library. The native build compiles
source_example.c against installed headers and performs a relocatable link
with both archives. Lab 79 exercises the final application link.

1. Query the fixed 1920 × 1080 SDR Flow 33 profile before allocating.
   Register two existing inputs and one dedicated midpoint with
   of_bridge_open. Supply a fresh nonzero view per renderer/output lifetime.
   The producer must verify disjoint physical storage, one sample and level,
   opaque RGBA8 and the SDR contract below. AGC checks address ranges.
   Separate virtual mappings can still refer to the same storage.
2. Set surface to the registered input base and layout to the agreed tag.
   Call of_bridge_offer after rendering. The acquire callback must confirm
   the exact frame, completion and visibility before granting read access.
   WARMUP retains one input. PENDING on a consecutive offer preserves it.
   BUSY means a pair awaits generation or discard. Keep the real path
   available and bound retries by the display deadline.
3. After PAIR, wait for midpoint retirement before of_bridge_generate.
   Only OK permits using M. On success the adapter retains the newer
   input in both histories. The producer must also wait for any other
   render or display uses before overwriting a released image.
4. A sequence gap clears both histories before acquiring the new input,
   even if that acquisition is delayed. Call of_bridge_reset before a cut
   or to abandon an unsubmitted pair. On BYPASS show real frames and
   restart with two fresh inputs. On UNSUPPORTED metadata stop this run.
   Close and reopen with a new view after output recreation. Never mix
   raw AGC mutations with bridge calls.
5. After INVALID or FAILED from generation withhold M and close. Only a
   successful of_bridge_close releases remaining leases. IN_FLIGHT
   quarantines all associated mappings until process teardown. Continue
   ordinary presentation only with independent, safe storage.

Run the combined host contract in the source ZIP with synthetic addresses.

```sh
cc -std=c99 -DLAB_SDK72 -DOF_TEST_BRIDGE -Iinclude -Isdk/include \
  -Igames/present/native_graph sdk/agc.c sdk/agc_source.c sdk/example.c \
  sdk/test_agc.c sdk/test_bridge.c src/frame_source.c -o bridge
./bridge bridge
```

See [Lab 79 measurements](../docs/handoff-0.4.md) for hardware evidence.

## Use the SDK

Include <openframe/agc.h> and link lib/libopenframe_agc.a before the platform
AGC, AGC driver, kernel and C runtime libraries. See example.c. The caller
initializes AGC once, owns presentation and serializes all calls. The SDK
supports one active stream, LSFG 4.0 X2, midpoint phase 0.5. Flow 33 is
available for all profiles. Flow 50 is opt-in for fixed 1080p SDR sessions.

1. Call of_agc_query before allocating. Pass the actual dimensions, flow,
   layouts, primaries, input and output transfer functions and range. The
   query reads the embedded graph without initializing AGC or allocating
   GPU memory. Unsupported combinations return OF_AGC_BYPASS. Use the
   returned capacities and pitches only on OF_AGC_OK. See example.c.
   Use of_agc_initialize_profile with at least peak_bytes for a fixed
   profile. A smaller budget fails before any allocator callback. To change
   profiles, shut down and reopen. The original of_agc_initialize reserves
   the UHD budget for live switches at Flow 33. Leave both callbacks null for direct
   memory or provide both.
   Custom allocations must be fresh, disjoint, CPU writable, GPU visible,
   2 MiB aligned, and valid for the entire requested span. Honor the high
   32 address bits of the fixed allocation hint. Keep callback state alive
   until shutdown. Do not reenter the SDK from callbacks.
2. Register disjoint, 64 KiB aligned, single-sample, single-level
   surfaces in slots 0, 1 and 2. Match the resolution and color mode across
   all three slots. Supply byte capacities, never end addresses.
   For SDR use OF_AGC_SDR8 in every slot (tiled RGBA8 UNORM, R in the low
   byte, pitch zero). Supply opaque, full-range 0–255 sRGB code values with
   BT.709 primaries. The graph reads normalized code values without sampler
   sRGB decoding. The caller handles BGRA swizzling, limited range expansion
   and display conversion. Ignore output alpha. No staging is allocated.
   For HDR supply two matching BT.2020 FP16 inputs at 80 cd/m² per linear
   unit and one full-range PQ A2R10G10B10 output. Linear pitch is width × 8
   bytes. All tiled layouts have a zero pitch field.

   | Minimum bytes per surface | 1920×1080 | 2560×1440 | 3840×2160 |
   | --- | ---: | ---: | ---: |
   | SDR, all slots, OF_AGC_SDR8 | 8847360 | 15728640 | 33423360 |
   | HDR, slots 0 and 1, OF_AGC_LINEAR_FP16 | 16588800 | 29491200 | 66355200 |
   | HDR, slots 0 and 1, OF_AGC_RX_FP16 | 16711680 | 30146560 | 66846720 |
   | HDR, slot 2, OF_AGC_RX_PQ10 | 8847360 | 15728640 | 33423360 |

   RX is uncompressed 64 KiB R_X with no additional swizzle or metadata.
   The caller must verify the physical layout. Vulkan optimal tiling alone
   cannot establish compatibility. The SDK cannot infer it from an address.
3. Wait for producer visibility before marking a frame ready. Submit the
   older slot followed by the other slot with consecutive sequence IDs.
   Wait for display retirement before generating. Only OF_AGC_OK from
   of_agc_generate_frame permits displaying the output. The call waits
   for GPU completion. Reuse only the older input and submit one new frame
   per subsequent pair. Presenting real frames remains the caller's job.
4. Use of_agc_enable(0) to clear history and disable generation. Reset with
   of_agc_enable(1) before changing surfaces or restarting a sequence.
   Registration is frozen while history exists. In a flexible session only,
   to switch resolution, color
   mode or input layout, call of_agc_clear_surfaces(), register all three
   slots again and submit two fresh frames. This preserves the enable state.
   Mixed descriptors return OF_AGC_INVALID. Unsupported sizes and departures
   from a fixed profile return OF_AGC_BYPASS. On a camera cut, reset history
   before submitting the first new frame. Handle bypass by presenting real frames, restoring
   supported registrations if needed and starting with two fresh frames.
   Do not treat an invalid descriptor as a usable surface.
5. Read of_agc_get_stats before shutdown. Counters cover successful pairs,
   history seeds and three runtime allocations. They exclude caller surfaces,
   the renderer and display. After OF_AGC_FAILED stop and shut down before
   reopening. After OF_AGC_IN_FLIGHT keep all mappings until process teardown.
   Never reuse an outstanding surface. Normal shutdown releases SDK storage
   while leaving registered surfaces under application ownership.

## Budget and telemetry

The following MiB values come from the pinned graphs queried on a host.
Surface totals assume separate allocations rounded up to 2 MiB. Flow
is fixed throughout the session. Set the profile's flow field to 50 before
both of_agc_query and of_agc_initialize_profile for 1920×1080 SDR.
Reopen to change flow. Across all profiles, independent motion chains
use separate linear temporaries packed at 4 KiB boundaries. External
surface alignment and tile layout remain unchanged.

| Resolution | Fixed | Work | Commands | SDK peak | Midpoint | SDK + midpoint | SDK + three new SDR surfaces |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1080p SDR Flow 33 | 2 | 10 | 2 | 14 | 10 | 24 | 44 |
| 1080p SDR Flow 50 | 2 | 16 | 2 | 20 | 10 | 30 | 50 |
| 1080p HDR | 2 | 10 | 2 | 14 | 10 | 24 | — |
| 1440p | 2 | 14 | 2 | 18 | 16 | 34 | 66 |
| UHD | 2 | 28 | 2 | 32 | 32 | 64 | 128 |

The SDK budget covers the three aligned GPU mappings. Add each new input,
the dedicated midpoint, presenter resources and any conversion buffers once.
Exclude only compatible existing allocations retained for the required
lifetime. A separate tiled 1080p RGBA8 conversion target adds 10 MiB.
Static code, embedded packs and CPU metadata are outside these GPU totals.
Applications set their own limits.

Read of_agc_get_telemetry after successful generation. sequence identifies
the newer frame. generation_ns spans the real and added graph lists, with
real_ns and added_ns split at their boundary. seed_ns is separate on a
fresh history. Times use 100 GPU ticks per microsecond. Zero means no
sample. CPU waits, presentation and display intervals are excluded. Counters
track successful SDK allocations and runtime bypasses since initialization.
Count confirmed midpoint flips separately in the application. On uncertain
completion block engine changes and retain every mapping until teardown.

The SDK selects a matching graph. Each graph
operates at the registered resolution. No scaling or SDR/HDR conversion
between profiles is performed. The 0.3 PS5 tests include the synthetic
1080p SDR comparison (games/present/surface75.md) and short tiled Flow 33
windows across all six output profiles (games/present/surface78.md).

The presenter can overlap a fenced producer with display confirmation.
The SDK itself submits synchronously. See games/present/surface70-72.md
for the test applications, measured scopes and limits.
