local Log = require("Petrichor.Log")
local World = require("Courage.World")

local SCREEN = "PostProcessing"

local SURFACE = [==[
static const float kSlope = 0.55;

float3 pointAt(float2 pixel) {
    float2 spot = (pixel / frameSize * 2.0 - 1.0) * float2(frameSize.x / frameSize.y, -1.0) * kSlope;
    return float3(spot, 1.0) * distanceAt(int2(clamp(pixel, 0.0, frameSize - 1.0)));
}

float2 pixelOf(float3 spot) {
    float2 flat = spot.xy / (spot.z * kSlope) * float2(frameSize.y / frameSize.x, -1.0);
    return (flat * 0.5 + 0.5) * frameSize;
}

float3 nearer(float3 a, float3 b) {
    return abs(a.z) < abs(b.z) ? a : b;
}

float3 facingAt(float2 pixel, float3 here, float wide) {
    float3 across = nearer(pointAt(pixel + float2(wide, 0)) - here, here - pointAt(pixel - float2(wide, 0)));
    float3 down = nearer(pointAt(pixel + float2(0, wide)) - here, here - pointAt(pixel - float2(0, wide)));
    float3 facing = normalize(cross(across, down));
    return dot(facing, here) > 0.0 ? -facing : facing;
}

float noiseAt(float2 pixel) {
    return frac(52.9829189 * frac(dot(pixel, float2(0.06711056, 0.00583715))));
}
]==]

local MIRROR = SURFACE .. [==[
static const int kSteps = 28;
static const int kNarrow = 5;
static const float kFarthest = 4500.0;
static const float kFirstStep = 14.0;
static const float kGrowth = 1.17;

float4 main(float4 position : SV_Position) : SV_Target0 {
    float2 pixel = floor(position.xy * frameSize / outputSize) + 0.5;
    float3 here = pointAt(pixel);
    if (here.z > kFarthest) {
        return 0.0;
    }
    float3 facing = facingAt(pixel, here, 2.0);
    float level = smoothstep(0.62, 0.8, facing.y) * smoothstep(0.96, 0.99, dot(facing, facingAt(pixel, here, 7.0)));
    if (level <= 0.0) {
        return 0.0;
    }
    float3 sight = normalize(here);
    float3 ray = reflect(sight, facing);
    float stride = kFirstStep * (0.6 + 0.8 * noiseAt(position.xy));
    float gone = 0.0;
    float before = 0.0;
    bool found = false;
    for (int at = 0; at < kSteps && !found; ++at) {
        before = gone;
        gone += stride;
        stride *= kGrowth;
        float3 spot = here + facing * 2.0 + ray * gone;
        float2 on = pixelOf(spot);
        if (spot.z < 20.0 || any(on < 0.0) || any(on >= frameSize)) {
            return 0.0;
        }
        float behind = spot.z - distanceAt(int2(on));
        found = behind > 0.0 && behind < stride * 1.6 + 12.0;
    }
    if (!found) {
        return 0.0;
    }
    for (int cut = 0; cut < kNarrow; ++cut) {
        float middle = (before + gone) * 0.5;
        float3 spot = here + facing * 2.0 + ray * middle;
        if (spot.z > distanceAt(int2(pixelOf(spot)))) {
            gone = middle;
        } else {
            before = middle;
        }
    }
    float2 share = pixelOf(here + facing * 2.0 + ray * gone) / frameSize;
    float2 rim = smoothstep(0.0, 0.12, share) * smoothstep(0.0, 0.12, 1.0 - share);
    float glancing = pow(1.0 - saturate(dot(-sight, facing)), 3.0);
    float strength = level * rim.x * rim.y * (0.12 + 0.88 * glancing) * exp(-gone / 1100.0) * smoothstep(kFarthest, kFarthest * 0.6, here.z);
    return float4(frame.SampleLevel(frameSampler, share, 0).rgb * strength, strength);
}
]==]

