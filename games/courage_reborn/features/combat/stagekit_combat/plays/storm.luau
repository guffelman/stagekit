local Actions = require("stagekit_movement.actions")
local Aim = require("stagekit_movement.aim")
local Balance = require("stagekit_combat.balance")
local Clips = require("stagekit_movement.clips")
local Clock = require("stagekit_movement.clock")
local Crowd = require("stagekit_combat.crowd")
local Dive = require("stagekit_combat.plays.dive")
local Effects = require("stagekit_combat.effects")
local Fields = require("stagekit_movement.fields")
local Ground = require("stagekit_movement.ground")
local Link = require("stagekit_movement.link")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local Slash = require("stagekit_combat.plays.slash")
local Sword = require("stagekit_combat.sword")

local AIR_CUT, CUTTING = "_ZN9daAlink_c15procCutJumpInitEi", "_ZN9daAlink_c11procCutJumpEv"
local CUT_TYPE, LIGHT_CUT = Fields.of("daPy_py_c").mCutType, 1
local PROBE = Fields.of("daAlink_c").mLinkGndChk
local REPEAT = 2
local NEARS, FASTEST, WHOOSH = 0.3, 55, 9

local M = { storm = { onMove = true } }
local current, age, middle = nil, 0, nil

local function whirling(link)
	return current ~= nil and Link.action(link) == Actions.AIR_CUT
end

function M.storm.may(link)
	return not whirling(link) and Crowd.count() > 0 and Slash.airCut.may(link)
end

function M.storm.start(link, move)
	Slash.stop()
	current, age = move, 0
	middle = Crowd.hub() or Crowd.middle()
	Balance.begin(move)
	Mixin.call(AIR_CUT, { "ptr", "i32" }, { link, 1 })
	Native.write(link, CUT_TYPE, "u8", LIGHT_CUT)
	Sword.plain(link)
	Link.show(link, Clips[move.whirl], move.whirlRate, 0, move.whirlLength, move.whirlBlend)
	Link.grip(link)
	Native.write(link, Link.REPEATS, "u8", REPEAT)
	Native.write(link, Link.LOOP, "i16", 0)
	local floor = Ground.height(link, PROBE, middle) or middle.y - move.high
	Effects.open(link, move, middle)
	middle = vector.create(middle.x, floor + move.high, middle.z)
end

local function crash(link)
	local move = current
	current = nil
	Crowd.drop()
	Dive.dive.start(link, move)
end

local function whirl(ctx)
	local link, move = ctx.self, current
	if not whirling(link) then
		return
	end
	age += Clock.step
	if age >= move.ticks then
		crash(link)
		return
	end
	if age % WHOOSH < Clock.step then
		Effects.call(move, "whoosh", link, move)
	end
	Crowd.swirl(middle, move.radius, move.swirl)
	local gap = middle + vector.create(0, move.above, 0) - Link.place(link)
	Aim.move(link, math.atan2(gap.x, gap.z))
	Link.run(link, math.min(math.sqrt(gap.x * gap.x + gap.z * gap.z) * NEARS, FASTEST))
	Link.rise(link, math.clamp(gap.y * NEARS, -FASTEST, FASTEST))
end

function M.watch(link)
	if current and Link.action(link) ~= Actions.AIR_CUT then
		current = nil
		Effects.close()
	end
end

function M.weigh(link)
	if whirling(link) then
		Link.weigh(link, 0)
	end
end

function M.active()
	return current
end

function M.reset()
	current = nil
end

function M.setup(id)
	Mixin.register(CUTTING, "before", whirl, 0, id)
end

return M
