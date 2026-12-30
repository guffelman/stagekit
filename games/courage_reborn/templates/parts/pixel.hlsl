cbuffer Values : register(b0) {
    float4 u_timeVec;
    float4 u_fogColor;
    float4 u_fogParams;
};
#define u_time u_timeVec.x
#define u_resolutionX u_timeVec.y
#define u_resolutionY u_timeVec.z
struct Pixel { float4 position : SV_Position; float2 texCoord0 : TEXCOORD0; float4 color0 : COLOR0; };

float4 main(Pixel input) : SV_Target {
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
