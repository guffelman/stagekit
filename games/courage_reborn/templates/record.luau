--!nocheck
local Hook = require("Augment.Hook")
local Mixin = require("Augment.Mixin")
local Player = require("Courage.Player")
local World = require("Courage.World")
local Memory = require("stagekit_memory")

local HELD = Memory.offsetIn("JUTGamePad", "mButton")
local TURN, STILL = 0x10000, 0.05
local ROUGH_ANGLE, ROUGH_PUSH = 256, 0.25
local HOUR = 15
local NEAR = 300
local LONGEST = 18000
local STEPS, SPARE, SETTLES = 30, 2, 10
local TEST = [[
local Test = require("stagekit_test")

local M = Test.new({
	starts = %s,
	limit = %d,
})

local PLAYED = {
%s
}

function M:testRecorded()
	self:replay(PLAYED)
	self:expect(self:stage() == %q, "to end in %s")
	self:expectAt(%s, %d)
end

return M
]]

local M = {}
local owner, ownerId = nil, nil
local isSetUp = false
local pad = nil
local starts = nil
local steps = nil

local function rounded(value, size)
	return math.floor(value / size + 0.5) * size
end

local function sampleOf(link)
	local held = if pad then Mixin.read(pad, HELD, "u32") else 0
	local push = rounded(math.clamp(link.mStickValue, 0, 1), ROUGH_PUSH)
	if push < STILL then
		return held, 0, 0
	end
	return held, rounded(link.mMoveAngle, ROUGH_ANGLE) % TURN, push
end

local function record(link)
	local last = steps[#steps]
	local buttons, angle, push = sampleOf(link)
	if last and last.buttons == buttons and last.angle == angle and last.push == push then
		last.count += 1
	elseif #steps < LONGEST then
		table.insert(steps, { count = 1, buttons = buttons, angle = angle, push = push })
	end
end

local function placeOf(x, y, z)
	return string.format("{ %.0f, %.0f, %.0f }", x, y, z)
end

function M.setup(mod, id)
	owner, ownerId = mod, id
end

function M.isOn()
	return steps ~= nil
end

function M.start()
	if not Player.get_position() then
		error("wait until Link is in the stage", 0)
	end
	if not isSetUp then
		isSetUp = true
		Mixin.register("JUTGamePad_update", "after", function(ctx)
			pad = ctx.self
		end, 0, ownerId)
		owner:after("daAlink_c_setStickData", function(ctx)
			if steps then
				record(ctx.self)
			end
		end)
	end
	local link = Hook.View("fopAc_ac_c", Player.actor())
	local restart = Memory.game().mRestart
	local back = restart.mRoomPos
	starts = {
		stage = World.current_stage(),
		room = World.current_room(),
		spawn = math.max(Memory.startPoint(), 0),
		at = placeOf(Player.get_position()),
		angle = link.shape_angle.y,
		back = placeOf(back.x, back.y, back.z),
		backAngle = restart.mRoomAngleY,
		hour = Memory.game().mSavedata.mPlayer.mPlayerStatusB.mTime / HOUR,
		hearts = Player.get_hearts() / 4,
	}
	steps = {}
end

function M.stop()
	if steps == nil then
		error("nothing is being recorded", 0)
	end
	local rows, total = {}, 0
	for index, step in ipairs(steps) do
		total += step.count
		rows[index] = string.format("\t{ %d, 0x%X, %d, %g },", step.count, step.buttons, step.angle, step.push)
	end
	local start = string.format(
		"{ stage = %q, room = %d, spawn = %d, at = %s, angle = %d, back = %s, backAngle = %d, hour = %.1f, hearts = %g }",
		starts.stage, starts.room, starts.spawn, starts.at, starts.angle, starts.back, starts.backAngle, starts.hour, starts.hearts
	)
	local limit = math.ceil(total / STEPS * SPARE) + SETTLES
	local stage, place = World.current_stage(), placeOf(Player.get_position())
	starts, steps = nil, nil
	return string.format(TEST, start, limit, table.concat(rows, "\n"), stage, stage, place, NEAR)
end

return M
