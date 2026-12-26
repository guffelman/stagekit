float4 main(float4 position : SV_Position) : SV_Target0 {
    float2 spot = position.xy / outputSize;
    float2 pixel = 1.0 / frameSize;
    float3 color = 0.0;
    for (int corner = 0; corner < 4; ++corner) {
        color += frame.SampleLevel(frameSampler, spot + (float2(corner & 1, corner >> 1) * 4.0 - 2.0) * pixel, 0).rgb * 0.25;
    }
    float most = max(color.r, max(color.g, color.b));
    return float4(color * smoothstep(0.7, 1.0, most) * 1.8, 1.0);
}
