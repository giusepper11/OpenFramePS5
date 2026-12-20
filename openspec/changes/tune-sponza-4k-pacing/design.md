# Design

## Context
The previous renderer sampled input immediately after queueing a real flip. Rendering and tiling usually finished several milliseconds before the next deadline. Waiting for a real flip at a reset consumed the available overlap.

## Goals / Non-Goals
Reduce sample-to-flip latency with FG, regularize the two capped modes and test independent opaque motion. Wireless latency, transparency and panel response remain outside the measurement.

## Decisions
Use confirmed flip timestamps and bounded waits before polling the pad. Keep one pending real tag across ordinary camera cuts. Reconstruct 1080p to 2160p with unchanged RCAS and FSR parameters. Use current and previous object transforms for velocity. Keep image writes outside both timed tours and compare native midpoint controls to build 9.

For capped real-only operation, submit the same image and HUD to a second buffer on the next refresh. Trace this as a hold and exclude it from the real image count. Let one hold stay pending. Poll input 17.8 ms after the last real flip in the FSR-only profile and 7 ms after the last confirmed event in the FG profile when there is time left.

## Risks / Trade-offs
Aggressive waits may miss refresh deadlines. Use the paired trace to check the full distribution including resets. Retain the old image and recordings.
