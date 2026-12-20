## Context
The viewer already records confirmed flips and native midpoint references.

## Goals / Non-Goals
Aim for at least 1 ms lower mean FG sample-to-real time with no intervals above 25 ms at 59.94 Hz. Assess exposed pixels against matched untreated FG. Physical input latency and general transparent sorting are out of scope.

## Decisions
Use independently moving rotors and alpha blending. Replay identical poses with correction disabled for paired comparisons. Preserve build 9 background controls, isolate capture IO from timing and adapt the sampling delay to available slack.

## Risks / Trade-offs
Single-layer motion approximates translucent surfaces. Limit correction near uncertain depth edges. Keep the previous image for rollback and report missed budgets.
