local Aim = require("stagekit_movement.aim")
local Air = require("stagekit_movement.plays.air")
local Ask = require("stagekit_movement.ask")
local Clips = require("stagekit_movement.clips")
local Clock = require("stagekit_movement.clock")
local Fields = require("stagekit_movement.fields")
local Link = require("stagekit_movement.link")
local Native = require("Augment.Native")

local FALLEN_FROM = Fields.of("daAlink_c").mFallHeight

local M = { fly = { onMove = true } }
local flight, age, posed, flown = nil, 0, nil, false

function M.fly.may(link)
	return not flight and not flown and (Link.neutral(link) or Link.aloft(link))
end

function M.fly.start(link, move)
	Air.jump(link, move.lift, move.fall)
	flight, age, posed, flown = move, 0, nil, true
end

local function pose(link)
	local action = Link.action(link)
	if posed ~= action then
		posed = action
		Link.show(link, Clips[flight.clip], flight.rate, flight.from, flight.to, flight.blend)
	end
end

function M.move(link)
	if not flight then
		return
	end
	age += Clock.step
	if not Link.aloft(link) or age > flight.ticks or not Ask.now.held[flight.button] then
		flight = nil
		return
	end
	pose(link)
	Aim.bend(link, math.rad(flight.turn) * Clock.step)
	Link.run(link, flight.speed)
	Link.rise(link, if age < flight.climbs then flight.lift else flight.sinks)
	Native.write(link, FALLEN_FROM, "f32", Link.place(link).y)
end

function M.watch(link)
	flown = flown and Link.aloft(link)
end

function M.weigh(link)
	if flight then
		Link.weigh(link, 0)
	end
end

function M.reset()
	flight, flown = nil, false
end

return M
