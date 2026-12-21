# Classic FSR adapter

Include `<openframe/fsr31.h>`. Zero each descriptor, set version to
`OF_FSR_VERSION` and size to its byte size. Supply at least the version
and size prefix. Check the bit for the desired mode in `of_fsr_query`.
The portable build exposes bypass alone. Both active effect revisions are
zero and the unavailable reason is OF_NO_BACKEND. The v1 planner makes
independent resource and timestamp decisions.

| Mode | Color | Required output buffers |
| --- | --- | --- |
| Bypass | None | None, keep original game presentation |
| Upscale | Jittered render image smaller than display | Real |
| Native AA | Jittered render image equal to display | Real |
| FG | External real display image | Generated |
| Combined | Jittered render image smaller than display | Real and generated |

Every effect requires matching render depth, motion, camera, timing and
readiness. FG paths also require presentation access and UI-free color.
All outputs use display dimensions. A first or reset frame has no pair.

## Input conventions

Use linear RGBA16F scene, overlay and output views. Supply R32F device
depth and RG16F motion at render size. Optional R8 reactive and transparency
masks are render-sized and apply only to reconstruction. Use OF_SAMPLE and
OF_READABLE for inputs, OF_STORAGE and OF_WRITABLE for distinct outputs.
Tag all images with the context view. Set OF_NO_UI or use OF_OVERLAY
with a separate display-sized HUD for FG. Supply one nonzero timeline
value and fence covering all borrowed images.

Use increasing nonzero real IDs, source microseconds and a positive delta
matching adjacent timestamps except on first use or explicit reset.
Convert the delta to milliseconds. Supply centered jitter in render pixels
within ±0.5, positive finite pre-exposure and vertical FOV in radians.
Supply positive meters per world unit and finite physical distances with
0 < near < far. Reverse the dispatch planes for inverted device depth.
Scale each motion component to render pixels (right and down positive).
Use vectors at current pixel locations without jitter. Negate both scales
for opposite displacement signs. A previous-frame forward field must be
remapped by the adapter before submission.

## Optional local RADV archive

The portable library and `of_fsr_query` retain bypass-only behavior.
For the experimental native build define `OF_ENABLE_RADV` before including
the header and link `libopenframe-radv.a` with the local Vulkan runtime.
The pinned SDK and shader build instructions are in the source tree's
`docs/ps5-radv.md`. Keep local binaries private.

1. Pass a versioned `of_fsr_radv_device` to `of_fsr_radv_open`. Borrow a
   validated Vulkan instance, physical and logical device with extended
   storage formats, compute queue zero in the selected family, instance
   resolver and the synchronization path enabled at device creation.
   Use the probe's capability checks before opening. Serialize queue access.
2. Call `of_fsr_radv_create` for one view, presentation pointer and mode.
   Check its status before submitting work. This session accepts one active
   effect context at a time. Drain and destroy it before switching modes.
   Keep the device and callback data live until session close.
3. Supply tightly packed CPU arrays as image handles. Use linear RGBA32F
   for scene, outputs and any overlay, R32F for depth and RG32F for motion.
   Ready fence points to a host uint64_t value, updated before submission
   on the same thread. It must reach ready_value before recording.
4. This profile takes 64×64 render data, 64×64 Native AA or 128×128
   display data otherwise. External FG takes a 128×128 scene. Use forward
   depth, planes 1 and 100, vertical FOV π/2, unit meters and pre-exposure,
   previous-directed unit motion scales, zero jitter and no masks.
   FG uses a 16,000 µs simulation delta. Other profiles are unverified.
5. Read `of_fsr_radv_metrics` after completion and before destruction for
   the last effect timestamp interval in ns and peak tracked Vulkan bytes.
   Zero time may indicate unavailable timestamps. After all work retires,
   destroy the context and call `of_fsr_radv_close` on the session pointer.

## Lifetime

