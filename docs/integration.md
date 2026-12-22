# OpenFramePS5 integration guide

OpenFramePS5 is a planning scaffold for a future renderer. It accepts metadata and opaque resource handles, then suggests a presentation path and source time. It records no GPU work and does not render frames.

## Frame inputs

Include `<openframe/openframe.h>` and initialize each `of_frame` with `OF_API_VERSION`, nonzero width and height, a timestamp in microseconds, and a color resource. Color must be present on both frames for interpolation. Depth and motion vectors are optional opaque handles. Missing optional inputs select a less capable path.

Pass `NULL` as the previous frame on startup, after a camera cut or when resuming from a pause. Only pass consecutive real frames from the same view. Never feed a generated candidate back into the planner. The caller decides when a gap is too large for interpolation.

## Path selection

The first matching row wins after descriptor validation.

| Condition | Decision |
| --- | --- |
| No previous frame or different dimensions | `OF_PRESENT_REAL` |
| Equal or decreasing timestamps | `OF_INVALID_ARGUMENT` |
| Only 1 µs between frames | `OF_PRESENT_REAL` |
| Depth and motion vectors on both frames | `OF_COLOR_DEPTH_MOTION` |
| Depth on both frames | `OF_COLOR_DEPTH` |
| All other valid pairs, including motion without depth | `OF_COLOR_ONLY` |

On success, `of_plan_frame` returns `OF_OK`. A real frame keeps the current timestamp. A candidate takes the midpoint rounded down to a whole microsecond. This is a position in the source timeline. Display scheduling belongs to the presentation layer.

An unknown API version returns `OF_UNSUPPORTED_VERSION`. A missing current frame, output pointer or required resource, or a zero dimension returns `OF_INVALID_ARGUMENT`. Errors leave the output unchanged.

## Resource lifetime and renderer boundary

Resource pointers are opaque, borrowed handles. The caller owns them and must keep them valid while the planning call reads them. The planner does not retain, copy, inspect, or release resources. A future renderer must define its own resource formats, synchronization, ownership, and lifetime rules.

A host build can validate API decisions and path selection. It cannot establish rendering quality, GPU behavior, performance, or console compatibility. No console behavior is claimed by this scaffold.

For an explicit producer with completed color surfaces, see the
[completed frame source](frame-source.md). Unlike the single-call planner,
that API tracks leases until consumer retirement. It does not record GPU work.
