# OpenFrame Sponza

Standalone PS5 Vulkan baseline for the Sponza 2022 scene by Frank Meinl.
Build 13 uses 1024×1024 BC7 base color, normal and metallic-roughness
maps with 11 mip levels. The sampler uses trilinear filtering and adds
4× anisotropy where supported. Lighting approximates the sky and gallery
lamps. The four main modes render at 1920×1080. The classic FSR 3.1.6
compute passes reconstruct 3840×2160 from jittered linear color, depth
and unjittered camera and object motion. With reconstruction disabled, the same
input size is expanded by nearest sampling. Two optional references
render directly at 3840×2160 with either raw raster output or Native AA.
RCAS sharpens reconstructed color before frame generation (FG). FG uses
the selected real image and skips the first midpoint after each cut or
mode change. After a successful import and pixel check, the GPU composes the
HUD on both images during scanout. The adapter uploads glyph columns and
colors once per pair. The CPU overlay remains available for fallback. Capture mode always requests linear pixels.
One real or repeated flip can remain
pending while the next frame renders. The viewer verifies its tag before
submitting another flip. Two independently spinning eight-spoke rotors use
current and previous model transforms for motion and the scene depth
buffer for visibility. Four panes on the near rotor blend 60% foreground with
40% background when float blending is available (glass=1). The renderer
requires independent attachment writes and eight color targets. It preserves
the rear velocity and color before writing the foreground.
No shadows, particles or collision detection.

## Controls

On the first run, the motion benchmark takes priority and returns to the
combined tour. Circle exits during the timed tour. Other input is ignored
until timing finishes. On subsequent launches the viewer repeats four seconds of PhysCamera003 in bypass,
upscale, combined, FG-only, native and Native AA order. A button or camera
input interrupts the comparison. After all six segments the tour returns
to combined mode with eight seconds per viewpoint. Stick input switches
to manual motion.

| Input | Action |
| --- | --- |
| Square | Toggle FSR 3.1.6 reconstruction or Native AA in the reference profile |
| Triangle | Toggle frame generation in the main profile |
| D-pad up | Enter native 2160p or return to the previous main mode |
| D-pad down | Cycle RCAS off / 25% / 50% / 75% (default 50%) |
| R3 | Lock or release the camera, including the tour |
| L3 | Save four matched BMPs at the current viewpoint |
| D-pad left | Toggle the 30 Hz real-frame target |
| D-pad right | Hide or show the HUD |
| Left / right stick | Move / look |
| L2 / R2 | Descend / ascend |
| L1 / R1 | Previous / next camera |
| Cross | Pause or restart the tour at the current camera |
| Circle | Request shell exit |

REAL counts confirmed real images per second. SHOWN includes confirmed
midpoints. Neither counts the explicit second refresh of a real image
at the 30 Hz cap with FG off. Each window spans at least one second and ends on a real flip.
The first flip sets the time origin. A dash indicates a fresh window.
FREE removes the extra delay but is still limited by VideoOut.
On effect failure the viewer uses the raster image and displays ERROR.

For a matched comparison, lock with R3, disable FG and switch reconstruction
with Square. Press up and compare native raster with Native AA using Square.
Press up again to restore the previous main profile. FG stays disabled in
both native references. RCAS only applies with reconstruction or AA active.
Wait for history to settle after each switch. The lock holds the viewpoint
while rendering continues, including jitter (32 phases at 2× and 8 at native).
Camera velocity excludes jitter and rejects invalid reprojections behind the eye.
The Vulkan viewport has positive height. The projected geometry moves by
the FSR jitter in pixels, so the unjittered sample position is the fragment
center minus jitter, matching the AMD upsample pass on both axes.

## Motion benchmark

With no `/data/OpenFrame-Sponza-819.osp` present, the viewer first renders
six offscreen cases. The screen can remain blank during this stage. Each
case saves five UHD BMPs under /data with the OpenFrame-Sponza prefix.
The previous and next real frames are reconstructed at steps 62 and 64
on a 60 Hz timeline. FG estimates step 63, which is also rasterized
independently at native UHD. Rendering starts at step zero and proceeds
at 30 Hz with RCAS at 50%. Both passes supply reactive and composition masks.
The first records FG without layer correction (-raw). The second resets
history and enables the layered resolve (-mid). Any existing file skips
that case. Use build 12 outputs and build 11 masks to measure the change on fixed
regions. Sets 801–806 belong to the first build 13 trial. The revised
shader uses sets 811–816 and limits recovery to gaps without projected
coverage. After the final flip the viewer stores an 832×208 BGRA crop
of the displayed HUD in OpenFrame-Sponza-819-hud.bgra. The comparison checks that native reference pixels match first.

