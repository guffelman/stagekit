if (abs(rasColor.r * 255.0 - 253.0) < 0.6 && abs(rasColor.g * 255.0 - 141.0) < 0.6) {
    float height = rasColor.b;
    float heat = saturate(prev.r * prev.r * (1.15 - 0.35 * height) - 0.16 * height * height);
    float cover = smoothstep(0.015, 0.4, heat);
    float share = frac(rasColor.a * 2.0);
    float seen = rasColor.a < 0.5 ? cover * share : cover * share / (1.0 - cover * (1.0 - share));
    prev.rgb = 1.0 - exp(-(heat * (0.5 + 2.4 * heat) + 0.05) * float3(9.0, 1.9, 0.34));
    prev.a = seen;
}
if (abs(rasColor.r * 255.0 - 253.0) < 0.6 && abs(rasColor.g * 255.0 - 147.0) < 0.6) {
    float glow = saturate(1.0 - length(float2(rasColor.b, rasColor.a) - 0.5) * 2.0);
    prev.rgb = float3(1.0, 0.46 + 0.2 * glow, 0.12 + 0.2 * glow * glow);
    prev.a = glow * glow * (0.2 + 0.45 * glow * glow);
}