local REBOUND = SURFACE .. [==[
static const int kRays = 16;
static const float kReach = 260.0;

float4 main(float4 position : SV_Position) : SV_Target0 {
    float2 pixel = floor(position.xy * frameSize / outputSize) + 0.5;
    float3 here = pointAt(pixel);
    float3 facing = facingAt(pixel, here, 1.0);
    float wide = min(kReach / here.z * frameSize.y / (2.0 * kSlope), frameSize.y * 0.35);
    float turn = noiseAt(position.xy) * 6.2831853;
    float3 total = 0.0;
    for (int ray = 0; ray < kRays; ++ray) {
        float share = (ray + 0.5) / kRays;
        float angle = turn + ray * 2.3999632;
        float2 there = pixel + float2(cos(angle), sin(angle)) * wide * share;
        if (any(there < 0.0) || any(there >= frameSize)) {
            continue;
        }
        float3 away = pointAt(there) - here;
        float reach = length(away);
        float3 light = frame.SampleLevel(frameSampler, there / frameSize, 0).rgb;
        float bright = smoothstep(0.25, 0.8, max(light.r, max(light.g, light.b)));
        total += light * bright * saturate(dot(away / max(reach, 1.0), facing)) * saturate(1.0 - reach / kReach) * share * 2.0;
    }
    return float4(total / kRays, 1.0);
}
]==]

local SOFTEN = [==[
float4 main(float4 position : SV_Position) : SV_Target0 {
    float2 spot = position.xy / outputSize;
    float here = distanceAt(int2(spot * frameSize));
    float4 total = 0.0;
    float weights = 0.0;
    for (int y = -2; y <= 2; ++y) {
        for (int x = -2; x <= 2; ++x) {
            float2 there = spot + float2(x, y) * @wide@ / outputSize;
            float apart = abs(distanceAt(int2(clamp(there, 0.0, 0.999) * frameSize)) - here);
            float weight = exp(-(x * x + y * y) * 0.22 - apart / (here * 0.02 + 1.0));
            total += @from@.SampleLevel(@from@Sampler, there, 0) * weight;
            weights += weight;
        }
    }
    return total / weights;
}
]==]

local BLEND = [==[
float4 main(float4 position : SV_Position) : SV_Target0 {
    float2 spot = position.xy / outputSize;
    float3 look = frameAt(int2(position.xy)).rgb;
    float4 mirrored = mirror.SampleLevel(mirrorSampler, spot, 0);
    float wear = smoothstep(0.04, 0.3, dot(look, float3(0.3, 0.6, 0.1)));
    float shine = @reflections@ * (0.35 + 0.65 * wear);
    look = look * (1.0 - mirrored.a * shine * 0.45) + mirrored.rgb * shine;
    look += rebound.SampleLevel(reboundSampler, spot, 0).rgb * (look + 0.04) * @bounce@ * 2.5;
    return float4(look, 1.0);
}
]==]

local Light = {}

Light.properties = {
	reflections = 45,
	bounce = 50,
	stages = "",
}

local function soften(from, wide)
	return (SOFTEN:gsub("@from@", from):gsub("@wide@", wide))
end

local function share(percent)
	return string.format("%.3f", math.clamp(percent, 0, 100) / 100)
end

function Light:passes()
	local blend = BLEND:gsub("@reflections@", share(self.reflections)):gsub("@bounce@", share(self.bounce))
	return {
		{ name = "roughMirror", inputs = { "frame", "depth" }, format = "rgba16f", scale = 0.5, shader = MIRROR },
		{ name = "mirror", inputs = { "roughMirror", "depth" }, format = "rgba16f", scale = 0.5, shader = soften("roughMirror", "1.0") },
		{ name = "roughRebound", inputs = { "frame", "depth" }, format = "rgba16f", scale = 0.5, shader = REBOUND },
		{ name = "rebound", inputs = { "roughRebound", "depth" }, format = "rgba16f", scale = 0.5, shader = soften("roughRebound", "2.0") },
		{ name = "lit", inputs = { "frame", "mirror", "rebound" }, shader = blend },
	}
end

function Light:isHere()
	local here = World.current_stage()
	if self.stages == "" then
		return true
	end
	for name in string.gmatch(self.stages, "[%w_]+") do
		if name == here then
			return true
		end
	end
	return false
end

function Light:begin(owner)
	self.owner = owner .. " light"
end

function Light:enter()
	if self.screen == nil then
		local found, screen = pcall(require, SCREEN)
		self.screen = if found then screen else false
		if not found then
			Log.warn("lighting", "Living Light needs the Post Processing mod")
		end
	end
	if not self.screen then
		return
	end
	if self:isHere() then
		self.screen.add(self.owner, self:passes())
	else
		self.screen.remove(self.owner)
	end
end

return Light
