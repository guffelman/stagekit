local Actions = require("stagekit_moves.actions")
local Aim = require("stagekit_moves.aim")
local Clips = require("stagekit_moves.clips")
local Clock = require("stagekit_moves.clock")
local Fields = require("stagekit_moves.fields")
local Link = require("stagekit_moves.link")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")

local JUMP, ON_FOOT = "_ZN9daAlink_c17procSmallJumpInitEi", 2
local ROLL = "_ZN9daAlink_c17procFrontRollInitEv"
local TRIGGER, BUTTON_A = Fields.of("daAlink_c").mItemTrigger, 16

local M = { leap = { onMove = true }, glide = { onMove = true }, roll = {}, putAway = {} }
local jumping, fall = false, 0
local dash, left, dashed, hopped = nil, 0, false, false

local function jump(link, speed, falls)
	local pace = Link.pace(link)
	Mixin.call(JUMP, { "ptr", "i32" }, { link, ON_FOOT })
	Link.rise(link, Clock.launch(speed, falls))
	Link.run(link, pace)
	jumping, fall = true, falls
end

function M.leap.may(link)
	return Link.neutral(link) or Link.aloft(link) and not hopped
end

function M.leap.start(link, move)
	hopped = Link.aloft(link)
	jump(link, move.speed, move.fall)
end

function M.glide.may(link)
	return jumping and not dashed and Link.aloft(link)
end

function M.glide.start(link, move)
	jump(link, 0, fall)
	Link.show(link, Clips[move.clip], move.rate, move.from, move.to, move.blend)
	Aim.steer(link)
	dash, left, dashed = move, move.ticks, true
end

function M.roll.start(link)
	Mixin.call(ROLL, { "ptr" }, { link })
end

function M.putAway.start(link)
	Native.write(link, TRIGGER, "u8", bit32.bor(Native.read(link, TRIGGER, "u8"), BUTTON_A))
end

function M.watch(link)
	if not Link.aloft(link) then
		local cutting = Link.action(link) == Actions.AIR_CUT
		dashed, hopped = dashed and cutting, hopped and cutting
	end
end

function M.falls()
	return if jumping then fall else nil
end

function M.carry(falls)
	jumping, fall = true, falls
end

function M.move(link)
	if left == 0 then
		return
	end
	left = if Link.aloft(link) then math.max(left - Clock.step, 0) else 0
	Link.rise(link, 0)
	Link.run(link, if left > 0 then dash.speed else dash.leaves)
end

function M.weigh(link)
	jumping = jumping and Link.aloft(link)
	if jumping then
		Link.weigh(link, if left > 0 then 0 else fall)
	end
end

function M.reset()
	jumping, dash, left, dashed, hopped = false, nil, 0, false, false
end

return M