| Set | Motion | Extra recording |
| --- | --- | --- |
| 811 | Fixed camera, moving objects | 62 frames |
| 812 | Yaw +0.15 rad/s | |
| 813 | Yaw −0.60 rad/s | 62 frames |
| 814 | Forward 1.5 m/s | |
| 815 | Right 1 m/s | |
| 816 | Yaw +1.20 rad/s | 62 frames |

The three .bgra files alternate midpoint and real frames starting at step
3. These are 640×360 center crops of the UHD output. Budget about 1.1 GiB
for all recordings. The subsequent timed pass uses a separate camera
tour without image writes. It advances the same simulated 1/30 s step
240 times per view with FG off, then on. The trace is saved after draining
the last real flip. Keep the trace and captures private.

The capped FSR path without FG explicitly holds each image for two
refreshes. Trace kind 2 denotes the repeated refresh, kind 0 a real
image and kind 1 a generated image. The analyzer checks all 5,754 tags
and excludes the 1,440 repeats from the image rate. Sampling waits are
relative to the last confirmed VideoOut timestamp and precede pad polling.
The FG path keeps a real flip pending even on history resets, allowing
the first subsequent pair to render during scanout. The capped FG sampling
offset is bounded at 10 ms after the previous midpoint flip on direct
output and 8.25 ms on CPU fallback. It shrinks
when submission is late and recovers in 0.1 ms increments.

Use Python with NumPy on local copies. Supply the TSC frequency from the
viewer log. Use the matching object-free controls from build 9.

```sh
python3 games/sponza/analyze_motion.py "$RECORDINGS" --recovery "$BUILD9_BMPS" --previous "$BUILD12_BMPS" --freeze "$BUILD11_BMPS"
python3 games/sponza/analyze_pace.py "$RECORDINGS/OpenFrame-Sponza-819.osp" "$TSC_HZ"
python3 games/sponza/test_analyze_motion.py
python3 games/sponza/test_analyze_pace.py
```

## Matched captures

Outside the motion benchmark, at startup with effects available, the viewer visits PhysCamera001
through PhysCamera006 in order before the demo. Sets 301 through 306
are reserved for those views. Any existing image in a set skips that
view, including partial sets. A write failure stops the run. The demo
resumes at PhysCamera003. L3 selects the first unused non-reserved set
from 001 to 999. Each set uses about 126.6 MiB under /data, or 759.4 MiB
for all six. Look for files named `OpenFrame-Sponza-301-*.bmp` for
the first camera. Sets 001, 101–106 and 201–206 are preserved.

| Suffix | Image |
| --- | --- |
| 1080p | Nearest expansion of 1920×1080 |
| fsr-rcas0 | 2× reconstruction without sharpening |
| fsr-rcas50 | 2× reconstruction with 50% RCAS |
| native | 3840×2160 raster without AA |

The camera stays fixed and FG stays off for all four real frames.
Each FSR pass starts with a reset and runs the same 32 jitter phases
at a fixed 1/30 s step. Images use top-down BGRA before the HUD and
VideoOut tiling. Saving can stall presentation. The viewer restores
the previous profile and restarts FPS sampling after the batch.
A failed write can leave a partial set. Only a four-file completion
message confirms success. These images do not measure motion quality.

Copy the original BMPs from builds 6 and 7 into separate directories.
Run `python3 games/sponza/compare_captures.py BEFORE_DIR AFTER_DIR`
with NumPy installed. The comparison rejects mismatched raster controls
and reports mean absolute error in 8-bit RGB levels against native raster.
The reference has no antialiasing, so this metric includes aliasing.

## Local build

Use the SponzaNew directory from the AMD FSR SDK 2.4.0 media bundle.
Keep the source, derived packs and console images private. Review the
supplied credits_license.txt before use. This converter expects that
specific glTF layout, companion binary and DDS files.

