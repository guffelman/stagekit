local Actions = require("stagekit_movement.actions")
local Aim = require("stagekit_movement.aim")
local Balance = require("stagekit_combat.balance")
local Clock = require("stagekit_movement.clock")
local Fields = require("stagekit_movement.fields")
local Ground = require("stagekit_movement.ground")
local Link = require("stagekit_movement.link")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local Sword = require("stagekit_combat.sword")

local AIR_CUT, SPIN = "_ZN9daAlink_c15procCutJumpInitEi", "_ZN9daAlink_c11procCutJumpEv"
local CUT_TYPE, LIGHT_CUT = Fields.of("daPy_py_c").mCutType, 1
local HELD, PROBE = Fields.of("daAlink_c").mItemButton, Fields.of("daAlink_c").mLinkGndChk
local STICK = Fields.of("daAlink_c").mStickValue
local B, STEERS = 8, 0.3
local CLEAR, AHEAD, LIFTS = 45, 70, 45
local REPEAT = 2

local M = { spin = { onMove = true } }
local current, count, age, lofted = nil, 0, 0, false

local function spinning(link)
	return count > 0 and Link.action(link) == Actions.AIR_CUT
end

function M.spin.may(link, move)
	if Link.aloft(link) then
		return true
	end
	return spinning(link) and age >= current.again and count < move.most
end

function M.spin.start(link, move)
	count += 1
	age, current = 0, move
	Balance.begin(move)
	Mixin.call(AIR_CUT, { "ptr", "i32" }, { link, 1 })
	Native.write(link, CUT_TYPE, "u8", LIGHT_CUT)
	Sword.soften(link, move.power)
	Sword.plain(link)
	Aim.at(link)
	Native.write(link, Link.REPEATS, "u8", REPEAT)
	Native.write(link, Link.LAST, "i16", move.loop[2])
	Native.write(link, Link.LOOP, "i16", move.loop[1])
	Native.write(link, Link.FRAME, "f32", move.loop[1])
	Native.write(link, Link.RATE, "f32", move.rate)
	Link.run(link, move.speed)
	Link.rise(link, Clock.launch(if count == 1 then move.rise else move.keepUp, move.fall))
end

local function clear(link)
	local place = Link.place(link)
	local floor = math.max(Ground.height(link, PROBE, place) or -math.huge, Ground.height(link, PROBE, place + Link.ahead(link) * AHEAD) or -math.huge)
	local short = floor + CLEAR - place.y
	if short > 0 then
		Link.rise(link, math.min(short / 2, LIFTS))
	end
end

local function holding(link)
	return age < current.holds and bit32.btest(Native.read(link, HELD, "u8"), B)
end

local function glide(link)
	if Native.read(link, STICK, "f32") > STEERS then
		Aim.steer(link)
	end
	Link.rise(link, 0)
	Link.run(link, current.speed)
	clear(link)
end

local function turn(ctx)
	local link, move = ctx.self, current
	if not spinning(link) then
		return
	end
	age += Clock.step
	if age > 1 and (Link.frame(link) - move.loop[1]) % move.turn < move.rate * Clock.step then
		Link.sound(link, Link.SWING_SOUND)
	end
	if age > move.ticks and holding(link) then
		glide(link)
		return
	end
	if age > move.ticks then
		Link.run(link, if lofted then move.drift else move.leaves)
		return
	end
	local gap, near = Aim.enemy(link, Link.heading(link), math.rad(move.cone))
	if gap then
		Link.rise(link, math.clamp((gap.y + move.over) / 4, move.sink, move.climb))
	end
	if not gap and holding(link) then
		glide(link)
		return
	end
	local passing = gap and near < move.close
	Link.run(link, if passing then move.passing elseif lofted and not gap then move.drift else move.speed)
	clear(link)
end

function M.watch(link)
	local cutting = Link.action(link) == Actions.AIR_CUT
	lofted = lofted and (cutting or Link.aloft(link))
	if not cutting then
		count = 0
	end
end

function M.weigh(link)
	if spinning(link) then
		Link.weigh(link, if holding(link) then 0 else current.fall)
	end
end

function M.active()
	return if count > 0 then current else nil
end

function M.spent(link)
	return spinning(link) and age >= current.again and count >= current.most
end

function M.finish()
	count, lofted = 0, false
end

function M.stop()
	count = 0
end

function M.loft()
	lofted = true
end

function M.lofted()
	return lofted
end

function M.reset()
	count, lofted = 0, false
end

function M.setup(id)
	Mixin.register(SPIN, "before", turn, 0, id)
end

return M
