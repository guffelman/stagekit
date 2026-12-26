local ActorClass = require("Courage.ActorClass")
local Balance = require("stagekit_combat.balance")
local Clock = require("stagekit_movement.clock")
local Eye = require("stagekit_combat.eye")
local Enemies = require("stagekit_combat.enemies")
local Fields = require("stagekit_movement.fields")
local Ground = require("stagekit_movement.ground")
local Native = require("Augment.Native")

local ACTOR = Fields.of("fopAc_ac_c")
local PLACE, SPEED_Y = ACTOR.current, ACTOR.speed + 4
local SCANNED, FAR, SEEN = 10, 500, 600
local KEPT, ENDS, GRAVITY = 0.82, 4, 3.4
local SINK, FASTEST, JUGGLED, TOUCHED = 1.4, -16, 15, 2
local M = {}
local joltable = {}
local pushable = {}
local moving = {}
local floating = {}
local group, struck, strikes = {}, {}, 0
local hub = nil
local MOST, HELD, FOLLOWS_EYE, STAGGERED = 4, 16, 0.06, 40
local FAN = math.rad(160)
local DRAWN, CLIMBS, RESTED = 0.25, 24, 130
local DROPPED = 130

for _, kind in pairs(Enemies.walkers) do
	pushable[kind] = true
end

local function flat(way)
	return vector.create(way.x, 0, way.z)
end

function M.push(actor, push, lift)
	local up = lift or 0
	moving[ActorClass.id_of(actor)] = {
		push = push,
		lift = up,
		aloft = up > 0,
		juggles = 0,
		health = Native.read(actor, ACTOR.health, "i16"),
	}
end

local function eachNear(middle, reach, act)
	local actors = ActorClass.scan_actors(reach * 2 + 50)
	for at = 1, #actors, SCANNED do
		local place = vector.create(actors[at + 2], actors[at + 3], actors[at + 4])
		if vector.magnitude(place - middle) < reach and actors[at + 9] > 0 then
			act(actors[at], actors[at + 7], flat(place - middle))
		end
	end
end

local function stagger(actor, state)
	Native.write(actor, state.action, "i16", state.stagger)
	Native.write(actor, state.mode, "i16", 0)
end

function M.onJolt(kind, act)
	joltable[kind] = act
end

function M.drop()
	hub = nil
	for _, id in group do
		local actor = ActorClass.find_any(id)
		if moving[id] then
			moving[id].lift = FASTEST
		end
		if actor and floating[id] then
			floating[id](actor)
		end
	end
end

function M.jolt(middle, reach, thrown, lifted)
	local room = MOST - #group
	eachNear(middle, reach, function(actor, kind, away)
		if joltable[kind] then
			joltable[kind](actor, away, thrown, lifted and room > 0)
			room -= 1
		end
	end)
end

function M.stagger(middle, attacker, force)
	local id = ActorClass.id_of(attacker)
	eachNear(middle, FAR, function(actor, kind, away)
		if ActorClass.id_of(actor) ~= id then
			return
		end
		if pushable[kind] and vector.magnitude(away) > 0 then
			M.push(actor, vector.normalize(away) * force)
		end
		if joltable[kind] then
			joltable[kind](actor, away, false)
		end
	end)
end

function M.throw(middle, reach, ahead, spread, force, lift)
	eachNear(middle, reach, function(actor, kind, away)
		if pushable[kind] then
			local way = ahead + away / reach * spread
			M.push(actor, if vector.magnitude(way) > 0 then vector.normalize(way) * force else way, lift)
		end
	end)
end

local function slide(actor, move)
	if vector.magnitude(move.push) <= ENDS or Ground.wallBetween(actor, move.push) then
		move.push = vector.zero
		return
	end
	local kept = Clock.fade(KEPT)
	local slid = move.push * (1 - kept) / (1 - KEPT)
	Native.write(actor, PLACE, "f32", Native.read(actor, PLACE, "f32") + slid.x)
	Native.write(actor, PLACE + 8, "f32", Native.read(actor, PLACE + 8, "f32") + slid.z)
	move.push *= kept
end

local function hold(actor, move, slot)
	local place = Fields.point(actor, PLACE)
	local gap = (slot - place) * Clock.ease(DRAWN)
	move.height = place.y + math.clamp(gap.y, -CLIMBS * Clock.step, CLIMBS * Clock.step)
	move.lift, move.push = 0, vector.zero
	if not Ground.wallBetween(actor, flat(gap) + vector.create(0.1, 0, 0)) then
		Native.write(actor, PLACE, "f32", place.x + gap.x)
		Native.write(actor, PLACE + 8, "f32", place.z + gap.z)
	end
	Native.write(actor, PLACE + 4, "f32", move.height)
	Native.write(actor, SPEED_Y, "f32", 0)
end

