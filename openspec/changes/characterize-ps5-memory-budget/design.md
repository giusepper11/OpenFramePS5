# Design

## Context
The viewer's owned Vulkan bytes exclude driver costs, assets and imported surfaces. A separate observer may see another pool entirely.

## Goals / Non-Goals
Prepare continuous observation before a manual game launch. Defer gameplay conclusions, memory caps and integration changes until representative evidence exists.

## Decisions
Use a local host trace with timestamps, source, units and title state where available. Aim for approximately one sample per second when overhead permits. Check that fresh records reach disk before reporting readiness. Separate menu, launch, gameplay and exit using recorded transitions and operator notes.

Keep direct and flexible memory, largest free block, total free bytes and process residency distinct. Retain collector failures and unsupported counters. A reported zero from an unknown context provides no evidence of available game memory.

## Risks / Trade-offs
Polling can miss short peaks. Record gaps and avoid extrapolating to a guaranteed safe allocation. A community observation of 76 MiB serves only as a comparison point. Keep raw hardware traces local and separate from synthetic tests.
