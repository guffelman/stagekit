if (abs(color0.r * 255.0 - 253.0) < 0.5 && abs(color0.g * 255.0 - 141.0) < 0.5) {
    float wide = color0.b * 255.0 * @unit@;
    float2 corner = float2(RF_IN(tex0).x * 10.0 < 0.5 ? 0.0 : 1.0, RF_IN(tex0).y * 6.0 < 0.5 ? 0.0 : 1.0);
    float side = (corner.x - 0.5) * wide;
    float film = mul(u_texMtx[0], float4(0.0, 0.0, 0.0, 1.0)).x;
    float beat = (film + frac(color0.a * 255.0 / 128.0)) * 60.0;
    float turn = frac(beat);
    float later = color0.a < 0.501 ? 1.0 : 0.0;
    float at = fmod(floor(beat) + later, 60.0);
    float3 aside = normalize(u_draw[RF_INSTANCE_ID].modelView[0].xyz);
    float3 near = normalize(u_draw[RF_INSTANCE_ID].modelView[2].xyz);
    position += aside * side - float3(side, 0.0, 0.0) + near * wide * 0.08;
    float2 cell = float2(fmod(at, 10.0), floor(at / 10.0));
    RF_IN(tex0) = (cell + clamp(corner, 0.01, 0.99)) / float2(10.0, 6.0) - float2(film, 0.0);
    color0.a = later > 0.5 ? 0.5 + turn * 0.499 : (1.0 - turn) * 0.499;
    color0.b = 1.0 - corner.y;
    RF_IN(color0) = color0;
}
if (abs(color0.r * 255.0 - 253.0) < 0.5 && abs(color0.g * 255.0 - 147.0) < 0.5) {
    float wide = color0.b * 255.0 * @unit@ * @halo@;
    float2 corner = float2(RF_IN(tex0).x * 10.0 < 0.5 ? 0.0 : 1.0, RF_IN(tex0).y * 6.0 < 0.5 ? 0.0 : 1.0);
    float beat = mul(u_texMtx[0], float4(0.0, 0.0, 0.0, 1.0)).x * 6.2831853 + color0.a * 90.0;
    float2 side = (corner - 0.5) * wide;
    float3 aside = normalize(u_draw[RF_INSTANCE_ID].modelView[0].xyz);
    float3 above = normalize(u_draw[RF_INSTANCE_ID].modelView[1].xyz);
    float3 near = normalize(u_draw[RF_INSTANCE_ID].modelView[2].xyz);
    float breath = 1.0 + 0.05 * sin(beat * 7.0) + 0.04 * sin(beat * 13.0);
    position += (aside * side.x - above * side.y) * breath - float3(side.x, -side.y, 0.0) + near * wide * 0.22;
    color0.b = corner.x;
    color0.a = corner.y;
    RF_IN(color0) = color0;
}
