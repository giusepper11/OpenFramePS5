# Surface Lab 34 — cooperative X2 presenter

The standalone ELF ran on PS5 Slim with GTA VI (PPSA01547 01.003.001)
in the foreground. The [controller](channel.c) found no active OpenFrame
offer for that application. The game did not supply images and no
generated frames reached its display. The renderer library requires
cooperation from the graphics owner. This build includes no RAGE plugin.

## Surface provider

[Swordpdf's FGNG LSFG notes](https://github.com/Swordpdf/ps5-fgng/blob/lsfg4/docs/LSFG4.md)
describe using finished color frames as input. The [stream adapter](session.c)
accepts one finished frame per call. A renderer that owns a compatible
Vulkan device links `libopenframe34.a`, fills [x2_stream](stream.h) and
calls `lab34_serve` on a serialized rendering path. Supply a dedicated
context and exclusive use of the NGP executor for the session.

The first call to `next` leases an already displayed seed. Each subsequent
call supplies the new endpoint, a recording command buffer, a free
midpoint target and optionally the new frame's static HUD. It must return
1 for a frame, 0 for the end or a negative error. The adapter retains
the previous color descriptor and backing allocation until both flips
are acknowledged. Only then does it call `retire` on the old endpoint.
The new endpoint becomes the next pair's first input. The owner's
`drain` handles outstanding resources on failure and the last scanout
on completion. If the offer expires before a request, the renderer
retains ownership and no frame callbacks run.

The renderer creates an exclusive, owner-only, 16 KiB POSIX shared
memory object keyed by application ID. Only the request, format version,
app ID, X2 factor, Flow 33 setting and result cross processes. The
controller checks for an existing offer immediately and up to 500 more
times at 10 ms intervals while the same application remains active.
It retries a missing page, a zero-length page or a zero state during
initialization. An invalid published offer fails immediately. The
controller never creates a substitute or retries a claimed session.
The owner waits up to 500 ten-millisecond polls for a request and the
controller waits up to 1,500 polls for its result after claiming the offer.
A client timeout does not retire GPU leases. The owner must
bound its own waits. The creator unlinks its page on normal return.
Use this channel only between trusted local participants. Same-user
processes can report fabricated results. A receipt alone does not prove
live RAGE integration or presentation.

## Static HUD experiment

[Lilpez's LPZ Framegen](https://github.com/Lilpez/LPZ-Framegen) describes
separate handling of fixed text and moving map elements. This informed
an independent optional [composition pass](hud.comp). The lab does not
implement LPZ Guard or XRS Sync. The community port's frame rates remain
unverified here.

A cooperating owner can supply `fixed_hud` for the newer endpoint. Use a
separate, ready, linear 1920 × 1080 BGRA8 sRGB storage buffer with matching
device, session and sequence. Mark only fully covered static pixels with
alpha 255. Every other alpha leaves the generated pixel unchanged. This
binary selection deliberately excludes translucent backgrounds and lets
the owner keep moving icons unmasked. The owner supplies the classification
and keeps the layer visible and alive until the submission fence. Without
a layer the presenter skips the pass.

Host Vulkan tests exercised an unmasked pair and a synthetic mask on a
second pair for each Lab 32 clip. Each mask selected 2,912 pixels. Every
selected output matched the supplied color and every unselected output
matched the unmodified linear LSFG readback after untile. This checks
composition, not visual improvement on a real game HUD.

## What the ELF can do

The [entry point](main.c) checks the foreground application and requests
an owner-local Vulkan session. A title mismatch exits with status 1.
Status 2 means no matching offer was visible. Status 5 indicates an
invalid offer, 6 a timeout and 7 a transport failure. This check looks
only for an explicit OpenFrame publication.
The ELF does not launch, close or modify a title. It does not replace
the Hangar image or sample global display counters.
On PS5 the ELF also writes its last outcome to
`/data/openframe/lab34-status.txt` when the directory is writable.
Check freshness before attributing the file to a run.

Both the stream and optional in-process [pair provider](provider.h)
use a local context with the RADV dispatch table and memory properties
initialized. Vulkan handles, pointers and pixel data stay in the owner.

1. Present the seed and supply one session of contiguous pairs. Each
   pair has two ready linear BGRA8 sRGB buffers at 1080p or UHD, a
   recording command buffer and a separate 1080p tiled storage target
   of at least `LAB_WORDS * 4` bytes. See the [input layout](../surface31.md).
   Guarantee non-overlapping allocations, visibility and valid lifetimes.
2. End, submit and wait for the command buffer. Only return success on
   fence completion. LSFG 4.0 runs one Flow 33 midpoint per pair.
3. Present the generated image, then the newer real image. Return a
   nonzero, increasing tag after each confirmed flip. The owner must
   associate confirmations with the correct slots and session. Only
   the second confirmation increments the pair count.
4. Stop after at most 120 pairs. The provider must bound its waits,
   cancel on title change, drain outstanding leases and release its
   own resources. An unresolved drain exits with status 3. A failed
   run exits with status 4 after a successful drain. A completed run
   requires at least one confirmed pair. A new session needs a new run.

## Reproduce

Use a PS5 homebrew SDK with `bin/prospero-clang`, Vulkan headers, the
[private graph kit](../surface14.md#reproduction), and the original
[Lab 32 replay inputs](../surface32.md#reproduction). Set
`PS5_PAYLOAD_SDK`, `VULKAN_INCLUDE`, `OF_NGP_KIT` and `OF_REPLAY_DIR`.
The host check needs a C99 compiler and Vulkan 1.2 compute support.
Use a fresh local output directory and keep the generated ELF, private
headers, graph packs and captures out of version control.

```sh
bash games/present/lab34/build.sh build/lab34-local
bash games/present/lab34/check.sh build/lab34-local
```

The default build emits `OpenFrame34.elf` and `libopenframe34.a`.
The optional `OF_LAB34_PROVIDER` instead selects a trusted in-process
source file implementing `lab34_connect` at link time. The host tests
use their own [test provider](test_provider.c).
It simulates title and display events and runs actual Vulkan commands
with the first three decoded images of each capture. The captures were
recorded under PPSA38500. The simulated ID is only a routing fixture.

## Verification

The PS5 cross-build produced an x86-64 position-independent ELF with
the NGP record and completion functions linked. The uploaded ELF matched
the local SHA-256 on readback. The game was in the foreground immediately
before and after the launch. A fresh report contained
`lab=34 target=PPSA01547 path=control flow=33 requested_factor=2 attempts=501 pairs=0 reason=no-offer exit=2`.
The temporary ELF and report were removed after verification. No gameplay
scene was verified.

The tested homebrew VideoOut header exposes registration and flip
operations for the caller's buffers. It provides no interface to acquire
the foreground game's final color images. The 501 checks only establish
that the controller saw no OpenFrame offer during this window. A live
test still requires a renderer that publishes finished images and
acknowledges presentation of the generated and real frames.

The [two-process host test](test_stream.c) used two consecutive pairs
from each clip. The controller found the publisher on its fourth attempt
in both runs (timing varies). It verified that the first lease retired only after
both simulated flips, the second pair reused the retained endpoint,
and the offer disappeared after shutdown. It also rejected a wrong
app ID, short or uninitialized page and duplicate publisher.

On host software Vulkan each of the four raw 1080p midpoints differed
from both sources and their simple average. The output checks above
include the optional HUD pass. No-provider and mismatched-title tests both reported zero
pairs. The [state tests](test_owner.c) also rejected unready sources,
aliasing, insufficient output storage, failed completion, stale tags,
incorrect session or sequence, and reversed display order.

These results do not establish live capture, scanout, latency, or
available GPU time while the game runs.