local function rise(actor, move, id)
	if not move.aloft then
		return
	end
	local height, health = Native.read(actor, PLACE + 4, "f32"), Native.read(actor, ACTOR.health, "i16")
	if move.lift < 0 and height > move.height + TOUCHED then
		move.aloft = false
		return
	end
	if health < move.health and Balance.spiking() then
		move.lift = FASTEST
	elseif health < move.health then
		move.lift = math.max(move.lift, JUGGLED * Balance.lift(move.juggles))
		move.juggles += 1
	end
	move.health = health
	local slot = M.slot(id)
	if slot and move.lift > FASTEST then
		hold(actor, move, slot)
		return
	end
	local weight = if move.lift > 0 then GRAVITY else SINK
	move.height = height + Clock.launch(move.lift, weight) * Clock.step
	Native.write(actor, PLACE + 4, "f32", move.height)
	Native.write(actor, SPEED_Y, "f32", 0)
	move.lift = math.max(move.lift - weight * Clock.step, FASTEST)
end

function M.float(id, drop)
	floating[id] = drop or nil
end

local function nearer(id, middle, found, near)
	local actor = ActorClass.find_any(id)
	if not actor or Native.read(actor, ACTOR.health, "i16") <= 0 then
		return found, near
	end
	local place = Fields.point(actor, PLACE)
	local away = vector.magnitude(place - middle)
	if away < near then
		return place, away
	end
	return found, near
end

local function regroup()
	table.clear(group)
	for id in floating do
		table.insert(group, id)
	end
	for id, move in moving do
		if move.aloft then
			table.insert(group, id)
		end
	end
	for at = #group, 1, -1 do
		if not M.placeOf(group[at]) then
			table.remove(group, at)
		end
	end
	table.sort(group)
end

function M.count()
	return #group
end

function M.placeOf(id)
	local actor = ActorClass.find_any(id)
	if not actor or Native.read(actor, ACTOR.health, "i16") <= 0 then
		return nil
	end
	return Fields.point(actor, PLACE)
end

local function cost(id, middle)
	local place = M.placeOf(id)
	if hub and place.y < hub.middle.y - DROPPED then
		return math.huge
	end
	local away = vector.magnitude(place - middle)
	local rested = math.min(strikes - (struck[id] or -math.huge), #group)
	return if away < SEEN then away - rested * RESTED else math.huge
end

function M.next(middle)
	local chosen, least = nil, math.huge
	for _, id in group do
		local price = cost(id, middle)
		if price < least then
			chosen, least = id, price
		end
	end
	if chosen then
		strikes += 1
		struck[chosen] = strikes
	end
	return chosen
end

function M.middle()
	local sum = vector.zero
	for _, id in group do
		sum += M.placeOf(id)
	end
	return sum / #group
end

function M.gather(middle, radius)
	hub = { middle = middle, radius = radius, held = HELD, away = if hub then hub.away else Eye.away }
end

function M.swirl(middle, radius, turned)
	local away = if hub then hub.away else Eye.away
	hub = { middle = middle, radius = radius, held = HELD, away = away + turned * Clock.step, swirls = true }
end

function M.hub()
	return hub and hub.middle
end

function M.slot(id)
	local at = hub and table.find(group, id)
	if not at then
		return nil
	end
	if #group == 1 then
		return hub.middle
	end
	if hub.swirls then
		local turn = hub.away + (at - 1) / #group * 2 * math.pi
		return hub.middle + vector.create(math.sin(turn), 0, math.cos(turn)) * hub.radius
	end
	local way = hub.away + ((at - 1) / (#group - 1) - 0.5) * FAN
	local high = if at % 2 == 0 then STAGGERED else -STAGGERED
	return hub.middle + vector.create(math.sin(way) * hub.radius, high, math.cos(way) * hub.radius)
end

function M.aloft(middle)
	local found, near = nil, SEEN
	for id in floating do
		found, near = nearer(id, middle, found, near)
	end
	for id, move in moving do
		if move.aloft then
			found, near = nearer(id, middle, found, near)
		end
	end
	return found
end

function M.watch()
	regroup()
	if hub then
		hub.held -= Clock.step
		hub.away += if hub.swirls then 0 else ((Eye.away - hub.away + math.pi) % (2 * math.pi) - math.pi) * Clock.ease(FOLLOWS_EYE)
		hub = if hub.held > 0 and #group > 0 then hub else nil
	end
	for id, move in pairs(moving) do
		local actor = ActorClass.find_any(id)
		if actor then
			slide(actor, move)
			rise(actor, move, id)
		end
		if not actor or (move.push == vector.zero and not move.aloft) then
			moving[id] = nil
		end
	end
end

function M.reset()
	moving, floating, struck, hub = {}, {}, {}, nil
	table.clear(group)
end

function M.setup()
	for kind, state in pairs(Enemies.staggers) do
		local fields = Fields.of(state.of)
		local found = { action = fields[state.action], mode = fields[state.mode], stagger = state.stagger }
		M.onJolt(kind, function(actor)
			stagger(actor, found)
		end)
	end
end

return M