Serialize calls per nonzero view ID. Keep device, queue and presentation
connections alive through destruction. The portable context needs only
the view ID. A backend takes ownership of its own pipelines and private
history on successful creation. It must copy real history into private
storage before signaling final completion. Game images and fences always
belong to the adapter. The frame descriptor itself lasts through submit.

One job can be outstanding per view. OF_PENDING on submit means the new
frame was not accepted. Poll any previous job or retry when ready.
After successful submission or OF_FAILED, keep borrowed resources intact
until poll returns a terminal status covering GPU and display use.
An effect failure preserves the game's original path. Discard any partial
outputs even if a subsequent idle poll succeeds. Other validation failures
borrow nothing. Successful completion commits only real history.
A cut, bypass, failure, extent change or mode change breaks the pair.
Reset and destroy return OF_PENDING until work retires. Destroy clears
the caller's pointer on success. No native renderer ships in this build.

## Scheduled presentation

Use `of_fsr_schedule_frame` instead of submit for an active mode with a
presentation connection. Bypass stays on the game's own path. The portable
build still reports only bypass. The C contract test uses a synthetic backend,
clock and display. It provides no console timing or scanout evidence.

Pass the game connection as `config.presentation`. Initialize the version
and size of both `of_fsr_schedule` and `of_fsr_report`. Set a positive,
increasing real display target in the monotonic microsecond domain of
`now_us`. This clock is independent of source timestamps. Each accepted
job copies the callbacks and frame handles. Serialize calls, never reenter
the context from callbacks and poll frequently through retirement.

* Only OF_FSR_OK accepts a scheduled job, including a recording failure
  that needs fallback. OF_PENDING means retry. Other submission errors
  leave presentation to the caller. Keep the original game path ready.
* The SDK offers at most two slots per job. An eligible intermediate targets
  the previous real target plus half the interval rounded down. The deadline
  is inclusive. First use, reset, skipped IDs, mode or extent changes and
  intervals below two microseconds suppress the intermediate. Use reset
  after draining to restart the display timeline.
* Implement `compose_and_queue` as a nonblocking ordered enqueue for the
  supplied target, reserving capacity for the real frame. Copy slot data
  during the call. Reject stale generated slots at enqueue. Return zero
  only for rejection without retained work, otherwise return a nonzero
  ticket. Honor ordering even when both slots arrive on the same poll.
* OF_GENERATED selects generated output. OF_REAL selects external color
  for FG and reconstructed output otherwise. OF_ORIGINAL selects the
  game's independent real path by view and ID with a null scene. The game
  must have a safe original available even while GPU work is pending.
  For a non-null overlay, composite the separate current HUD exactly once
  onto a fresh presentation target after interpolation. Keep scene images
  unmodified. For straight alpha in linear space use
  `rgb = hud.rgb * hud.a + scene.rgb * (1 - hud.a)`.
* Return OF_PENDING from `retire` while any use remains. Return OF_FSR_OK
  after confirmed presentation or OF_FAILED after a failed display use
  retires. Never report success merely because enqueue succeeded.

Read `of_fsr_get_report` during polling or after completion. It describes
the latest accepted scheduled job. Effect status tracks recording and GPU
completion. Each slot progresses from waiting to queued to presented or
display failed. A generated slot may also be absent, missed, discarded
after effect failure or rejected by the game. These outcomes do not prevent
a successful real presentation.

A failed effect, pending effect at the real deadline or rejected real
enqueue triggers one original request. The fallback field records why.
Poll stays pending until all tickets retire, then returns OF_FAILED for
fallback or unsuccessful real display and breaks history. Inspect the real
outcome before acting. An original already queued or presented must never
be presented again. A rejected original leaves the game responsible for
recovery. An asynchronous display failure is terminal for that slot.

## Optional X2 pacing

