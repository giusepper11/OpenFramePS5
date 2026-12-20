# OpenFrame Hangar RT

Independent local homebrew title PPSA99319. Use the pinned toolchain, AMD
media tree and shader inventory described in [Sponza](../sponza/README.md).
Keep generated media and images local. Run from the repository root.

```sh
mkdir -p build/hangar
media="$AMD_TREE/media/cauldronmedia/Hangar"
python3 games/hangar/bake.py "$media" build/hangar/scene.bin
bash games/hangar/check.sh build/hangar/scene.bin build/sponza/inventory.h
bash games/hangar/package.sh "$PS5_VULKAN" build/hangar/scene.bin "$media" \
    build/hangar/package build/sponza/inventory.h "$AMD_TREE"
```

The host check requires Vulkan 1.2 with ray queries, BC7, acceleration
structures and buffer device addresses. It writes eight 640x360 BGRA previews
and three 3840x2160 BGRA frames (first real, next real, interpolated) in
`build/hangar/check`. Software Vulkan can check correctness only.

The viewer replays ten seconds of rigid animation in a loop. It uses opaque
geometry, reduced 512-pixel BC7 maps, a point light, hard shadows and one
reflection bounce with simplified hit shading. Non-square textures use block
subsampling. This lighting is specific to the viewer. The public SDK is unchanged.

On first launch without `/data/OpenFrame-Hangar-001.osp`, the viewer samples
180 source frames per profile at a fixed animation step. Each profile starts
with one real frame, followed by 179 midpoint and real pairs. The extra pair
at step 180 is read back outside the timing window into
`/data/OpenFrame-Hangar-001-{0..3}-{real,mid}.bmp`. Existing files are skipped.
The four profiles are raster, shadows, reflections and both. All use FSR 3.1.6
from 1920x1080 to 3840x2160, RCAS 50% and FG during measurement.
Check the console log for direct VideoOut availability. A CPU scanout fallback
affects performance. Validate the trace with the console's measured TSC frequency.

### Matched visual replay

For the local diagnostic packages, set `SP_HANGAR_VISUAL=1 SP_PROFILE=1
SP_BUDGET=2 SP_FP16=1` and select `SP_COMPACT=0` (profile 10) or
`SP_COMPACT=1` (profile 11). Use fresh profile and visual paths. Both
variants replay after the timed run with direct VideoOut, no HUD and the
same fixed simulation steps. Existing reference BMPs are left intact.

Retrieve `/data/OpenFrame-Hangar-visualNN.bgra` and the corresponding
profile TSV. Decode the BGRA8 stream with Pillow using
`python3 tests/ps5/hangar_visual.py INPUT.bgra OUTPUT_DIR`. Expect eight
UHD images and four sets of 34 consecutive 512×320 crops from the combined
lighting replay. Even crop indices are generated, odd indices are real.
The decoder checks the final crops against the UHD pair. The capture
sequence can show reconstruction artifacts but cannot measure display
pacing, since replay includes blocking file writes.

Add `SP_COMPACT_STABLE=1` to the profile 11 settings to build profile 12
(build 7). It uses subpixel jitter, an unjittered real history and the
renderer's reflection mask. The resolve reuses FG color history and stores
previous depth. The GPU sharpens only midpoints before HUD composition.
Set the same flag when running `tests/ps5/check_compact.sh` for host tests.

After decoding each run into a separate directory, use
`python3 tests/ps5/compare_hangar_visual.py DIR10 DIR11 DIR12` with NumPy
and Pillow. Frame changes include actual motion. Inspect edge detail as
well as temporal variation because smoothing can reduce both.

For build 8 (profile 15), add `SP_COMPACT_DETAIL=1` to the profile 12
settings for packaging or the host check. The adaptive pass reuses the
presentation shader's 4×4 input neighborhood. It subtracts a phase-matched
low-pass estimate from the cubic result, gives a stronger correction to
generated frames, attenuates noise and high contrast, and clamps to the
central 2×2 range. The result never feeds back into temporal history.

Compare decoded runs with the same trajectory and lighting:

```sh
python3 tests/ps5/compare_hangar_visual.py DIR10 DIR12 DIR15
python3 tests/ps5/compare_detail.py DIR12 DIR15
```

Profile 13 replaced the midpoint correction. Profile 14 restored it.
Profile 15 further separates real and midpoint gains to balance the
contrast of the two frame types.

The latter command reports mean absolute spatial gradients and frame changes
relative to those gradients. These are diagnostics on captured pixels.
Review the motion crops for aliasing and halos before interpreting a
gradient increase as improved detail.

For build 9 (profile 16), add `SP_COMPACT_GUARD=1` to the profile 15
settings. Add `SP_COMPACT_REPEAT=1` to select profile 17 for a second
capture without overwriting the first. Only the output identifier changes.
The presentation pass reconstructs the adjacent real images
from the existing FG slots before history rotation. In each sRGB channel
it leaves a two-code tolerance around their range, then corrects 75% of
the excess up to a nine-code adjustment before quantization. A cap limits
damage to moving detail that only appears at the midpoint. HUD composition
follows this step. Real frames take the original build 8 path.

Use separate output directories for both host checks and console captures:

```sh
python3 tests/ps5/check_midpoints.py --host BEFORE/pair.bgra AFTER/pair.bgra
python3 tests/ps5/check_midpoints.py DIR15 DIR16
python3 tests/ps5/compare_detail.py DIR15 DIR16
python3 tests/ps5/compare_hangar_visual.py DIR12 DIR15 DIR16
```

The first two commands check identical real images and bounded correction
of every midpoint with two captured endpoints. The last command uses
build 7 as the reference in the generic comparator's `full` field. The
excursion metric is directly affected by this filter. Also inspect edge
contrast, motion and the cost of reconstructing two additional inputs.

### Paired presentation

For build 10 (profile 18), add `SP_COMPACT_PAIR=1` to profile 16 with
`SP_COMPACT_REPEAT=0`. The guard already evaluates the current real image.
The paired shader writes that result to the next free VideoOut slot and
the midpoint to the first slot. The real and generated frames keep their
individual flips. Resets write one real image. The profiler records one
`present.pair` interval, comparable to the sum of `present.mid` and
`present.real` on profile 16. Compare the complete decoded capture stream
with profile 16 or 17 to check image equivalence. The host Compact test
exercises slots 3 and 0 as a pair across the ring boundary.

```sh
python3 games/hangar/analyze.py OpenFrame-Hangar-001.osp "$TSC_HZ"
```

Sample-to-flip measures software timing and excludes controller and panel delay.
After the tour, press D-pad up to cycle lighting, square for FSR, triangle for
FG, L1/R1 for camera, cross for the camera tour, R3 to lock, D-pad right to
hide the HUD, D-pad down for sharpening, D-pad left for the cap and circle to exit.
The analog sticks and triggers move the camera.
