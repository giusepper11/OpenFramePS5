# OpenFrame Present Lab

[LSFG 4.0 setup and renderer integration](../../docs/lsfg-integration.md)

## Lab 44 — RAGE integration checkpoint

Keep [OpenFrame Graphics Middleware (OGM)](ogm/README.md) as the
private adapter for LSFG 4.0 X2. Pause work on additional inputs until
a renderer can supply live frames. OGM checks image metadata, records
the copy and generation commands, and tracks presentation order. The
renderer still owns the images, synchronization and display queue.

| Evidence | What it establishes |
|---|---|
| [Lab 40](ogm/README.md#lab-40-on-ps5-slim) | PS5 replay of two GTA VI recordings confirmed 180 midpoints with zero direct fallbacks. The game was closed. |
| [Lab 42](lab42/README.md) | The host generated midpoints from recorded images. The PS5 probe received no image offer in 501 checks with GTA VI open. |
| [Lab 43](lab43/README.md) | Two synthetic frames passed a same-process PS5 loopback. The separate game input received no offer in 501 checks. |

These observations cover only the tested interfaces and time windows.
Lab 44 added no transport and ran no hardware capture. Avcap2 remains
an untested option for recording composited output. Such a recording
would leave renderer ownership and in-game presentation unverified.

Resume with a cooperating renderer that can supply two consecutive
resolved color frames from one session. Verify when each frame is ready
and when its storage may be reused. Then verify one generated midpoint
and the next real frame on the game's presentation path before measuring
live frame rate or latency.

## Lab index

The [native graph experiment](native_graph/README.md) exercises a standalone
AGC graph recorder with synthetic frames.

[Lab 43](lab43/README.md) adds a shared BGRA8 input for OGM and LSFG
4.0 X2. The PS5 loopback passed. Live GTA VI input remains unavailable.

[Lab 42](lab42/README.md) accepts final Vulkan images from a cooperative
GTA VI provider. The PS5 test found no live source for the game.

[Lab 41](ogm/live41.md) feeds live Sponza render targets to LSFG 4.0 X2
through the middleware on two Vulkan devices.

[Labs 35–40](ogm/README.md) adapt a renderer-owned Vulkan image to the
X2 presenter and measure 180 LSFG 4.0 midpoints on PS5 using replay.

[Surface Lab 34](lab34/README.md) builds a standalone X2 ELF with a
cooperative renderer interface. A live RAGE provider is still missing.

[Surface Lab 33](surface33.md) measures X2 stability and reconstruction
error against held-out frames from both GTA VI captures.

[Surface Lab 32](surface32.md) replays two private GTA VI captures
through LSFG 4.0 X2 and checks every displayed source grid.

[Surface Lab 31](surface31.md) tests finished 4K SDR inputs to LSFG 4.0
X2 with a Sponza fixture for the RAGE integration study.

[Surface Lab 30](surface30.md) compares immediate and spaced X2
presentation across synthetic drops and recoveries in source cadence.

[Surface Lab 29](surface29.md) measures X2 producer timing with fixed
offsets and feedback from confirmed display flips.

[Surface Lab 28](surface28.md) compares three experimental X2 midpoint
filters with unmodified LSFG under normal and fast camera motion.

[Surface Lab 27](surface27.md) measures X2, X3 and X4 against rendered
Sponza references with a moving synthetic occluder.

[Surface Lab 26](surface26.md) compares X2, X3 and X4 on PS5, including
fractional output signatures and time to the real frame.

[Surface Labs 24–25](surface25.md) test adaptive Flow under load and
six Sponza source size and presentation rate combinations on PS5.

[Surface Labs 21–23](surface23.md) use a Vulkan buffer adapter with
Sponza, an independent Drift Gate replay and live game-clock capture.

[Surface Lab 20](surface20.md) combines pacing and interpolation in
one C99 stream and checks GPU completion against confirmed display flips.

[Surface Lab 19](surface19.md) verifies fence-confirmed GPU midpoint
generation and history recovery through the C99 interpolation API.

[Surface Lab 18](surface18.md) runs Sponza through the installed C99
pacing API and compares its decisions with Lab 17.

[Surface Lab 17](surface17.md) tests the shared Flow 33 timing and
recovery policy on Sponza with controlled producer delays.

[Surface Lab 16](surface16.md) combines Flow 33, adaptive timing and
automatic Direct fallback in a sustained Hangar RT benchmark.

[Surface Lab 15](surface15.md) compares LSFG 4.0 midpoints with
independently rendered Hangar RT references at two motion speeds.

[Surface Lab 14](surface14.md) compares LSFG 4.0 flow scales 50, 33
and 25 with X2 and both Hangar RT lighting effects enabled.

[Surface Lab 13](surface13.md) tests automatic Direct fallback and
recovery to LSFG X2 during sustained Hangar RT overload.

[Surface Lab 12](surface12.md) compares fixed timing, Lab 11 feedback
and adaptive timing with a dynamic safety margin.

[Surface Lab 11](surface11.md) compares adaptive producer timing with
fixed delays under steady and changing Hangar RT workloads.

[Surface Lab 10](surface10.md) compares render-to-flip timing and
cadence across Hangar RT lighting profiles and producer start times.

[Surface Lab 9](surface9.md) measures Hangar RT allocation sizes, direct
and X2 frame timing, repeated rendering and a sustained X2 run.

[Surface Lab 8](surface8.md) runs the Hangar RT renderer and LSFG 4.0
on separate Vulkan devices in one PS5 title.

[Surface Lab 7](lab7/README.md) tests Orbit and LSFG 4.0 on two Vulkan
devices in one PS5 title (7B) and in two Linux processes (7A).

[Surface Lab 6](lab6/README.md) renders Avenue 3D in a separate CPU
process and compares copied input (6A) with Vulkan host import (6B).

[Surface Lab 5](surface5.md) uses read-only shared pages and flip-timed
input requests for Hangar RT.

[Surface Lab 4](surface4.md) adds an optional cooperative two-process input path for Hangar RT.

[Build 7](lsfg4.md#build-7--surface-lab-3) writes LSFG midpoints directly
to tiled VideoOut slots and samples the output on the GPU.

[Build 6](lsfg4.md#build-6--videoout-handoff) checks ownership on the
console and reports confirmed flips per slot and display shutdown.
The launcher labels remain Present Lab 4. Look for `build=7` in the log.

[Build 5](lsfg4.md) adds optional private LSFG 4.0 NGP replay to both viewers.
Unset `OF_NGP_KIT` for the arithmetic baseline.

[Build 4](viewers.md) integrates the final SDR image of Hangar RT and
Sponza. The standalone synthetic reference below remains available.

PPSA99320 compares direct presentation and two X2 schedules in a standalone
homebrew. Build 3 renders Orbit (analytic sphere intersections) and Coast
(layered landscape with reflections) on the GPU. Both write tiled 1920×1080
BGRA8 SDR color. The same presenter consumes two final colors and one output
slot. It receives no depth, motion vectors, scene parameters or engine data.

A worker uses absolute 30000/1001 Hz deadlines. Two Vulkan storage buffers
retain the endpoints until the last read completes. The worker and presenter
have separate command pools, descriptors and fences, sharing one queue with
serialized submission. The console keeps history unmapped. A compute barrier
makes the producer's writes visible to the presenter. MID takes the integer
mean of each pair of encoded channels. This can produce double contours.
REAL and HOLD bind the same endpoint twice. Once the presentation fence
signals, the CPU checks three marker pixels and adds the diagnostic HUD.
A fence timeout ends the run without explicitly freeing live mappings.

The owner-local `handoff.h` contract tracks output slots separately from
the interpolation executor. A slot moves from free to GPU work to ready only
after a successful fence wait, then to queued and displayed only after its
flip tag is confirmed. The prior displayed slot remains leased until that
confirmation. Invalid transitions leave ownership unchanged. On an unresolved
GPU wait or flip the application retains its mappings until process exit.
The contract is single-threaded bookkeeping: it neither waits for fences nor
imports resources, and callers must serialize it and supply truthful events.
Source buffers still use the producer's separate two-slot lease. Host tests
simulate display confirmation; only a console run can validate VideoOut.
This is a cooperative same-process lab, not a RAGE adapter or cross-process
GPU sharing implementation. The viewer's linearization and tiled output
passes remain GPU copies, so this does not establish end-to-end zero-copy.

## Reproduce

Run from the repository root. The portable test is also registered with CTest
as `present_lab`.

```sh
mkdir -p build
cc -std=c99 -O2 -Wall -Wextra -Werror games/present/lab.c games/present/test_lab.c -o build/test_lab
build/test_lab
```

On Linux x86-64 the CTest case `present_exit` runs the real application
loop with simulated GPU, producer, clock and VideoOut calls. It runs
12 scenarios with each of two, three and four buffers. It checks normal
exit, confirmation on the last poll, rejected submissions, stale tags,
status errors, producer and presenter timeouts, worker join failure,
blank timeout and failures during unregister, close or unmap. It checks
the order of cleanup calls and requires retained mappings when completion
is uncertain. This test does not require Vulkan or the PS5 SDK.

```sh
cc -std=c99 -O2 -Wall -Wextra -Werror games/present/lab.c games/present/test_handoff_exit.c -o build/test_handoff_exit
build/test_handoff_exit
```

For a full host comparison run `bash games/present/check.sh` on Linux x86-64
with a Vulkan 1.2 ICD supporting VK_EXT_external_memory_host, the Vulkan
loader, headers, glslangValidator and spirv-val. Set VULKAN_INCLUDE for
nonstandard headers and VK_DRIVER_FILES to select an ICD. This delays the
consumer, checks every word including padding against a scalar reference,
then stops the worker early for each buffer count.

Use the [PS5 toolchain prerequisites](../../docs/ps5-radv.md), including
the pinned PS5_Vulkan checkout, LLVM 18, glslangValidator, spirv-val, native SDK, driver, FATtools and
exfatprogs. Choose a new output directory. The command verifies the linked
modules, container round trip, filesystem and extracted files.

```sh
bash games/present/package.sh "$PS5_VULKAN" build/present
```

The image is `build/present/stage/OpenFrame-Present-PPSA99320.exfat`.
Use one copy of this title ID. Start with fixed 60 Hz SDR and collect
`[PresentLab]` messages from before launch through shell exit.

## Reading the test

Each buffer count (2, 3, 4) runs Orbit (scene 0) and Coast (scene 1).
Each scene runs three independent phases with the same trajectory.
Each phase starts a new producer, seeds REAL 000, and measures 120 source
intervals. Slot rotation continues across phases. Allow about 73 seconds.

| Mode | First real submission | Subsequent flips | Target Hz |
|---|---|---|---:|
| 0 DIRECT | As soon as A is ready | Real endpoints only | 29.97 |
| 1 BUFFERED | Wait for A and B | MID, REAL | 59.94 |
| 2 PACED | Wait 19,683 µs after A becomes available | MID, REAL | 59.94 |

The paced delay applies once at startup. One refresh plus 3 ms gives the
producer time to finish B before the midpoint deadline. Both X2 modes
require B before computing MID. Direct mode keeps the same output copy and
HUD cost. Triangle switches between MID and HOLD at pair boundaries in X2.
Circle exits. Leave the pad untouched for automatic measurements.

Check for 18 pairs of summaries, COMPLETE, process exit and return to idle.
Times are microseconds. Divide 120 million by source_us for producer FPS,
and 120 million (direct) or 240 million (X2) by elapsed_us for output FPS.
dt95 and dt99 use nearest-rank percentiles. late counts intervals longer
than 41,708 µs (direct) or 25,025 µs (X2). fallback counts polling timestamps.
render95 and compute95 measure CPU time through fence completion for the
producer and presenter respectively. submit95 covers VideoOut submission
to confirmed flip. age50 and age95 measure producer completion to confirmed
REAL flip. blocked counts waits for leased source slots and producer_late
counts source completions over 5 ms beyond their deadline.

## Build 3 on PS5

One automatic run, 1080p SDR surfaces. Each of the 18 phases completed
with zero late intervals, timestamp fallbacks, blocked slots or late producer
completions. All 3,618 pre-flip marker checks passed including the seed of
each phase. The process exited to idle. [Per-phase metrics](ps5-v3.csv)
include the source and presentation intervals. Values below are in µs.

| Scene | Buffers | Direct age95 | Buffered age95 | Paced age95 | Saved vs buffered | Paced dt99 |
|---|---:|---:|---:|---:|---:|---:|
| Orbit | 2 | 12877 | 43522 | 26563 | 16959 | 16695 |
| Coast | 2 | 9690 | 43410 | 26451 | 16959 | 16696 |
| Orbit | 3 | 13859 | 43407 | 26645 | 16762 | 16696 |
| Coast | 3 | 9732 | 43413 | 26553 | 16860 | 16697 |
| Orbit | 4 | 14121 | 43058 | 26486 | 16572 | 16698 |
| Coast | 4 | 9962 | 43684 | 26383 | 17301 | 16695 |

Both X2 schedules delivered 59.94 flips/s from approximately 29.97 source
frames/s. The paced schedule saved about one 60 Hz refresh compared with
buffered X2 on the same scenes. Start phase relative to vblank can affect
these values. The experiment measures source completion to flip, excluding
input sampling and panel response. Neither scene stresses the GPU like a
full game. The two producers use distinct compute shaders in one application
and share the same memory layout. Cross-title acquisition, another engine,
optical capture and manual transitions remain untested.

## Build 2 on PS5

One automatic run with 1080p SDR surfaces. Each phase covered 120 source
intervals and 240 output intervals. Each X2 phase confirmed 120 MID flips.
All six phases had zero late flips, timestamp fallbacks, blocked source
slots and producer completions over 5 ms past deadline. All 1,443 pre-flip
sample checks passed, including three initial endpoints. The process exited
and the shell returned to idle.

| Buffers | Phase | Source µs | Source dt95 | Output µs | dt95 | dt99 | compute95 | submit_to_flip95 | real_age95 |
|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 2 | Bypass | 4004335 | 33464 | 4003998 | 16689 | 16694 | 435 | 16148 | 46237 |
| 2 | X2 | 4004004 | 33444 | 4004000 | 16688 | 16699 | 388 | 16065 | 46185 |
| 3 | Bypass | 4003996 | 33433 | 4004001 | 16690 | 16692 | 444 | 16152 | 46210 |
| 3 | X2 | 4004121 | 33443 | 4003999 | 16687 | 16691 | 392 | 16060 | 46156 |
| 4 | Bypass | 4003986 | 33442 | 4004000 | 16690 | 16697 | 414 | 16107 | 45989 |
| 4 | X2 | 4004119 | 33448 | 4004001 | 16687 | 16691 | 409 | 16129 | 45952 |

Divide 120 million by source_us for source FPS. Source dt95 measures
completion intervals on the worker. compute95 measures CPU wall time from
before flush and command recording through fence completion, across both
flip kinds. real_age95 measures producer completion to confirmed REAL flip.
Both phases keep the same lookahead and dispatch schedule. A direct,
unbuffered baseline is needed to isolate added latency. No optical timing,
manual controller transitions or cross-process surface access were tested.

## Build 1 on PS5

One automatic run, build 1, 1080p SDR surfaces. Every phase had 120 real
endpoints, zero late intervals and zero timestamp fallbacks.

| Buffers | Phase | Holds | Mids | Elapsed µs | dt95 | dt99 | draw95 | submit_to_flip95 |
|---:|---|---:|---:|---:|---:|---:|---:|---:|
| 2 | Bypass | 120 | 0 | 4003997 | 16689 | 16696 | 517 | 16130 |
| 2 | X2 | 0 | 120 | 4004001 | 16690 | 16699 | 523 | 16098 |
| 3 | Bypass | 120 | 0 | 4004000 | 16688 | 16693 | 516 | 16122 |
| 3 | X2 | 0 | 120 | 4004000 | 16689 | 16692 | 520 | 16108 |
| 4 | Bypass | 120 | 0 | 4003998 | 16689 | 16695 | 516 | 16105 |
| 4 | X2 | 0 | 120 | 4004001 | 16688 | 16693 | 518 | 16088 |

In build 1 the CPU drew the bar directly at the midpoint of two known
positions. draw95 covers CPU drawing and the memory fence. The producer
advanced in lockstep with confirmed flips. This measures
presentation at 59.94 Hz with 29.97 synthetic endpoints/s. Both phases
submit at the same rate. It does not establish independent game pacing,
GPU synchronization, pixel correctness on the panel, input latency or
cross-title access. For visual verification record the display at high
speed and check the visible tags, colors and bar positions across switches.
