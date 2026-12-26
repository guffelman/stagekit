static const float kReach = 110.0;
static const float kSlope = 0.55;
static const int kRays = 14;

float3 pointAt(float2 pixel) {
    float2 spot = (pixel / frameSize * 2.0 - 1.0) * float2(frameSize.x / frameSize.y, -1.0) * kSlope;
    return float3(spot, 1.0) * distanceAt(int2(clamp(pixel, 0.0, frameSize - 1.0)));
}

float3 nearer(float3 a, float3 b) {
    return abs(a.z) < abs(b.z) ? a : b;
}

float4 main(float4 position : SV_Position) : SV_Target0 {
    float2 pixel = position.xy * frameSize / outputSize;
    float3 here = pointAt(pixel);
    float3 across = nearer(pointAt(pixel + float2(1, 0)) - here, here - pointAt(pixel - float2(1, 0)));
    float3 down = nearer(pointAt(pixel + float2(0, 1)) - here, here - pointAt(pixel - float2(0, 1)));
    float3 facing = normalize(cross(across, down));
    facing *= dot(facing, here) > 0.0 ? -1.0 : 1.0;
    float wide = min(kReach / here.z * frameSize.y / (2.0 * kSlope), frameSize.y * 0.2);
    float turn = frac(52.9829189 * frac(dot(position.xy, float2(0.06711056, 0.00583715)))) * 6.2831853;
    float closed = 0.0;
    for (int ray = 0; ray < kRays; ++ray) {
        float share = (ray + 0.5) / kRays;
        float angle = turn + ray * 2.3999632;
        float3 away = pointAt(pixel + float2(cos(angle), sin(angle)) * wide * share) - here;
        float reach = length(away);
        closed += saturate(dot(away / max(reach, 0.01), facing) - 0.08) * saturate(1.0 - reach / (kReach * 1.6));
    }
    return saturate(1.0 - closed / kRays * 2.6);
}
