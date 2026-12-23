## Context

A producer needs a single owner for lease retirement and the AGC sequence.

## Decisions

Keep the MIT source independent. A GPL adapter owns one fixed SDR session and uses registered base addresses as identities. The renderer guarantees physical disjointness and readiness. Delay generation while the midpoint is occupied. A cut requires an explicit reset and a changed profile requires close and reopen.

## Risks

A stalled producer or unknown GPU completion invalidates a successful run. Never add a staging image to compensate.
