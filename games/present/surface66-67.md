# Labs 66 and 67 — native AGC runtime and zero-copy test

Lab 66 packages a private C99 static archive with the verified compact
Flow 33 graph. Its only platform dependencies are AGC and kernel services.
The application initializes AGC and controls presentation. The library
uses a single synchronous stream. Keep the archive, generated shaders,
console images and captures private.

## Contract

Use [runtime66.h](native_graph/runtime66.h) and link libopenframe-agc66.a.
See [presenter67.c](native_graph/presenter67.c) for a cooperating renderer.

1. After AGC initialization, call of66_open with a direct memory budget in
   bytes. Only one instance may be active. Serialize all calls.
2. Supply two completed GPU-visible 3840×2160 linear RGBA16F images with a
   30720-byte pitch, BT.2020 primaries and 80 cd/m² per linear unit. Provide
   a separate retired 3840×2160 full-range PQ A2R10G10B10 destination with
   64 KiB R_X tiling, no additional swizzle, zero pitch field and at least
   33423360 bytes. All bases must be aligned to 64 KiB. The caller guarantees
   actual mapping, permissions, visibility, lifetime and lack of physical
   aliasing. The library checks the declared ranges and ownership flags.
3. Pass a nonzero session and the older sequence id to of66_process. Wait
   for the producer fence and confirmed real flip before setting readiness
   and retirement. The first pair seeds the graph. The write-only scratch
   and final output lists use the same retired destination in sequence.
   The next pair must retain the previous newer endpoint as its older one.
4. On OF66_OK, present the destination and reuse the older input. Do not
   reuse the destination while scanned out. Call of66_reset before any
   discontinuity. OF66_INVALID rejects the request. After OF66_FAILED close
   and reopen. For OF66_IN_FLIGHT keep all mappings until process teardown.
5. Read of66_memory before of66_close. The runtime never frees caller buffers.

## Reproduction

Use the [Lab 65](surface65.md) prerequisites. For the library and link
checks alone, no scene or display is needed.

```bash
export OF_NATIVE_LAB=64 OF_COMPACT65=1 OF_RUNTIME67=1
bash tests/ps5/link.sh "$PS5_VULKAN" --lab-hangar "$OUT/link67"
OF_CAPTURE65=1 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$OUT/capture67"
OF_STRESS65=1 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$OUT/stress67"
```

Use fresh directories. The two test images share the Hangar slot PPSA99321.
The test renderer creates two linear surfaces, generates a synthetic HDR
scene and hands the surfaces directly to the archive. It checks rejection of
a one-byte budget and a busy target and exercises close and reopen before
the first submission. The renderer converts the real frame for presentation
and runs the summary shader. The runtime writes the midpoint directly into
the retired display slot. Zero-copy applies to the handoff and midpoint
output. The renderer still performs scene shading and real-frame encoding.

Run the host contract checks with games/present/check.sh in the normal
host environment. Compare the final tiled pairs and the independent logs
using the [Lab 65 comparison commands](surface65.md), substituting the
Lab 65 and Lab 67 files. Keep capture and stress runs separate.

## Physical PS5 observations

One capture run and one three-phase synthetic run used identical archive
hashes. Tracked direct allocations were constant.

| Owner | MiB |
|---|---:|
| Runtime fixed resources | 2 |
| Runtime graph work | 34 |
| Runtime commands | 2 |
| Renderer code and commands | 4 |
| Two borrowed linear inputs | 128 |
| Two borrowed display slots | 64 |

The runtime allocated 38 MiB. Including inputs gives 166 MiB. All tracked
non-display resources used 170 MiB. Total tracked memory including scanout
was 234 MiB, 4 MiB above Lab 65 due to separate renderer resources. Counts
exclude executable, CPU state and platform overhead. Borrowed surfaces
still occupy memory. Applications without compatible linear endpoints may
need additional allocations or conversions.

The final real and midpoint captures each matched Lab 65 at all 8,294,400
visible pixels. The capture run had 120 distinct midpoints, 59.69 flips/s
and a 7.607 ms midpoint p95. Only the final pair was compared in full.

| Serialized source passes | MID p95 ms | Mean pair work ms | Late intervals |
|---:|---:|---:|---:|
| 1 | 7.597 | 9.616 | 1/239 |
| 4 | 7.592 | 10.738 | 1/239 |
| 8 | 7.579 | 12.332 | 1/239 |

Each phase reached 59.69 flips/s with 120 distinct midpoints and no
timestamp fallback. Pair work includes producer, real and midpoint calls
with completion waits, excluding flips. These runs do not measure a game
running concurrently. Both tests reported release and a matching process
exit. AppMgr logged 0x80aa001a for the exit path after NOTE_EXIT as in
Lab 65. The original image was restored and checked by SHA-256.
