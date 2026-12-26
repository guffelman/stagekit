local Actions = require("stagekit_movement.actions")
local Aim = require("stagekit_movement.aim")
local Ask = require("stagekit_movement.ask")
local Balance = require("stagekit_combat.balance")
local Clock = require("stagekit_movement.clock")
local Crowd = require("stagekit_combat.crowd")
local Fields = require("stagekit_movement.fields")
local Link = require("stagekit_movement.link")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")

local START, CLEAVE = "_ZN9daAlink_c15procCutTurnInitEii", "_ZN9daAlink_c11procCutTurnEv"
local PLACE_HITS = "_ZN9daAlink_c14setAtCollisionEv"
local RING = "_ZN9daAlink_c16setCutTurnEffectEv"
local START_TRAIL = "_ZN14daAlink_blur_c8initBlurEfiPK4cXyzS2_S2_"
local TRAIL = "_ZN14daAlink_blur_c8copyBlurEPK4cXyzS2_S2_"

local LINK = Fields.of("daAlink_c")
local STRIKE_START, STRIKE_END, RELEASE = LINK.field_0x3484, LINK.field_0x3488, LINK.field_0x3480
local WIDTH, MOST_WIDTH = LINK.field_0x347c, LINK.field_0x3478
local CENTER = LINK.mAtSph + Fields.of("dCcD_Sph").mCenter

local BLUR = Fields.of("daAlink_blur_c")
local TRAIL_POINTS, TRAIL_GLOW = LINK.m_swordBlur + BLUR.field_0x14, LINK.m_swordBlur + BLUR.field_0x20
local EDGE = { Fields.of("daPy_py_c").mSwordTopPos, LINK.field_0x3498, LINK.field_0x34a4 }

local FADED, GLOW, SPREAD = 10, 90, 0.5

local M = {}
local move = nil
local swung, cleaving, trailing = true, false, false

local function reachOf(link)
	local ahead = Link.ahead(link)
	return Link.place(link) + ahead * move.ahead, ahead
end

local function start(ctx)
	local link = ctx.self
	move = Ask.game("charged")
	if not move then
		return
	end
	Balance.begin(move)
	Ask.pay(move)
	local flicked = Mixin.arg(0, "i32") ~= 0
	if not flicked then
		Aim.at(link)
	end
	Native.write(link, Link.LAST, "i16", move.length)
	Native.write(link, STRIKE_START, "f32", move.strike[1])
	Native.write(link, STRIKE_END, "f32", move.strike[2])
	Native.write(link, RELEASE, "f32", move.rest)
	Native.write(link, WIDTH, "f32", move.reach)
	Native.write(link, MOST_WIDTH, "f32", move.reach)
	swung = false
end

local function charge(ctx)
	local link = ctx.self
	if not move then
		return
	end
	if Link.frame(link) >= move.swings then
		if Native.read(link, Link.RATE, "f32") == move.hurry then
			Native.write(link, Link.RATE, "f32", 1)
		end
		return
	end
	local gap, near = Aim.enemy(link, Link.heading(link), math.rad(move.cone))
	local arrived = gap and near < move.stop
	Link.run(link, if arrived then move.carry else move.speed)
	Native.write(link, Link.RATE, "f32", if arrived then move.hurry else 1)
end

local function follow(ctx)
	if move and not swung and Link.frame(ctx.self) >= move.strike[1] then
		swung = true
		Link.run(ctx.self, move.carry)
		local middle, ahead = reachOf(ctx.self)
		Crowd.throw(middle, move.reach, ahead, SPREAD, move.push)
	end
end

local function trail(link)
	local frame = Link.frame(link)
	if frame < move.swings or frame > move.trail then
		trailing = false
		return
	end
	local base = Fields.address(link)
	local blur, tip, middle, hilt = base + LINK.m_swordBlur, base + EDGE[1], base + EDGE[2], base + EDGE[3]
	if trailing then
		Mixin.call(TRAIL, { "u64", "u64", "u64", "u64" }, { blur, tip, middle, hilt })
	else
		Mixin.call(START_TRAIL, { "u64", "f32", "i32", "u64", "u64", "u64" }, { blur, 0, 0, tip, middle, hilt })
	end
	trailing = true
end

local function hideRing(ctx)
	if cleaving then
		ctx.cancelled = true
	end
end

local function keepTrail(ctx)
	if cleaving and trailing then
		Native.write(ctx.self, TRAIL_POINTS, "i32", Native.read(ctx.self, TRAIL_POINTS, "i32") + math.round(FADED * Clock.step))
	end
end

local function reachAhead(ctx)
	local link = ctx.self
	cleaving = move ~= nil and Link.action(link) == Actions.CLEAVE
	if not cleaving then
		trailing = false
		return
	end
	trail(link)
	Native.write(link, TRAIL_GLOW, "i32", GLOW)
	local center = reachOf(link)
	Native.write(link, CENTER, "f32", center.x)
	Native.write(link, CENTER + 4, "f32", center.y + move.height)
	Native.write(link, CENTER + 8, "f32", center.z)
end

function M.active()
	return if cleaving then move else nil
end

function M.reset()
	move, cleaving, trailing = nil, false, false
end

function M.setup(id)
	Mixin.register(START, "after", start, 0, id)
	Mixin.register(CLEAVE, "before", charge, 0, id)
	Mixin.register(CLEAVE, "after", follow, 0, id)
	Mixin.register(RING, "before", hideRing, 0, id)
	Mixin.register(PLACE_HITS, "before", keepTrail, 0, id)
	Mixin.register(PLACE_HITS, "after", reachAhead, 0, id)
end

return M
