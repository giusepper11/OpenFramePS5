# Surface Lab 34 — cooperative X2 presenter

The standalone ELF ran on PS5 Slim with GTA VI (PPSA01547 01.003.001)
in the foreground. The default [provider](unavailable.c) reported
`no-final-surface` and zero pairs. This is a title and build check.
The ELF did not receive RAGE images or present generated frames.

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
With the default provider a matching title exits with status 2 and
`provider=none reason=no-final-surface pairs=0` before opening the GPU.
This reports a build capability, not a runtime search for game buffers.
The ELF does not launch, close or modify a title. It does not replace
the Hangar image or sample global display counters.
On PS5 the ELF also writes its last outcome to
`/data/openframe/lab34-status.txt` when the directory is writable.
Check freshness before attributing the file to a run.

A cooperating renderer needs to implement [lab34_connect](provider.h)
and supply a local context with the RADV dispatch table and memory
properties initialized. A separate process must first transfer images
and synchronize ownership through a supported mechanism. Vulkan handles
and pointers are process-local. The interface does not perform that transfer.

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

The optional `OF_LAB34_PROVIDER` selects a trusted provider source file
at link time. The host tests use their own [test provider](test_provider.c).
It simulates title and display events and runs actual Vulkan commands
with the first three decoded images of each capture. The captures were
recorded under PPSA38500. The simulated ID is only a routing fixture.

## Verification

The PS5 cross-build produced an x86-64 position-independent ELF with
the NGP record and completion functions linked. The uploaded ELF matched
the local SHA-256 on readback. The game was in the foreground immediately
before and after the launch. A fresh report contained
`lab=34 target=PPSA01547 provider=none reason=no-final-surface pairs=0 exit=2`.
The temporary ELF and report were removed after verification. No gameplay
scene was verified.

On host software Vulkan each of the four raw 1080p midpoints differed
from both sources and their simple average. The output checks above
include the optional HUD pass. No-provider and mismatched-title tests both reported zero
pairs. The [state tests](test_owner.c) also rejected unready sources,
aliasing, insufficient output storage, failed completion, stale tags,
incorrect session or sequence, and reversed display order.

These results do not establish live capture, scanout, latency, or
available GPU time while the game runs.
