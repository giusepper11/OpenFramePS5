# Lab 43 — shared color input for GTA VI and OGM X2

**Live RAGE access remains unconfirmed.** This lab removes the Vulkan
requirement from the publishing side of the [Lab 42 path](../lab42/README.md).
It still needs a cooperating producer with access to finished color.
The ELF cannot obtain private game buffers on its own.

## PS5 Slim

With GTA VI PPSA01547 version 01.003.001 in the foreground, the diagnostic
ELF verified two synthetic 1920 × 1080 frames through two mappings in
the same process. It checked every pixel and rejected an overwrite
while the consumer held the frame. A separate application-specific
channel received no publication in 501 checks over about five seconds.

```text
lab=43 target=PPSA01547 synthetic=2 attempts=501 offered=0 frames=0 generated=0 reason=no-offer exit=2
```

The loopback does not establish visibility across PS5 processes. The
probe only tests receipt and releases each lease without saving pixels.
It does not run generation or present frames. No in-game FPS, latency
or visual quality was measured. The title was closed after testing.
The uploaded ELF matched its local hash and both temporary files were
removed.

## Producer and consumer

Use [surface.h](surface.h) and `libsurface43.a` on the producer. The
format is packed 8-bit BGRA sRGB, top row first, 7,680 bytes per row.
Each input contains 8,294,400 bytes after a 16 KiB header. No API
handles, pointers or GPU commands cross the process boundary.

1. Zero-initialize the stream and call `of43_create` with the current
   application ID, a fresh nonzero session and synthetic flag 0.
   The owner creates `/of43-bgra-<app>` exclusively with mode 0600.
   The diagnostic pattern uses a separate `/of43-test-<app>` object.
2. Start at sequence zero. Call `of43_begin` and write only after it
   returns `OF43_OK`. Finish all writes before `of43_commit`. If the
   slot is busy, retry the same frame later or restart with a new
   session after a discontinuity. Never interpolate across a skipped
   source. The single slot provides backpressure and no queue.
3. Open the same object with `of43_open` in one trusted consumer.
   Use either the diagnostic ELF or the OGM consumer, never both.
   [of43_stage](stage.h) checks the device, session, sequence, format
   and capacity before copying into a free mapped slot and retiring the
   shared lease. Flush noncoherent writes before GPU use. Keep the
   destination alive until the generation and display fences retire.
   This path performs one full CPU copy per frame.
4. Wait for `of43_idle` before normal publisher shutdown. Call
   `of43_close` on both ends. Only the producer unlinks the object.
   Bound all waits. Close and restart both sides on failure. Use this
   transport only with trusted peers that keep the mapping size fixed.

## Host verification

A separate publisher process sent three frames from each private
[GTA VI clip](../surface32.md). The consumer compared every staged byte
against an independent read of the clip. The Lab 42 fixture uploaded
those inputs to Vulkan images, passed them through OGM and generated
two LSFG 4.0 Flow 33 midpoints per clip with simulated display events.
A repeated sequence on a fourth image was rejected. Synthetic tests
also exercise an absent publisher, wrong title, busy slot, short
destination and a successful two-frame diagnostic receipt.

## Reproduction

The ELF and static library need the homebrew payload SDK. The host
generation checks also need the private Lab 42 build, Vulkan headers,
a compute-capable Vulkan driver and the Lab 32 inputs. Keep the
recordings, generated graph, ELF and raw reports outside Git.

```sh
bash games/present/lab43/build.sh build/lab43-local
OF_SURFACE42=1 bash games/present/lab34/build.sh build/lab42-local
bash games/present/lab43/check.sh build/lab43-local build/lab42-local
```

Run `OpenFrame43.elf` only with the matching foreground title. Verify
the report at `/data/openframe/lab43-status.txt` is fresh. Negative
`synthetic` values identify a failure during creation, attachment,
handoff, pixel verification or cleanup (-1 through -5 respectively).
An exit of 0 means two external frames were received, 1 indicates a
title mismatch or change, 2 means insufficient input and 3 indicates
a transport or validation failure.
