# Tasks

## 1. Stress inputs

- [x] 1.1 Add eight deterministic fixtures and document their geometry and perturbations. Test generation order, fractional references, periodic ambiguity and individual layer and appearance controls.

## 2. Motion and confidence

- [x] 2.1 Implement endpoint search, confidence and bilinear recovery. Test fractional improvement, repeated patterns, low confidence, borders, deterministic reuse, invalid inputs and preservation of supported adaptive pixels. Document selection and thresholds.

## 3. Paired reporting

- [x] 3.1 Add protocol 4 and lossless maps. Test all 47 pairs, counts, exports, CSV stability, invalid options and parity with protocol 3.
- [x] 3.2 Run the comparison, inspect paired images and maps, and document reproducible commands, separate original and stress results, and failure cases. Check scores against exported pixels.

## 4. Integration

- [x] 4.1 Run strict validation and Docker checks including the installed consumer. Verify sanitizer and tests-disabled builds and compare reports and hashes on available host toolchains.

## Workflow follow-up

- Sync the specification and archive after review. Verify the archived state.