Include `<openframe/pacing.h>` for the header-only C99 scheduler. It
targets a 30 Hz source on a 60 Hz display. All durations are in
microseconds. Keep one instance per stream and serialize its calls.
The adapter still provides interpolation, owns the images and waits
for display confirmation. No graphics or runtime library is required
to use the scheduler alone.

After confirming a seed, initialize or reset the state. Use
`OF_PACING_FIXED` for continuous X2 with a 7,500 µs offset or
`OF_PACING_ADAPTIVE` for variable timing and Direct recovery.

```c
of_pacing stream;
if (!of_pacing_reset(&stream, OF_PACING_ADAPTIVE)) return 0;
```

For each completed input, starting with ID 1, pass the elapsed time
from producer start to publication. The following sketch uses adapter
callbacks for presentation and scheduling.

```c
of_pacing_action action = of_pacing_source(&stream, id, render_us);
if (action == OF_PACING_INVALID) return 0;
if (action == OF_PACING_X2) {
    if (!present_and_confirm_midpoint(id)) return 0;
    unsigned offset = of_pacing_midpoint(&stream, id, mid_compute_us,
                                          previous_real_interval_us,
                                          current_mid_interval_us);
    if (!offset) return 0;
    if (has_next) schedule_source(mid_flip_us + offset);
}
if (!present_and_confirm_real(id)) return 0;
if (action == OF_PACING_DIRECT && has_next) schedule_source(real_flip_us);
```

Intervals are elapsed times since the preceding confirmed flip.
Use zero when unavailable. Keep the latest real image during Direct
so X2 can resume on adjacent inputs. When the stream breaks, cancel
outstanding work safely, clear interpolation history, confirm a new
seed and reset before reusing ID 1. Reset also clears counters and
any outstanding midpoint. Invalid ordering leaves state unchanged.

## Optional GPU interpolation

`<openframe/interpolation.h>` defines a header-only C99 interface for
one midpoint per adjacent pair. Supply a backend with open, record,
complete, reset and close callbacks. The SDK ships no model or shaders
for this interface. The presenter owns submission, synchronization,
resource lifetime and fallback to the real frame.

Zero-initialize one `of_interpolation` per stream and call
`of_interpolation_open(&stream, &backend, user)` once. The stream copies
the callback table and borrows the user context. Serialize calls and
keep the context alive until close. An open callback that fails must
clean up its own partial allocations. All status returns use nonzero
for success.

After both producers have finished, record into a caller-owned command
buffer. Use a nonzero session ID for one uninterrupted sequence of
source frames. The following sketch assumes the adapter provides
backend-specific descriptors and a submission helper.

```c
of_interpolation_input a = {previous, session, id - 1};
of_interpolation_input b = {current, session, id};
if (!of_interpolation_record(&stream, commands, &a, &b, output)) {
    discard_commands(commands);
    return 0;
}
int ready = submit_and_wait(commands);
return of_interpolation_finish(&stream, ready);
```

The record callback receives descriptors valid during the call and
checks native aliasing, readiness, device, format and capacity. Keep
the underlying resources alive through GPU retirement. Discard partial
commands on recording failure. Call finish exactly once per accepted
record. Report success only after fence confirmation. If the wait
fails, ensure work has retired before reusing or destroying resources.
No second record, reset or close is accepted while a pair is pending.

The backend must seed both endpoints after reset. The interface resets
on a new session or a gap, including a return from Direct. A failed
record callback, submission or completion invalidates history. Use
`of_interpolation_reset` explicitly for a cut without a sequence gap.
Only successful completions advance the counters. Close with
`of_interpolation_close` after retiring the last pair.

## Unified frame generation

