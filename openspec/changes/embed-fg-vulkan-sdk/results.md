# Embedded SDK results

## Phase 7 and independent consumer

Linux software Vulkan (lavapipe), synthetic linear inputs, four recordings per configuration. Two sequences of reset and midpoint used a color change at the cut. The host submitted and waited for each fence. The test rejected missing views, outstanding jobs and repeated completion, compared the entire generated textures between modes and checked the center pixel after each pair.

| Extent | Input handling | Owned bytes | MiB | Image copies per real frame |
|---|---|---:|---:|---:|
| 1920×1080 | GPU copies | 178040848 | 169.79 | 2 |
| 1920×1080 | Borrowed views | 144863248 | 138.15 | 0 |
| 1280×720 | GPU copies | 79183376 | 75.52 | 2 |
| 1280×720 | Borrowed views | 64437776 | 61.45 | 0 |

The preflight query matched each peak. A one-byte shortfall failed creation. The custom allocator exercised aligned nonzero offsets and cleanup. The SDK issued no queue submits or queue-idle waits. Both full midpoint images per resolution matched byte for byte. The reference program reads output back only to verify it. Inputs, output, retained previous depth in borrowed mode, allocation padding and driver costs are external. These results are functional tests, not motion-quality or hardware performance measurements.

## Phase 8

The [public interface review](../../../docs/fg-compatibility.md) identifies ViceFX as a Vulkan candidate and FGNG as a native backend. No external game was modified or run. Interoperability, conversions, latency, display rate and total host footprint remain unmeasured. The renderer owns scaling and presentation. Extent changes require context recreation.

## Phase 9

The PS5 archive measures 356902 bytes, SHA-256 ca35301d59ec81cdc0b05853e27f7358749bdb9bfff60cbe9a4a8986a5d0b0d4. A C99 example compiled against installed headers and passed a PS5 relocatable link. Only standard target runtime dependencies remained. The ZIP includes headers, example, independent Vulkan test, guide, compatibility review and notices. No new PS5 application was installed or benchmarked.

The portable suite passed 25 tests and three installed consumer checks. Synthetic profile and budget checks passed. The legacy paired Sponza and Hangar software Vulkan BGRA exports matched the prior SDK regression files byte for byte. Reproduction commands are in the [integration guide](../../../docs/fg-vulkan.md).
