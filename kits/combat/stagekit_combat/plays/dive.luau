local Actions = require("stagekit_movement.actions")
local Balance = require("stagekit_combat.balance")
local Clips = require("stagekit_movement.clips")
local Clock = require("stagekit_movement.clock")
local Crowd = require("stagekit_combat.crowd")
local Effects = require("stagekit_combat.effects")
local Fields = require("stagekit_movement.fields")
local Impact = require("stagekit_combat.impact")
local Link = require("stagekit_movement.link")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local Slash = require("stagekit_combat.plays.slash")
local Spin = require("stagekit_combat.plays.spin")
local Sword = require("stagekit_combat.sword")

local AIR_CUT, BIG_LANDING = "_ZN9daAlink_c11procCutJumpEv", "_ZN9daAlink_c24procCutLargeJumpLandInitEi"
local RECOVER = "_ZN9daAlink_c20procCutLargeJumpLandEv"
local RING = "_ZN9daAlink_c13initCutTurnAtEfi"
local STRAIGHT, LIGHT = 2, 1
local GROWN, WIDEST = Fields.of("daAlink_c").field_0x347c, Fields.of("daAlink_c").field_0x3478
local STRUCK_BY = 12
local JUMP_STRIKE = { enemies = "throw" }

local M = { dive = {} }
local current, age, landing, slamming = nil, -1, nil, false

function M.dive.may()
	return age < 0
end

function M.dive.start(link, move)
	age, current = 0, move
	Balance.begin(move)
	Spin.stop()
	Slash.stop()
	Sword.soften(link, LIGHT)
	Link.show(link, Clips[move.clip], 1, move.raised, move.last, move.blend)
end

function M.watch(link)
	slamming = Link.action(link) == Actions.SLAM_LAND
	if not slamming then
		landing = nil
	end
	if age >= 0 and Link.action(link) ~= Actions.AIR_CUT then
		age = -1
		Effects.close()
	end
end

local function fall(ctx)
	if age < 0 then
		return
	end
	local link = ctx.self
	age += Clock.step
	if Clock.passes(age, current.hang) then
		Native.write(link, Link.FRAME, "f32", current.falling)
	end
	Link.run(link, current.float)
	Link.rise(link, if age < current.hang then current.float else -current.speed)
end

local function land(ctx)
	local link, move = ctx.self, current
	local bursting = move and move.bursts == true and Effects.showing()
	if age < 0 or Link.action(link) ~= Actions.AIR_CUT_LAND then
		return
	end
	age, landing = -1, move
	Link.rise(link, 0)
	Impact.blast, Impact.silent = bursting, bursting
	Mixin.call(BIG_LANDING, { "ptr", "i32" }, { link, STRAIGHT })
	Impact.silent = false
	Link.show(link, Clips[move.landing], Native.read(link, Link.RATE, "f32"), 0, move.landingLength, move.landingBlend)
	Sword.soften(link, move.power)
	Crowd.throw(Link.place(link), move.reach, vector.zero, 1, move.push, move.lift)
	Crowd.jolt(Link.place(link), move.reach, true)
	if move.bursts then
		Native.write(link, GROWN, "f32", move.reach)
		Native.write(link, WIDEST, "f32", move.reach)
	end
	if bursting then
		Effects.burst(link)
	end
end

local function recover(ctx)
	if landing and not Balance.hit(landing) and Link.frame(ctx.self) >= STRUCK_BY then
		Native.write(ctx.self, Link.RATE, "f32", landing.miss)
	end
end

local function temper()
	if landing then
		Mixin.setArg(1, "i32", landing.power)
		if landing.bursts then
			Mixin.setArg(0, "f32", landing.reach)
		end
	end
end

function M.weigh(link)
	if age >= 0 and Link.action(link) == Actions.AIR_CUT then
		Link.weigh(link, 0)
	end
end

function M.falling()
	return if age >= 0 then current else nil
end

function M.landing()
	return landing or (if slamming then JUMP_STRIKE else nil)
end

function M.reset()
	age, landing, slamming = -1, nil, false
end

function M.setup(id)
	Mixin.register(AIR_CUT, "before", fall, 0, id)
	Mixin.register(AIR_CUT, "after", land, 0, id)
	Mixin.register(RECOVER, "before", recover, 0, id)
	Mixin.register(RING, "before", temper, 0, id)
end

return M