From the repository root on Linux, use Python 3.10+ with NumPy
(tested with 2.2.6), a C99 compiler, glslangValidator,
Vulkan headers, loader and a Vulkan 1.2 graphics driver with BC7. The optional check
also works on Lavapipe. Set SCENE_DIR to the SponzaNew directory.

```sh
mkdir -p build/sponza
python3 games/sponza/pack.py "$SCENE_DIR" build/sponza/scene-v4.bin
bash games/sponza/check.sh build/sponza/scene-v4.bin
```

The check writes six PPM views under build/sponza/check. Omit the argument
to run just the synthetic camera, malformed input, depth and layer tests.
The pack is little-endian OPS1 revision 2 with a 32-byte header, six poses,
world-space vertices, 32-bit triangle indices and three 33-layer BC7 arrays.
Each array stores all layers per mip in descending size order. Rebuild
from the original DDS files. Revision 1 does not contain these maps.

For the console build follow the [RADV prerequisites](../../docs/ps5-radv.md)
including the pinned PS5_Vulkan tree, native SDK, driver, LLVM 18, image
tools, FATtools and exfatprogs. Set PS5_VULKAN to that checkout. Choose a
new output directory for every build. Set AMD_TREE to the pinned SDK source
and MODULE_DIR to the validated Vulkan 1.2 RGBA shader output described in
the [reference procedure](../../docs/fsr31-reference.md). The image build
checks the inventory digest against the console-tested variant.

```sh
node tests/ps5/inventory.mjs "$MODULE_DIR" build/sponza/inventory.h
bash games/sponza/check_effects.sh build/sponza/scene-v4.bin build/sponza/inventory.h
bash tests/ps5/check_present.sh
bash games/sponza/package.sh "$PS5_VULKAN" build/sponza/scene-v4.bin "$SCENE_DIR" \
    build/sponza/v13b build/sponza/inventory.h "$AMD_TREE"
```

The stage directory contains OpenFrame-Sponza-PPSA99318.exfat. Verify its
hash after installation. Keep PPSA99317 separate. Check the title ID,
scene counts, controller handle, first confirmed flip and changing camera
indices in the console log. Check manual motion and return to tour separately.

The effects check covers the original synthetic 128×128 output, 1024×576,
1920×1080 and 3840×2160. The scene test checks the eight outer rows and columns
on each side, exact 2×2 replication with reconstruction off, mode changes,
camera cuts and midpoint content. The host scanout check maps all 8,294,400
visible pixels against the scalar VideoOut address calculation.
Append `--smoke` to the effects check for a short UHD run. Use
`python3 games/sponza/compare_captures.py --uhd DIRECTORY` to check all
24 build 8 BMPs and compare the three 1080p modes against UHD raster.

## Console observations

### Build 13 · Late sampling, GPU HUD and uncovered surfaces

The final revision ran on PS5 Slim at 3840×2160 SDR with the HUD enabled.
The compute shader composed the panel and text after interpolation. The
startup sample grid found no channel deviations above one level on either
frame. All 5,754 flips were confirmed. Build 12 used the same tour without
the HUD. Each result below covers one tour per mode.

| FG | Images/s | Interval p99 | Longest interval | Mean latency | Latency p99 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Off | 29.970 | 33.376 ms | 33.385 ms | 15.454 ms | 15.530 ms |
| On | 59.940 | 16.694 ms | 16.707 ms | 39.950 ms | 40.154 ms |

Over 1,434 non-reset samples, mean simulated camera update to real flip
fell from 41.686 to 39.950 ms with FG. Time to the midpoint fell from
25.001 to 23.265 ms. These figures exclude controller and panel latency.
None of the 2,873 FG intervals exceeded 25 ms.

An initial trial applied background recovery beneath projected surfaces,
raising first-view rotor MAE from 7.06 to 11.72. Restricting the correction
to gaps brought it back to 7.07. On identical native references and
291,388 fixed exposed pixels, mean absolute RGB error fell from 14.4589
to 12.7888 across the six views. All six improved. Rotor error increased
slightly from 5.1395 to 5.1456 across 1,055,234 pixels. The exposed mask
remains a screen-space estimate. Fast rear edges still show ghosting.

### Build 12 · Layered motion and direct VideoOut

