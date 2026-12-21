# Embedded FG compatibility

Public documentation review, 2026-12-20. Neither project was linked, run or
modified for this review. The intended host supplies rendering resources and
retains control of submission, display, UI and user input. The first evaluation
target is a single generated midpoint between consecutive real images.

## Which host should be evaluated first?

| Host | Evidence from the project | Engineering decision |
|---|---|---|
| ViceFX | Its [build notes](https://github.com/windystrife/ps5-vicefx/blob/main/BUILD.md) list a Mesa-derived PS5 Vulkan driver, a loader shim and VMA. Its [README](https://github.com/windystrife/ps5-vicefx) describes FSR 3.1 interpolation, UI masks, HDR and multiple rendering resolutions. | Evaluate Vulkan interoperability here first. No shared device, image format, loadable plugin API or binary compatibility has been established. |
| FGNG | Its [technical reference](https://github.com/Swordpdf/ps5-fgng/blob/main/docs/REFERENCE.md) describes a GPU layer that emits commands without Vulkan and a build-time shader compiler. The [README](https://github.com/Swordpdf/ps5-fgng) describes depth, motion, HUD masks and paced display. | The Vulkan recorder cannot accept FGNG's native GPU commands. A future native backend would need separate resource binding, barriers, dispatch and validation. Reuse the frame semantics and tests first. |

Sharing a shader source format does not establish a shared command or resource
ABI. Both projects identify GPL-3.0-or-later in their documentation. Keep their
code and drivers outside the SDK. Record the precise host revision, licenses
and notices when evaluating a combined distribution.

## Vulkan evaluation checklist

Use an independent renderer with synthetic resources before attempting a host
build. The [Compact viewer contract](compact.md) is a reference for input
semantics. Its tiled VideoOut slots and synchronous queue policy are specific
to that path. Use the embedded API's declared output format and extent.

| Check | Evidence needed to accept a host |
|---|---|
| Device | Resolve the required functions on the host device. Confirm enabled features, queue family capabilities and format usage flags for every resource. Reject foreign handles. |
| Color | Start with linear SDR scene color before UI composition. Confirm transfer function, channel order and exposure using a ramp. Treat HDR as a separate validation target. |
| Depth | Check device depth direction, near and far planes against known geometry. Verify a moving foreground reveals the correct background. |
| Motion | Compare a known horizontal and vertical translation against previous minus current in render pixels. Check jitter removal with a static scene. Convert sign, axes or units only once. |
| Masks | Confirm whether reactivity and foreground views exist. A UI exclusion mask is not a reactive mask. Composite a fixed text overlay after interpolation and verify stable edges. |
| Extents | Match the supported render and output sizes. For a resize, retire outstanding work, rebuild affected resources and restart history. Fall back to real images for unsupported sizes. |
| Synchronization | The host makes producer writes visible, records outside a render pass, submits, then exposes output writes to the consumer. Check layouts and ownership at each boundary. Keep borrowed images, views and history alive until GPU completion. |
| History | Test the first frame, a valid pair, a cut, an abandoned recording and restart. Never display stale output after a reset or commit a pair that did not execute. |
| Presentation | Compare actual displayed real and generated counts with recorded and submitted counts. Check missed deadlines and frame intervals independently of average FPS. |

## First capture from an external renderer

Start with a fixed [processing extent](fg-vulkan.md#image-contract), linear
SDR and a 30 Hz render cadence on a fixed 60 Hz display. Record a short
camera pan past a moving opaque object with a visible text overlay.

- Capture two consecutive real frames with pre-UI scene color, device depth
  and motion vectors. Identify each frame and describe where color was taken
  relative to temporal AA or upscaling, motion blur and tone mapping. Supply
  the native formats, extents, transfer function, depth projection, near and
  far planes, motion direction and units, jitter, and any discontinuity flags.
- Capture the overlay separately or retain the host's UI composition pass
  for playback. Include a frame with the overlay applied for comparison.
- Check a known translation before testing the pan. A feature moving four
  pixels right and two up should have motion `(-4, +2)` in the recorder's
  previous-minus-current convention after jitter removal. Check that nearer
  geometry has smaller forward device depth after conversion. Then inspect
  newly exposed areas and verify that text stays sharp on both output frames.

Use the captures to check input conversions and inspect the generated
midpoint. To exercise [the recorder](fg-vulkan.md#integrate), upload converted
inputs on a compatible Vulkan device. Validate display scheduling separately
on the intended renderer and display.

## 30 Hz rendering on a 60 Hz display

With sufficient display buffering, consecutive real frames `A`, `B` and `C`
produce the following display order. The slot times are relative to the
first displayed frame, with simulation and input on the host's usual cadence.

| Display time | Ready on time | Midpoint for `A`–`B` misses its deadline |
|---:|---|---|
| 0 ms | `A` | `A` |
| 16.67 ms | Midpoint of `A` and `B` | Keep `A` visible |
| 33.33 ms | `B` | `B` |
| 50.00 ms | Midpoint of `B` and `C` | Midpoint of `B` and `C`, if ready |
| 66.67 ms | `C` | `C` |

`B` must finish rendering early enough for interpolation and composition to
meet the 16.67 ms slot. Include the resulting display buffering in the
latency comparison with real-only playback. On a missed midpoint, keep the
next real frame on its scheduled slot and retire submitted GPU work normally.
Call `of_fg_complete` after GPU completion even if the host skipped displaying
the generated image. If a real endpoint is missing or the camera cuts, set
`reset` on the next recording and display the real frame for that reset.

For each test run, log the endpoint IDs, GPU render and midpoint completion
times, requested display times, actual flips, and any skipped midpoint.
Use a shared timebase or record how the clocks were correlated. Deliberately
miss one midpoint deadline and verify that the real-frame flip IDs and
cadence match the planned schedule. Compare a consistently defined
sample-to-flip delta against the real-only run. Controller and panel response
require separate instrumentation.

## Cost and acceptance

1. Reproduce a fixed camera sequence with generation disabled and enabled.
   Record host revision, driver, output mode, render size and sample count.
2. Measure conversion, interpolation and host composition separately using GPU
   timestamps. Count extra image copies and queue-wide waits. Check that a
   compatible host needs no CPU readback for normal rendering.
3. Report owned peak bytes, borrowed images, conversion scratch and driver
   overhead separately. Include transient overlap during resize. An SDK memory
   estimate alone cannot predict available host memory.
4. Compare endpoint and midpoint captures using the same inputs. Verify cuts,
   occlusions, thin geometry, moving text and color ramps. A software Vulkan
   result establishes functional behavior only. Require target hardware traces
   before claiming a display rate, latency or memory fit for either host.
