## Context

An allocation estimate cannot demonstrate a zero-copy input path.

## Decisions

Keep renderer endpoints, display targets and conversion commands constant. Track the three SDK allocations through callbacks and account for the midpoint separately. Report unobserved platform costs as unknown.

## Risks

A stalled producer or unknown GPU completion invalidates a successful run. Never add a staging image to compensate.
