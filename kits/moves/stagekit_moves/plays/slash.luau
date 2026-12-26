local Actions = require("stagekit_moves.actions")
local Aim = require("stagekit_moves.aim")
local Air = require("stagekit_moves.plays.air")
local Ask = require("stagekit_moves.ask")
local Balance = require("stagekit_moves.balance")
local Clips = require("stagekit_moves.clips")
local Clock = require("stagekit_moves.clock")
local Crowd = require("stagekit_moves.crowd")
local Eye = require("stagekit_moves.eye")
local Fields = require("stagekit_moves.fields")
local Impact = require("stagekit_moves.impact")
local Link = require("stagekit_moves.link")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local Spin = require("stagekit_moves.plays.spin")

local AIR_CUT, CUTTING = "_ZN9daAlink_c15procCutJumpInitEi", "_ZN9daAlink_c11procCutJumpEv"
local FALL, KEEP_SPEED, FALL_BLEND = "_ZN9daAlink_c12procFallInitEif", 2, 4
local PLAYER = Fields.of("daPy_py_c")
local CUT_TYPE, FLAGS, CUTS = PLAYER.mCutType, PLAYER.mResetFlg0, 2
local LIGHT_CUT, GAME_CUTS_FROM = 1, 13
local EAGER, FASTEST, FASTEST_UP = 0.7, 190, 90
local PACE, SHORTEST, LONGEST = 74, 2, 3.5
local HOP, LONG_HOP = 45, 260
local POP, SINKS, FORGIVEN = 13, 3.4, 2
local GRAVITY = -3.4
local HANDS, LOWEST = 30, 120
local CLICKING, RING, HUDDLE, AHEAD, HIGH, TURNS = 14, 150, 40, 80, 230, 1.2
local EACH, FIRST, MOST = 4, 3, 4

local M = { airCut = { onMove = true } }
local current, count, queued = nil, 0, false
local target, sinceClick, floor = nil, math.huge, 0
local buoy, bounced, misses, swished = 0, false, 0, false
local pull, held = GRAVITY, false
local from, travel, arrives = vector.zero, 0, 0

local function slashing(link)
	return current ~= nil and Link.action(link) == Actions.AIR_CUT
end

function M.airCut.may(link)
	if slashing(link) then
		return Link.frame(link) >= current.chain
	end
	return Link.aloft(link) or Spin.spent(link)
end

local function gather(link, move)
	local place = Link.place(link)
	target = Crowd.next(place)
	if not target then
		return
	end
	if move.heavy then
		Crowd.gather(place + Link.ahead(link) * AHEAD - vector.create(0, move.above, 0), HUDDLE)
		return
	end
	local middle = Crowd.middle()
	Crowd.gather(Crowd.hub() or vector.create(middle.x, math.max(floor + HIGH, place.y), middle.z), RING)
end

local function goalOf(move, place)
	local high = math.max(place.y - HANDS + move.above, floor + LOWEST)
	return vector.create(place.x - math.sin(Eye.away) * move.arm, high, place.z - math.cos(Eye.away) * move.arm)
end

local function leap(link, move)
	local place = target and Crowd.placeOf(target)
	from, travel, arrives = Link.place(link), 0, 0
	if place and not move.heavy then
		arrives = math.clamp(vector.magnitude(goalOf(move, place) - from) / PACE, SHORTEST, LONGEST)
		Native.write(link, Link.RATE, "f32", move.strike[1] / arrives)
	end
end

local function hopping()
	return travel < arrives
end

function M.airCut.start(link, move)
	local speed = Link.climb(link)
	if count == 0 then
		pull = Air.falls() or GRAVITY
	end
	held = bounced
	misses = if count == 0 or bounced then 0 else misses + 1
	current, queued, bounced, swished = move, false, false, false
	count += 1
	Spin.finish()
	Balance.begin(move)
	Mixin.call(AIR_CUT, { "ptr", "i32" }, { link, 1 })
	Link.soften(link, move.power)
	Link.widen(link, move.width)
	if not move.heavy then
		Native.write(link, CUT_TYPE, "u8", LIGHT_CUT)
		Link.plain(link)
	end
	gather(link, move)
	Impact.small = target ~= nil and not move.heavy
	if not target then
		Aim.at(link)
	end
	Link.show(link, Clips[move.clip], move.rate, 0, move.length, move.blend)
	Link.grip(link)
	Native.write(link, Link.REPEATS, "u8", 0)
	leap(link, move)
	Link.run(link, move.speed)
	held = held or target ~= nil
	Link.rise(link, if held then Clock.launch(move.rise, move.fall) else speed)
end

function M.watch(link)
	sinceClick = if Ask.now.pressed.B then 0 else sinceClick + Clock.step
	if slashing(link) then
		queued = queued or Ask.now.pressed.B
		return
	end
	current, queued, Impact.small = nil, false, false
	if not Link.aloft(link) and not Spin.active() then
		count, buoy = 0, 0
		floor = Link.place(link).y
	end
