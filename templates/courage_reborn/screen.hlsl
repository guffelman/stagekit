float3 look = prev.rgb;
float2 pixel = input.position.xy;
float2 size = float2(u_resolutionX, u_resolutionY);
float now = u_time;
@grade@
prev.rgb = look;
