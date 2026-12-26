float4 main(float4 position : SV_Position) : SV_Target0 {
    float2 spot = position.xy / outputSize;
    float2 way = float2(@way@) / outputSize;
    float3 total = 0.0;
    float weights = 0.0;
    for (int at = -9; at <= 9; ++at) {
        float weight = exp(-at * at / 32.0);
        total += @from@.SampleLevel(@from@Sampler, spot + way * at, 0).rgb * weight;
        weights += weight;
    }
    return float4(total / weights, 1.0);
}
