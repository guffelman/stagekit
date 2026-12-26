float4 main(float4 position : SV_Position) : SV_Target0 {
    float2 scale = frameSize / outputSize;
    float here = distanceAt(int2(position.xy * scale));
    float total = 0.0;
    float weights = 0.0;
    for (int y = -2; y <= 2; ++y) {
        for (int x = -2; x <= 2; ++x) {
            float2 at = position.xy + float2(x, y);
            float apart = abs(distanceAt(int2(at * scale)) - here);
            float weight = saturate(1.0 - apart / (here * 0.03 + 4.0));
            total += roughAt(int2(at)).r * weight;
            weights += weight;
        }
    }
    return total / max(weights, 0.001);
}
