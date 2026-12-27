cbuffer Values : register(b0) {
    float4 u_timeVec;
    float4 u_fogColor;
    float4 u_fogParams;
};
#define u_time u_timeVec.x
#define u_resolutionX u_timeVec.y
#define u_resolutionY u_timeVec.z
struct Pixel { float4 position : SV_Position; float2 texCoord0 : TEXCOORD0; float4 color0 : COLOR0; };
struct Vertex { float3 position : POSITION; };

Pixel main(Vertex input) {
    float3 position = input.position * u_timeVec.w;
    float3 normal = position;
    float4 color0 = float4(position, 1.0);
    float4 color1 = color0;
#line 1
@snippet@
    Pixel output;
    output.position = float4(position + normal, 1.0);
    output.texCoord0 = float2(0.0, 0.0);
    output.color0 = color0 + color1;
    return output;
}