One PS5 Slim run confirmed 5,754 ordered flips at 3840×2160 SDR.
Glass, mask inputs, layer processing and external memory import were active.
The startup probe compared a real and a generated frame at every 19th column
and 17th row. Neither had a sampled channel error above one 8-bit level.
Timing used direct GPU output without HUD. Captures used offscreen readback.

| FG | Images/s | Interval p99 | Longest interval | Mean latency | Latency p99 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Off | 29.970 | 33.376 ms | 33.409 ms | 15.453 ms | 15.542 ms |
| On | 59.940 | 16.696 ms | 16.707 ms | 41.686 ms | 41.774 ms |

Latency covers 1,434 non-reset simulated camera updates per mode through
the matching real flip. Mean time to the midpoint was 25.001 ms. No FG
interval exceeded 25 ms. Across 42 complete 30-frame FG windows per build,
median CPU tiling time per pair fell from 4.950 to 0.001 ms. GPU final
output took 0.898 ms. The scheduling cap stayed fixed. Earlier submission
mostly increased the time spent waiting for the real flip.

Native references matched build 11 exactly across six views. With regions
fixed to build 11, pooled RGB MAE on rotor pixels fell from 8.2950 to
5.1395. Estimated exposed background regressed from 14.0344 to 14.4589.
Whole-frame MAE fell from 3.4048 to 3.3419. With masks held on, enabling
the two-layer resolve reduced rotor error from 8.2012 to 5.1395. The
rear rim is more continuous but thin edges still alias. None of the 90
tested center-crop midpoints exactly repeated an endpoint. These measurements
cover this two-layer scene and exclude controller transport and panel delay.

### Build 11 · Rotors, glass and adaptive sampling

One PS5 Slim tour per mode at 3840×2160 SDR confirmed all 5,754 records
with glass enabled. Each mode included 1,440 real images. Mean latency
uses 1,434 non-reset samples per mode from simulated camera update to
the matching real VideoOut flip. Controller transport and panel delay
are excluded. Build 10 used the same camera paths with simpler objects.

| FG | Images/s | Interval p99 | Longest interval | Mean latency | Latency p95 | Latency p99 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Off | 29.970 | 33.377 ms | 33.389 ms | 15.444 ms | 15.473 ms | 15.512 ms |
| On | 59.936 | 16.695 ms | 20.046 ms | 41.749 ms | 41.759 ms | 44.640 ms |

Mean FG latency fell by 1.176 ms and p99 rose from 43.009 ms.
All 32 samples exceeding the build 10 maximum occurred within the first
33 non-reset pairs. The longest interval was the first midpoint.
No FG interval exceeded 25 ms. Mean time to the midpoint was 25.063 ms.

Six matched 4K midpoint pairs compared untreated FG to the corrected
output against native raster. Pixel-weighted 8-bit RGB MAE fell from
14.3149 to 14.0344 across 291,388 estimated exposed pixels. Five views
improved. Fast yaw regressed from 13.8173 to 13.8527. Object MAE rose
from 8.2247 to 8.2950 and whole-frame MAE changed from 3.4057 to 3.4048.
The screen-space mask uses build 9 controls and cannot separate transparent
layers. The rear rim still breaks up near overlap. None of the 90 tested
center-crop midpoints repeated either endpoint exactly.

### Build 10 · Paced presentation and moving objects

On PS5 Slim, FSR 3.1.6 reconstructed 1920×1080 to 3840×2160 SDR.
Each mode ran six camera paths with 240 real frames per path and two
independently moving opaque cubes. Build 9 used the same paths without cubes.
The timing pass recorded 5,754 flips without dropped records. With FG off,
1,440 refreshes held the last image and are excluded from the image rate.
With FG on, 1,434 interpolated frames followed the six history resets.

| FG | Images/s | Interval p99 | Longest interval | Mean sample to real flip, build 9 → 10 |
| --- | ---: | ---: | ---: | ---: |
| Off | 29.970 | 33.374 ms | 33.385 ms | 32.587 → 15.444 ms |
| On | 59.937 | 16.695 ms | 18.846 ms | 47.045 → 42.925 ms |

With FG on, intervals above 25 ms fell from two to zero, including cuts.
The latency clock runs from simulated camera sampling to the corresponding
real VideoOut flip, excluding resets, controller transport and panel delay.

