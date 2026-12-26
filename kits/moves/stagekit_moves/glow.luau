local Shaders = require("Courage.Shaders")

local NAME = "stagekit_moves.twilight"
local SOURCE = [[
float3 twTag = rasColor.rgb * 255.0;
if (abs(twTag.r - 255.0) < 0.4 && abs(twTag.g - 253.0) < 0.4 && twTag.b > 243.5 && twTag.b < 250.4 && prev.a > 0.004) {
    float twKind = floor(250.5 - twTag.b);
    float2 twGrid = twKind < 0.5 ? float2(60.0, 60.0) : twKind < 1.5 ? float2(26.0, 76.0) : twKind < 2.5 ? float2(90.0, 9.0) : twKind < 3.5 ? float2(64.0, 14.0) : float2(48.0, 48.0);
    float2 twFlow = twKind < 0.5 ? float2(0.0, 0.0) : twKind < 1.5 ? float2(0.0, -0.45) : twKind < 2.5 ? float2(-0.60, 0.0) : twKind < 3.5 ? float2(0.05, -0.50) : float2(0.0, 0.0);
    float2 twSpot = (texUV0 + twFlow * u_time) * twGrid;
    float2 twCell = floor(twSpot);
    float2 twIn = abs(frac(twSpot) - 0.5);
    float twSeed = frac(sin(dot(twCell, float2(127.1, 311.7))) * 43758.5453);
    float twBeat = 0.5 + 0.5 * sin(u_time * (5.0 + 9.0 * twSeed) + twSeed * 6.2831);
    float twEdge = smoothstep(0.34, 0.44, max(twIn.x, twIn.y));
    float twOn = step(0.80, twSeed) * twBeat;
    float twWave = 0.5 + 0.5 * sin(texUV0.x * 17.0 + texUV0.y * 23.0 - u_time * 7.0);
    float twLight = dot(prev.rgb, float3(0.30, 0.45, 0.25));
    float3 twTeal = float3(0.20, 0.92, 0.78);
    float3 twBlue = float3(0.30, 0.38, 1.00);
    prev.rgb = lerp(prev.rgb, prev.rgb * lerp(twBlue, twTeal, twWave) * 2.0, 0.28 * smoothstep(0.10, 0.60, twLight));
    prev.rgb += lerp(twBlue, twTeal, step(0.93, twSeed)) * twEdge * twOn * 0.75 * saturate(prev.a * 1.5);
    float twHole = step(0.62, twSeed) * step(prev.a, 0.20 + 0.30 * twBeat) * (twKind < 0.5 ? 0.0 : 1.0);
    prev.a *= 1.0 - 0.75 * twHole;
    prev.rgb *= 0.90 + 0.22 * sin(u_time * 31.0 + texUV0.y * 40.0) * smoothstep(0.35, 0.80, twLight);
    prev = saturate(prev);
}
]]

local M = {}

function M.setup()
	Shaders.register_fragment(NAME, SOURCE)
	Shaders.apply()
end

return M
