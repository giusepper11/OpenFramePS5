// Render-resolution material hints for FSR 3.1.6. Use straight opacity
// and a material-specific floor for opaque surfaces with unreliable history.
// Write both channels without blending, even on alpha-blended geometry.
vec2 ofTemporalMasks(float opacity, float reactivity) {
    float alpha = clamp(opacity, 0.0, 1.0);
    float composition = alpha < 1.0 ? alpha : 0.0;
    return vec2(clamp(max(reactivity, composition), 0.0, 0.9), composition);
}
