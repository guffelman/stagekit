#include <metal_stdlib>
using namespace metal;
#define mul(a, b) (transpose(a) * (b))
#define lerp(a, b, t) mix(a, b, t)
#define frac(x) fract(x)
#define ddx(x) dfdx(x)
#define ddy(x) dfdy(x)
#define saturate(x) clamp(x, 0.0, 1.0)
#define u_time u_timeVec.x
#define u_resolutionX u_timeVec.y
#define u_resolutionY u_timeVec.z
struct Pixel { float4 position [[position]]; float2 texCoord0; float4 color0; };
struct Vertex { float3 position [[attribute(0)]]; };
struct Values { float4 u_timeVec; float4 u_fogColor; float4 u_fogParams; };

vertex Pixel main0(Vertex input [[stage_in]], constant Values& values [[buffer(0)]]) {
    constant auto& u_timeVec = values.u_timeVec;
    float3 position = input.position * u_timeVec.w;
    float3 normal = position;
    float4 color0 = float4(position, 1.0);
    float4 color1 = color0;
#line 1
@snippet@
    return {float4(position + normal, 1.0), float2(0.0), color0 + color1};
}
