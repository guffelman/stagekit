#include <metal_stdlib>
using namespace metal;
#define mul(a, b) (transpose(a) * (b))
#define lerp(a, b, t) mix(a, b, t)
#define discard discard_fragment()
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

fragment float4 main0(Pixel input [[stage_in]], constant Values& values [[buffer(0)]]) {
    constant auto& u_timeVec = values.u_timeVec;
    constant auto& u_fogColor = values.u_fogColor;
    constant auto& u_fogParams = values.u_fogParams;
    float2 texUV0 = input.texCoord0;
    float4 rasColor = input.color0;
    float4 prev = rasColor + u_fogColor * u_fogParams.x * u_timeVec.x * texUV0.x;
    float amount = 0.0;
    {
#line 1
@snippet@
    }
    return prev;
}