end

function M.clicking()
	return sinceClick < CLICKING
end

function M.asks()
	local wanted = queued or Ask.now.pressed.B or (Crowd.count() > 0 and M.clicking())
	return if wanted then count + 1 else nil
end

function M.finishing()
	return count >= math.min(Crowd.count(), MOST) * EACH + FIRST
end

local function turnTo(link, way)
	local now, most = Link.heading(link), TURNS * Clock.step
	local off = (way - now + math.pi) % (2 * math.pi) - math.pi
	Aim.face(link, now + math.clamp(off, -most, most))
end

local function bounce(link, move, short)
	if not bounced and Balance.hit(move) then
		bounced, misses, buoy = true, 0, POP
	end
	if bounced or misses > FORGIVEN or Link.frame(link) > move.strike[2] then
		Link.rise(link, buoy)
		buoy = math.max(buoy - SINKS * Clock.step, -FASTEST_UP)
		return
	end
	buoy = 0
	Link.rise(link, math.clamp(short * EAGER, -FASTEST_UP, FASTEST_UP))
end

local function hop(link, goal)
	local share = math.min(travel / arrives, 1)
	local eased = share * share * (3 - 2 * share)
	local far = goal - from
	local arc = HOP * math.sin(share * math.pi) * math.min(vector.magnitude(far) / LONG_HOP, 1)
	local way = (from + far * eased + vector.create(0, arc, 0) - Link.place(link)) / Clock.step
	Aim.move(link, math.atan2(way.x, way.z))
	Link.run(link, math.min(math.sqrt(way.x * way.x + way.z * way.z), FASTEST))
	Link.rise(link, math.clamp(way.y, -FASTEST_UP, FASTEST_UP))
end

local function chase(link, move, place)
	local goal = goalOf(move, place)
	turnTo(link, Eye.away)
	if hopping() then
		travel += Clock.step
		hop(link, goal)
		if not hopping() then
			Native.write(link, Link.RATE, "f32", move.rate)
		end
		return
	end
	local gap = goal - Link.place(link)
	Aim.move(link, math.atan2(gap.x, gap.z))
	Link.run(link, math.min(math.sqrt(gap.x * gap.x + gap.z * gap.z) * EAGER, FASTEST))
	bounce(link, move, gap.y)
end

local function approach(link, move)
	local gap, near = Aim.enemy(link, Link.heading(link), math.rad(move.cone))
	if not gap then
		return
	end
	Link.run(link, if near < move.close then move.passing else move.speed)
	if held and near < move.reach then
		Link.rise(link, math.clamp((gap.y + move.over) / 4, move.sink, move.climb))
	end
end

local function lift(link, move)
	if not bounced and Balance.hit(move) then
		bounced, held = true, true
		Link.rise(link, Clock.launch(move.rise, move.fall))
	end
end

local function follow(link, move, struck)
	local place = target and Crowd.placeOf(target)
	if place and move.heavy and not struck then
		Link.run(link, 0)
		Link.rise(link, 0)
	elseif place and not move.heavy then
		chase(link, move, place)
	else
		lift(link, move)
		if not struck then
			approach(link, move)
		end
	end
end

local function before(ctx)
	local link = ctx.self
	if not slashing(link) then
		return
	end
	local frame = Link.frame(link)
	follow(link, current, frame > current.strike[2])
	if not current.heavy and frame >= current.length - 0.5 then
		local move = current
		current = nil
		ctx.cancelled = true
		ctx.ret = Mixin.call(FALL, { "ptr", "i32", "f32" }, { link, KEEP_SPEED, FALL_BLEND })
		Air.carry(if held then move.leaves else pull)
	end
end

local function after(ctx)
	local link = ctx.self
	if not slashing(link) then
		return
	end
	local frame = Link.frame(link)
	if hopping() or frame >= GAME_CUTS_FROM or frame < current.strike[1] or frame > current.strike[2] then
		return
	end
	if not swished then
		swished = true
		Link.sound(link, Link.SWING_SOUND)
	end
	Native.write(link, FLAGS, "u32", bit32.bor(Native.read(link, FLAGS, "u32"), CUTS))
end

function M.weigh(link)
	if slashing(link) then
		Link.weigh(link, if hopping() then 0 elseif held then current.fall else pull)
	end
end

function M.current(link)
	return if slashing(link) then current else nil
end

function M.stop()
	current, queued = nil, false
end

function M.reset()
	current, count, queued, target = nil, 0, false, nil
end

function M.setup(id)
	Mixin.register(CUTTING, "before", before, 0, id)
	Mixin.register(CUTTING, "after", after, 0, id)
end

return M