In a separate capture pass, none of 90 center-crop midpoints exactly
repeated an endpoint. Against native 4K midpoint renders, pooled RGB MAE
on object pixels was 2.774 with FG versus 23.916 holding the previous frame.
On estimated newly exposed background it was 7.159 versus 60.260. These
masks use differences from the object-free controls and can include
reconstruction differences. Thin lines and overlapping edges still show
color fringes and discontinuities.

### Build 9 · Motion and presentation timing

On PS5 Slim at 3840×2160 SDR the trace captured all 4,314 expected
tags, including 1,434 generated frames. The inferred process-time field
of each status fell between submission and observation. It agreed with
the independently calibrated status counter within 10 µs. Polling
alone lagged real presentations by 6.96 ms on average with FG enabled.

| Metric | FSR | FSR + FG |
| --- | ---: | ---: |
| Presentations per second | 30.267 | 59.870 |
| Median interval (ms) | 37.555 | 16.683 |
| P99 interval (ms) | 37.562 | 16.693 |
| Mean sample to real flip (ms) | 32.587 | 47.045 |
| P95 sample to real flip (ms) | 37.287 | 47.423 |

The two intervals over 25 ms with FG were the first midpoints in
views 5 and 6 (37.552 and 37.555 ms). The 2,862 intervals excluding
cuts and first midpoints spanned 16.655–16.712 ms. With FG disabled,
387 of 1,439 intervals were below 25 ms, with the rest near 37.55 ms.
The capped baseline therefore had uneven pacing. The latency sample
starts when applying the scripted camera step, excludes reset frames
and ends at VideoOut. Wireless input and panel response were unmeasured.

All six native controls matched the build 8 captures. Across the five
moving views, mean absolute RGB error against native at the intermediate
pose was 3.204 for FG, 14.700 for repeating the previous frame and
12.676 for averaging both real frames. Fast yaw had the largest FG
error (4.489). Neither clip repeated an adjacent real crop in any of
its 30 complete triplets. These tests cover camera motion in static
geometry. They cannot characterize all disocclusions or moving objects.

### Build 8 · 1920×1080 to 3840×2160

On PS5 Slim, SDR VideoOut registered three 32 MiB buffers at 3840×2160.
The initial synchronous run averaged 37.30 presented FPS. The installed
revision overlaps the pending real flip with rendering. It averaged
30.03 real and 59.90 presented FPS (59.4–60.1) with FSR 3.1.6, RCAS 50%
and FG. Each run used the first 48 complete tour windows across six
cameras after the demo, excluding reset log entries. Rates are means
of rounded HUD readings. A flip is counted only after tag confirmation,
which can occur later than scanout. This does not measure panel timing,
input latency or frame pacing within a window.

| Combined tour stage | Mean ms per real frame |
| --- | ---: |
| Raster submission and wait | 2.39 |
| Effects submission and wait | 18.25 |
| Presentation including waits | 12.54 |

Within effects, GPU timestamps averaged 5.34 ms for input copies,
reconstruction and sharpening, 10.54 ms for FG including optical flow,
and 1.19 ms for readback. CPU tiling took 4.92 ms within presentation.
These nested intervals are already included in the table. Tracked effect
allocations peaked at 1,504,130,256 bytes before Native AA and
2,304,996,560 bytes with it. This excludes renderer and VideoOut memory.

The first run saved 24 UHD BMPs before the presentation change. That
change only defers real flips paired with a midpoint, so it does not
apply to these FG-off captures. The six-view mean absolute RGB errors
against native raster were 3.934 for nearest, 2.971 for FSR and 2.687
for FSR with RCAS 50%. The second run preserved all sets.

### Build 7 · Jitter direction

Build 6 shifted projected geometry against the offset passed to FSR.
The inverse used for motion was also reversed, so the static motion
test alone could not detect this. The synthetic triangle coverage test
failed three of four cases before the fix and passed all four after it.

On PS5 Slim, the six 540p and six native controls matched build 6
pixel for pixel. The same 32 phases, mip bias, materials and history
resets were used in both runs. Mean absolute RGB error over the six
fixed views against native 1080p raster decreased in every view.

