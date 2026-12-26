local Actions = require("stagekit_movement.actions")
local Clock = require("stagekit_movement.clock")
local Fields = require("stagekit_movement.fields")
local Native = require("Augment.Native")

local LINK, PLACE = Fields.of("daAlink_c"), Fields.of("fopAc_ac_c").current
local EASE = {
	[Actions.SWING] = 0.05,
	[Actions.FINISHER] = 0.05,
	[Actions.ROLL] = 0.05,
	[Actions.SIDE_STEP] = 0.05,
	[Actions.BACK_JUMP] = 0.05,
}
local USUAL_EASE = 0.09
local LEAN, MOST_LEAN, LEAN_RATE = 0.075, 0.2, 0.22
local JUMPED = 80

local M = {}
local action, last, pace, lean = nil, nil, vector.zero, vector.zero

local function limited(v, most)
	local size = vector.magnitude(v)
	return if size > most then v * (most / size) else v
end

local function leanFor(place)
	local moved = if last then (place - last) / Clock.step else vector.zero
	last = place
	if vector.magnitude(moved) > JUMPED then
		moved = pace
	end
	moved = vector.create(moved.x, 0, moved.z)
	local gained = moved - pace
	pace += gained * Clock.ease(0.5)
	return limited(vector.create(gained.z, 0, -gained.x) * LEAN, MOST_LEAN)
end

function M.update(link, rig)
	local now = Native.read(link, LINK.mProcID, "u16")
	if action and now ~= action then
		rig:ease(EASE[now] or USUAL_EASE)
	end
	action = now
	local place = Fields.point(link, PLACE)
	lean += (leanFor(place) - lean) * Clock.ease(LEAN_RATE)
	rig:lean(place, lean)
end

return M
