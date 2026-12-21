# Surface Lab 34 — cooperative X2 presenter

**Status:** the PS5 ELF builds. The default [provider](unavailable.c)
returns unavailable. No live RAGE provider is included and no GTA VI
presentation was verified in this lab. The system title ID identifies
the requested application, not its engine, renderer ABI or version.
The target registered on the test console was PPSA01547 01.003.001.

## What the ELF can do

The [entry point](main.c) checks the foreground application and requests
an owner-local Vulkan session. A title mismatch exits with status 1.
With the default provider a matching title exits with status 2 and
`provider=none reason=no-final-surface pairs=0` before opening the GPU.
This reports a build capability, not a runtime search for game buffers.
The ELF does not launch, close or modify a title. It does not replace
the Hangar image or sample global display counters.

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
the NGP record and completion functions linked. On host software Vulkan,
all four generated 1080p images matched the linear readback pixel for
pixel after untile. Each differed from both sources and their simple
average. No-provider and mismatched-title tests both reported zero
pairs. The [state tests](test_owner.c) also rejected unready sources,
aliasing, insufficient output storage, failed completion, stale tags,
incorrect session or sequence, and reversed display order.

These results do not establish live capture, scanout, latency, or
available GPU time while the game runs.