| 960×540 input | Build 6 | Build 7 |
| --- | ---: | ---: |
| Nearest | 4.795 | 4.795 |
| FSR, RCAS off | 5.456 | 3.777 |
| FSR, RCAS 50% | 5.508 | 3.473 |

The combined capped tour averaged 29.99 real and 59.80 presented FPS
over 48 complete HUD windows, eight per view, with a low of 58.7.
These are means of rounded readings. The static captures exclude
generated frames and cannot establish temporal stability in motion.

### Build 5 · Matched captures

PS5 Slim completed the automatic set at PhysCamera003. All four BMPs
downloaded at 8,294,454 bytes each and decoded at 1920×1080. The two
FSR images differed at 1,435,676 RGB pixels. This confirms a change
in output without scoring its quality. After capture the first three
combined HUD windows showed 30.0 real and 59.9–60.0 presented FPS.
The manual L3 trigger was not exercised on hardware.

### Build 4 · Material and filtering update

On PS5 Slim the first three complete HUD windows per mode on PhysCamera003
at the default 30 Hz real target gave these rates in frames per second.
The first four modes render at 960×540 and the native modes at 1920×1080.
All present at 1920×1080. RCAS was at 50% on reconstructed output.

| Mode | Real | Shown |
| --- | --- | --- |
| Bypass | 29.7–30.6 | 29.7–30.6 |
| Upscale | 29.7–31.0 | 29.7–31.0 |
| Combined | 30.0 | 59.9–60.0 |
| FG only | 30.0 | 59.9–60.0 |
| Native | 29.7–30.6 | 29.7–30.6 |
| Native AA | 30.1–30.6 | 30.1–30.6 |

Peak tracked effect allocations rose from 393,545,424 bytes to
778,972,048 bytes when Native AA ran. These figures exclude the scene,
VideoOut and driver overhead.

After the comparison, the combined tour visited all six cameras. The
first 47 complete one-second HUD windows averaged 59.81 presented FPS
(arithmetic mean of rounded readings, excluding reset log entries).
Readings reached 58.7 immediately after some camera cuts, where the
viewer skips interpolation across the cut, and recovered to 59.9–60.0.
This short capped run measures confirmed flips and cannot establish
uncapped GPU headroom or individual frame times.

### Build 3 · 960×540 to 1920×1080

PS5 Slim, reported firmware 13.60, 1080p SDR VideoOut. The first three
complete HUD windows on PhysCamera003 at the default 30 Hz real target
reported the following rates in frames per second.

| Mode | Real | Shown |
| --- | --- | --- |
| Bypass | 29.7–30.6 | 29.7–30.6 |
| Upscale | 29.7–30.6 | 29.7–30.6 |
| Combined | 30.0 | 59.9–60.0 |
| FG only | 30.0 | 59.9–60.0 |

Peak tracked effect allocations reached 393,545,408 bytes, including
staging and excluding geometry, VideoOut, driver and pipeline overhead.
The first frame in each mode had no midpoint. These short observations
measure confirmed flips under a cap. They do not establish sustained
performance, latency or visual quality on a panel.

### Build 2 · 512×288 to 1024×576 with final scaling to 1080p

On PS5 Slim (reported firmware 13.60), build 2 completed the four startup
segments at the default 30 Hz target. The following ranges use the first
three complete HUD windows per mode, in frames per second.

| Mode | Real | Shown |
| --- | --- | --- |
| Bypass | 29.7–30.6 | 29.7–30.6 |
| Upscale | 29.7 | 29.7 |
| Combined | 30.0 | 59.9–60.0 |
| FG only | 30.0 | 59.9–60.0 |

These short capped runs measure presentation cadence. They do not isolate
GPU cost or verify image quality. In host Lavapipe previews, some FG-only
floor pixels showed dark speckles and combined midpoints looked softer.
Inspect both on a physical display before assessing quality.

### Build 1 · Raster baseline

Build 1 used 960×540 without effects on PS5 Slim, reported firmware 13.60,
and loaded 3,233,440 vertices
and 5,737,256 triangles. The log confirmed all six camera indices and
3,600 VideoOut flips in 60.057661 seconds from loop entry. This is a
short presentation measurement, not an uncapped GPU benchmark. A flip
confirmation alone cannot establish physical panel quality or input latency.
