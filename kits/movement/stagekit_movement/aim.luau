local ActorClass = require("Courage.ActorClass")
local Fields = require("stagekit_movement.fields")
local Native = require("Augment.Native")

local LINK, ACTOR = Fields.of("daAlink_c"), Fields.of("fopAc_ac_c")
local PLACE, HEADING, FACING = ACTOR.current, ACTOR.current + 14, ACTOR.shape_angle + 2
local STICK_HELD = 0.3
local HALF_TURN = 32768
local ENEMY, SEEN, CLOSE = 2, 900, 130
local AIM, ANYWHERE = math.rad(60), math.pi
local SCANNED = 10

local M = {}

local function toAngle(x, z)
	return math.atan2(x, z)
end

local function off(from, to)
	return math.abs((to - from + math.pi) % (2 * math.pi) - math.pi)
end

local function steering(link)
	return Native.read(link, LINK.mStickValue, "f32") > STICK_HELD
end

local function direction(link)
	local offset = if steering(link) then LINK.mMoveAngle else FACING
	return Native.read(link, offset, "i16") / HALF_TURN * math.pi
end

function M.enemy(link, way, cone)
	local here = Fields.point(link, PLACE)
	local found, near = nil, SEEN
	local actors = ActorClass.scan_actors(SEEN)
	for at = 1, #actors, SCANNED do
		if actors[at + 6] == ENEMY and actors[at + 9] > 0 then
			local gap = vector.create(actors[at + 2], actors[at + 3], actors[at + 4]) - here
			local away = vector.magnitude(vector.create(gap.x, 0, gap.z))
			if away < near and (away < CLOSE or off(way, toAngle(gap.x, gap.z)) < cone) then
				found, near = gap, away
			end
		end
	end
	return found, near
end

function M.face(link, way)
	local angle = math.floor(way / math.pi * HALF_TURN + HALF_TURN) % (2 * HALF_TURN) - HALF_TURN
	Native.write(link, FACING, "i16", angle)
	Native.write(link, HEADING, "i16", angle)
end

function M.move(link, way)
	Native.write(link, HEADING, "i16", math.floor(way / math.pi * HALF_TURN + HALF_TURN) % (2 * HALF_TURN) - HALF_TURN)
end

function M.turn(link, way, most)
	local now = Native.read(link, FACING, "i16") / HALF_TURN * math.pi
	local gap = (way - now + math.pi) % (2 * math.pi) - math.pi
	M.face(link, now + math.clamp(gap, -most, most))
end

function M.bend(link, most)
	if steering(link) then
		M.turn(link, direction(link), most)
	end
end

function M.steer(link)
	if steering(link) then
		M.face(link, direction(link))
	else
		M.at(link)
	end
end

function M.at(link)
	local target = Fields.pointer(link, LINK.mTargetedActor)
	if target then
		local gap = Fields.point(target, PLACE) - Fields.point(link, PLACE)
		M.face(link, toAngle(gap.x, gap.z))
		return
	end
	local way = direction(link)
	local gap = M.enemy(link, way, if steering(link) then AIM else ANYWHERE)
	M.face(link, if gap then toAngle(gap.x, gap.z) else way)
end

return M
