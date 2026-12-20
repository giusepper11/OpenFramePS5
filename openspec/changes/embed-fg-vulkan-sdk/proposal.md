# Proposal

## Why

Compact currently submits work, waits for the queue and writes imported display slots. Vulkan applications that already manage scheduling and presentation need a way to consume a generated image directly.

## What Changes

- Add an optional C99 Vulkan recording API with external synchronization and a memory query.
- Document integration requirements and compare them with public descriptions of third-party renderers.
- Test a standalone consumer and package the PS5 archive with headers and examples.

## Capabilities

### New Capabilities

- `embedded-fg` covers generation into caller-owned GPU images and the integration contract.

### Modified Capabilities

None.

## Impact

The optional GPU SDK, Vulkan tests, package scripts and documentation change. Existing Compact clients and the portable CPU package retain their interfaces.
