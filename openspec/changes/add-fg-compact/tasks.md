# Tasks

## 1. Implementation and host checks

- [x] 1.1 Separate standalone 1080p generation from the upscaler and optimize optical flow in both viewers
- [x] 1.2 Enforce the 256 MiB owned allocation cap and spatially present both frame types at UHD
- [x] 1.3 Validate shaders, budget behavior, resets, output and the default path with repeatable host tests
- [x] 1.4 Build and verify both PS5 images and retain rollback copies

## 2. PS5 validation

- [x] 2.1 Install Sponza, measure the six cameras at UHD and confirm exit
- [x] 2.2 Install Hangar RT, measure all four lighting modes at UHD and confirm exit
- [x] 2.3 Compare peak memory, displayed rates, optical flow cost and real and generated quality with the reference and record limitations