Use `<openframe/generation.h>` to coordinate X2 timing, GPU work and
display confirmation in one serialized stream. It includes the pacing
and interpolation headers. Supply the backend described under
[GPU interpolation](#optional-gpu-interpolation) and keep ownership
of queues, images, fences and display slots in the adapter.

Zero-initialize an `of_generation`, call `of_generation_open` with the
backend and user context, then confirm the displayed seed through
`of_generation_seed(&stream, OF_PACING_ADAPTIVE, session, sequence)`.
Use a nonzero session ID. Keep the seed image for the next pair.
Each new source must increment the sequence by one. All timings are
in microseconds. This sketch assumes adapter-specific callbacks.

```c
of_pacing_action action = of_generation_source(&stream, session, id, render_us);
if (action == OF_PACING_INVALID) return 0;
if (action == OF_PACING_X2) {
    if (!of_generation_record(&stream, commands, previous, current, output)) {
        discard_commands(commands);
        return 0;
    }
    if (!of_generation_finish(&stream, submit_and_wait(commands))) return 0;
    if (!present_and_confirm_midpoint(id)) return 0;
    unsigned delay = of_generation_midpoint(&stream, id, compute_us,
                                            previous_real_interval_us, mid_interval_us);
    if (!delay) return 0;
    if (has_next) schedule_source(mid_flip_us + delay);
}
if (!present_and_confirm_real(id) || !of_generation_real(&stream, id)) return 0;
if (has_next && action == OF_PACING_DIRECT) schedule_source(real_flip_us);
```

Confirm the final midpoint even when no further input is scheduled.
Retain the latest real image during Direct. The next X2 pair rebuilds
history automatically. A failed recording may be retried after discarding
the commands. After a failed finish or interrupted presentation, retire
all outstanding work and seed from a newly confirmed real frame. Never
resubmit an image already queued for display. A seed resets timing and
flip counters. Completed GPU pairs and history seeds accumulate until
`of_generation_close`. Finish pending GPU work before closing.

## Vulkan buffer adapter

Include `<openframe/generation_vulkan.h>` with the Vulkan headers available.
Use the unified stream above and replace its record call with
`of_vk_generation_record(&stream, &adapter, cmd, &previous, &current, &target)`.
The backend record callback receives two borrowed `of_vk_source` descriptors
through the input resource pointers and an `of_vk_target` as its output.

Set the adapter device, input dimensions and minimum output byte count
for the backend layout. Sources are tightly packed, zero-offset BGRA8
sRGB storage buffers. Supply actual buffer sizes, pitch in bytes, session
and sequence. Set ready only after producer work is visible to the
consumer. The adapter checks device identity, sizes, format, sequence,
readiness and distinct buffer handles before recording. An invalid
descriptor leaves the pair available for a corrected attempt.

The application must guarantee valid storage usage, non-overlapping
backing memory, ownership transfers, visibility and the correct queue
for the command buffer. Keep both input allocations through retirement
and retain the newest real frame for the next pair. Different devices
need their own local handles and explicit sharing or a copy. A CPU
publisher can copy its final image into a free mapped slot, flush
non-coherent writes, then publish that device-local descriptor.

## Flow selection and display modes

`<openframe/display.h>` exposes two C99 helpers for the 1080p SDR
presenter. Call `of_display_flow(current, render95, midpoint95, budget_us)`
with positive microsecond measurements from a completed window.
The selector compares the sum of the two percentiles with the budget.
At or above budget it steps down one level from 50 to 33 to 25. With
at least 2,000 µs of headroom it steps up one level. Otherwise it
keeps the current level. A zero result indicates invalid input.

These timings include submission and fence waits. They do not measure
GPU occupancy. Keep rendering on the current profile until the producer
has stopped, GPU work has retired and the last flip is confirmed. After
changing profiles or dimensions, seed the stream again.

`of_display_supported(width, height, fps)` describes the sample's input
sizes (1280×720, 1600×900, 1920×1080) and presentation targets (30 or
60 flips/s). It does not query display capabilities. The sample converts
smaller sources to tightly packed 1080p before recording either real or
interpolated frames. Keep the Vulkan adapter configured for that size.
At 30 flips/s the X2 source target is 15 frames/s. This mode uses fixed
producer timing because the adaptive pacer targets 60 flips/s.
