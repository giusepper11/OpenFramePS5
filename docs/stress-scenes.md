# Protocol 4 stress scenes

These eight synthetic controls extend the [host quality lab](quality-lab.md).
Frame index `i` runs from 0 to 6. Every sample depends on its absolute
coordinates and index, so rendering order does not affect the images.
The scorer withholds frames 1, 3 and 5. Coordinates start at the upper
left, with x increasing right and y increasing down.

## Fractional translation

For integer texel coordinates `u,v`, the base texture uses these RGB
values, reduced modulo 256 **before** interpolation.

```text
R = 17u
G = 29v
B = 7u + 13v + 96 ((floor(u/4) + floor(v/4)) mod 2)
```

The `subpixel` scene samples this texture at
`(x + 64 - 1.5i, y + 64 + 0.5i)`. Texture detail travels 1.5 pixels
right and 0.5 pixels up per frame. Even frames land on integer texels.
Odd frames average the four surrounding texels with equal weights and
round each channel to nearest with ties up. The procedural texture
extends beyond the frame edges.

Four variants apply the following operations to the rounded subpixel
samples. Clamp output channels to [0, 255].

| Scene | Operation on channel value p |
| --- | --- |
| `low_contrast` | Compress to eight levels using `124 + floor(p / 32)`. |
| `noise` | Add a deterministic offset in [-8, 7] per channel. |
| `lighting` | Add `12(i - 3)` to all channels. |
| `transparency` | Overlay a half-opacity amber disk centered at `(38 - 2i, 24)`, radius 12 including its boundary. Average with RGB (255, 192, 32) and round ties up. |

For noise, number RGB samples from zero in frame, row, column and
channel order. Compute the offset using unsigned 32-bit arithmetic.

```text
h = (sample + 17) * 0x9e3779b9
h = (h XOR (h >> 16)) * 0x85ebca6b
offset = (h >> 28) - 8
```

## Ambiguity and layered motion

- `repeated` alternates black and white one-pixel columns. A column is
  black when `x + i` is even. A one-pixel translation flips every
  pixel, but all even frames are identical.
- `crossing` uses a stationary base texture at `(x + 64, y + 64)`.
  Two opaque 16 by 16 rectangles move in opposite directions. The warm
  rectangle starts at (12, 12) and moves four pixels right per frame.
  The cool rectangle starts at (36, 20) and moves four pixels left.
  The warm rectangle covers the cool one in the overlap, which reaches
  128 pixels at frame 3.
- `parallax` samples the background at `(x + 64 + i, y + 64)`, moving
  it one pixel left per frame. An opaque 38 by 32 cool rectangle starts
  at (4, 8) and moves three pixels right per frame.

Rectangle coordinates refer to the upper left pixel. For zero-based
offsets `u,v` inside each rectangle, the warm color is
`(240, 64 + 8u, 24 + 4v)` and the cool color is
`(24 + 4v, 96 + 3u, 240)`.
