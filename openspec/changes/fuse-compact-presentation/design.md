# Design
## Context
The viewer hands off two consecutive free slots for a pair. The midpoint uses both real endpoints before HUD composition.
## Goals / Non-Goals
Improve frame time without changing quality or exceeding the 256 MiB owned cap. Leave history and flip scheduling alone.
## Decisions
Add one storage buffer binding for the following slot modulo four. Reuse the unmodified current real resolve for the second output. Gate both the second write and descriptor selection on the pair flag. Report one present.pair timing.
## Risks / Trade-offs
Additional register pressure may offset savings. Check slot wrap, resets, host output and PS5 captures against build 9, then retain the faster acceptable configuration.
