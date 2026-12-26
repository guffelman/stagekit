float3 smoothed(Texture2D<float4> picture, SamplerState corner, float2 share) {
    float2 size;
    picture.GetDimensions(size.x, size.y);
    float2 at = share * size - 0.5;
    float2 part = frac(at);
    float2 first = (floor(at) + 0.5) / size;
    float2 step = 1.0 / size;
    float3 top = lerp(picture.SampleLevel(corner, first, 0).rgb, picture.SampleLevel(corner, first + float2(step.x, 0), 0).rgb, part.x);
    float3 low = lerp(picture.SampleLevel(corner, first + float2(0, step.y), 0).rgb, picture.SampleLevel(corner, first + step, 0).rgb, part.x);
    return lerp(top, low, part.y);
}

float3 filmed(float3 color) {
    color *= 0.68;
    return saturate(color * (2.51 * color + 0.03) / (color * (2.43 * color + 0.59) + 0.14));
}

float4 main(float4 position : SV_Position) : SV_Target0 {
    float2 pixel = position.xy;
    float2 size = frameSize;
    float2 share = pixel / size;
    float now = seconds;
    float away = distanceAt(int2(pixel));
    float3 look = frameAt(int2(pixel)).rgb;
    look = lerp(look, smoothed(blurred, blurredSampler, share), @focus@ * smoothstep(3200.0, 9000.0, away));
    float shut = 1.0 - smoothed(corners, cornersSampler, share).r;
    look *= 1.0 - shut * @corners@ * exp(-away / 3500.0);
    look += smoothed(halo, haloSampler, share) * @haze@ * 0.45;
    look += smoothed(air, airSampler, share) * @haze@ * (0.35 + 0.9 * saturate(away / 4000.0));
    look = lerp(look, filmed(look), 0.35);
@grade@
    return float4(look, 1.0);
}
