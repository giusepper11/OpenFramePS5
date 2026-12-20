# Spec Delta

## Purpose

Define the Sponza full HD comparison profile for reconstruction and frame generation.

## ADDED Requirements

### Requirement: Full HD presentation
The viewer SHALL render 960×540 inputs and present 1920×1080 images with one output pixel per visible VideoOut pixel.

#### Scenario: Combined operation
- **WHEN** both effects run on a continuous camera sequence
- **THEN** reconstructed and generated images each cover 1920×1080 including the bottom and right edges

#### Scenario: Without upscaling
- **WHEN** reconstruction is disabled or effects fail
- **THEN** each real source pixel covers a two by two block before the HUD

#### Scenario: Reset
- **WHEN** the player switches effects or cameras
- **THEN** the next frame uses a full HD real image without a stale midpoint
