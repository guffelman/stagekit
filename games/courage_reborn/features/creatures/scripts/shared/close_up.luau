--!nocheck
local Clock = require("stagekit_clock")
local LifeBar = require("stagekit_life_bar")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")

local EYE = Memory.offsetIn("view_class", "lookat")
local TARGET = EYE + 12
local LENS = Memory.offsetIn("view_class", "fovy")
local UP = vector.create(0, 1, 0)
local SETTLES = 0.12

local CloseUp = {}
local now = nil

local function blended(from, to, share)
	return from + (to - from) * share
end

local function shotAt(shot)
	local share = math.min(1, shot.age / shot.seconds)
	local eased = share * share * (3 - 2 * share)
	return blended(shot.from, shot.to, eased)
end

local function follow()
	if now == nil then
		return
	end
	now.age += Clock.step * Clock.BEAT
	local spot = now.body.joints[now.joint].place
	now.spot = if now.spot then blended(now.spot, spot, 1 - (1 - SETTLES) ^ Clock.step) else spot
end

local function show()
	if now == nil or now.spot == nil then
		return
	end
	local camera, place = Mixin.arg(0, "ptr"), shotAt(now)
	local side = vector.cross(UP, now.ahead)
	local target = now.spot + UP * now.lift
	local eye = target + now.ahead * place.z + side * place.x + UP * place.y
	Memory.writePoint(camera, EYE, Memory.array(eye))
	Memory.writePoint(camera, TARGET, Memory.array(target))
	Mixin.write(camera, LENS, "f32", now.lens)
end

function CloseUp.start(body, joint, shot)
	local index = body:part(joint)
	now = {
		body = body,
		joint = index,
		spot = body.joints and body.joints[index].place,
		ahead = body:forward(),
		from = shot.from,
		to = shot.to,
		seconds = shot.seconds,
		lens = shot.lens,
		lift = shot.lift or 0,
		age = 0,
	}
	body.isClose = true
	LifeBar.cover(true)
end

function CloseUp.stop(body)
	if now and now.body == body then
		now = nil
		body.isClose = false
		LifeBar.cover(false)
	end
end

Clock.onStep(follow)
for _, moment in ipairs({ "view_setup", "camera_draw" }) do
	Mixin.register(moment, "before", show, 0, "stagekit close up")
end
for _, overlay in ipairs({ "dMeter2_Draw", "dAttention_c_Draw" }) do
	Mixin.register(overlay, "before", function(ctx)
		ctx.cancelled = now ~= nil
	end, 0, "stagekit close up")
end

return CloseUp
