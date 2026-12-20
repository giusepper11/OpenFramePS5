# Tasks

## 1. Adaptive reconstruction

- [x] 1.1 Record claims from matched local samples and implement adaptive sampling with a strict neighborhood vote. Verify local parity on all supported pixels and unchanged fallback on unsupported controls.
- [x] 1.2 Add C tests for the two strips, exact foreground, reverse playback, a transformed input, call isolation and invalid inputs. Require lower error per strip and per frame on every occluder target.
- [x] 1.3 Document the selection rule, ambiguity handling and limitations in the lab guide and check the description against the tests.

## 2. Protocol and evidence

- [x] 2.1 Add protocol 3 with separate exports for both decision maps. Check CLI failures, 115 predictions, the reset, 336 records, 345 PPMs, counts and protocol 2 parity in CTest.
- [x] 2.2 Reproduce the paired comparison, inspect predictions and maps, and document commands and pooled and regional results in the guide. Confirm all shared Phase 2 images are identical.

## 3. Integration

- [x] 3.1 Run strict OpenSpec validation and the Docker development checks including the installed consumer. Verify a tests-disabled install and compare normalized reports and image hashes across available host toolchains.

## Workflow follow-up

- Synchronize and archive after review, then rerun the project checks.
