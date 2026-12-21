# Lab 42 — GTA VI final image interface for OGM and LSFG 4.0 X2

**Live integration is pending.** The PS5 controller found GTA VI
PPSA01547 version 01.003.001 in the foreground. No renderer published
an OpenFrame image stream during the test. No generated frames were
displayed in the game.

## What runs where

The [controller](../lab34/main.c) checks the foreground application and
requests a single X2 session on the application-specific
`/openframe-x2-42-<app>` channel. It uses the [Lab 34 handshake](../lab34/channel.c)
with a separate name so a legacy packed-buffer provider cannot satisfy
the request. The channel transfers control and completion counts only.
Launching the controller does not install a provider in GTA VI.

The [adapter](rage.c) belongs in a cooperating renderer that owns the
images and Vulkan queue. It needs a game-side integration capable of
supplying ready final images and confirming presentation. This repository
does not include that integration. No game executable or memory changes
are made by the controller.

1. Link `libopenframe42.a` in the owner and fill [`rage42_source`](rage.h).
   Use an initialized RADV context, device resolver, serialized queue and
   dedicated graph executor. Call `rage42_serve` with the foreground
   application ID. The owner retains cleanup responsibility if no session
   starts. Once started, the session drains outstanding leases before close.
2. Return 1 from `next` for each leased image, 0 at end or a negative
   value on failure. Start with an already displayed seed. Provide
   resolved BGRA8 sRGB images at 1080p or UHD, mip zero, layer zero,
   ready for transfer reads in `TRANSFER_SRC_OPTIMAL`. Keep consecutive
   images distinct. Supply independent packed storage with transfer
   destination usage for each live endpoint.
3. For each new endpoint supply a recording command buffer and a separate
   1080p tiled midpoint target. Optionally supply the newer endpoint's
   [static HUD](../lab34/README.md#static-hud-experiment). OGM copies
   both endpoints for the first pair and only the new endpoint thereafter.
   Keep the descriptors and backing storage alive until retirement. Discard
   unfinished recordings on failure.
4. Submit and wait for the fence. Confirm the generated frame and then
   the real endpoint with increasing display tags. Only then can the
   previous endpoint retire. The session ends after at most 120 pairs.
   Bound all waits in the owner. A controller timeout does not release
   resources. If draining fails, keep resources alive until GPU and
   presentation work have retired.

## Verification

The host test used two processes and software Vulkan. For each private
[GTA VI capture](../surface32.md), it uploaded three decoded frames to
Vulkan images, checked both packed inputs byte for byte after each fence,
and generated two LSFG Flow 33 midpoints. Display confirmations and the
optional HUD mask were synthetic. A fourth image carrying a repeated
sequence was rejected without confirming a third pair. These checks
cover the adapter and generation path, not console timing.

On PS5 Slim the temporary ELF matched its local SHA-256 after upload.
With the game open it reported
`lab=42 target=PPSA01547 path=ogm-image flow=33 requested_factor=2 attempts=501 pairs=0 reason=no-offer exit=2`.
The controller checks immediately and retries at 10 ms intervals for
about five seconds. The result describes only this channel and time
window. No gameplay scene was verified. The game was closed after the
test and the temporary ELF and status file were removed.

## Reproduction

Use the [Lab 34 prerequisites](../lab34/README.md) and a fresh private
output directory. Leave `OF_LAB34_PROVIDER` unset. Keep the private
graph, build outputs, logs and recordings out of version control.

```sh
OF_SURFACE42=1 bash games/present/lab34/build.sh build/lab42-local
bash games/present/lab42/check.sh build/lab42-local
```

For hardware testing, verify that GTA VI is the foreground title, start
the cooperating owner and run `OpenFrame42.elf`. Check for a fresh
`/data/openframe/lab42-status.txt` and independently verify presentation
in the renderer before reporting a live frame rate.
