# OpenFrame 0.3.0 · Experimental preview

The native AGC SDK keeps ABI 1 and adds fixed profiles for 1080p, 1440p and 4K in SDR and HDR. Flow 33 supports all six profiles. Flow 50 is opt-in for 1080p SDR. Reopen the session to change flow.

- Query GPU memory and surface requirements before initialization. Fixed Flow 33 sessions reserve 14, 18 and 32 MiB respectively. Flow 50 reserves 20 MiB. Application surfaces are separate.
- Read GPU timings for the history seed, real frame and added frame separately.
- Integrate the C99 SDK independently of the test renderers and game adapters.

## PS5 results

In short 1080p SDR runs, Hangar RT and Sponza reached 59.94 confirmed FPS with both flows. Flow 50 averaged 3.42 and 3.39 ms per generated pair and reduced sampled RGB error by 21% and 22% against rendered midpoints.

All six synthetic Flow 33 profiles reached 59.94 FPS. Generation stayed below 4 ms at 1080p and 1440p. At 4K it averaged 4.97 ms in SDR and 5.20 ms in HDR. The matrix used an HDR-enabled display. These measurements exclude scene production and presentation from GPU generation time. Sustained testing and SDR-only display validation remain open.

See the [SDK guide](https://github.com/giusepper11/OpenFramePS5/blob/v0.3.0/sdk/README.md), [3D comparison](https://github.com/giusepper11/OpenFramePS5/blob/v0.3.0/games/present/surface76.md) and [profile matrix](https://github.com/giusepper11/OpenFramePS5/blob/v0.3.0/games/present/surface78.md).

## Download

Verify the attached source ZIP with SHA256SUMS.txt. The optional AGC component is GPL-3.0-or-later and separate from the MIT library. Building it requires the pinned toolchain and locally prepared private shader inputs. The ZIP excludes compiled libraries, proprietary packs, scene assets and console images.
