local Balance = require("stagekit_combat.balance")
local Clock = require("stagekit_movement.clock")
local Crowd = require("stagekit_combat.crowd")
local Fields = require("stagekit_movement.fields")
local Foe = require("stagekit_combat.foe")
local Ground = require("stagekit_movement.ground")
local Impact = require("stagekit_combat.impact")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local Player = require("stagekit_movement.body.player")
local Reaction = require("stagekit_combat.reaction")
local Rig = require("stagekit_movement.body.rig")

local ACTOR = Fields.of("fopAc_ac_c")
local PLACE, FACING, SPEED = ACTOR.current, ACTOR.shape_angle + 2, ACTOR.speedF
local HALF_TURN = 32768
local LIGHT, HEAVY, LIFT = 0.5, 1.1, 0.35
local LAUNCHED, LIFTED, FLIGHT = 900, 260, 0.6
local ROOM = { 1, 0.6, 0.3, 0.1 }
local RAPID = 4

local SPEED_Y = ACTOR.speed + 4
local AFLOAT, SETTLED, LOW = 75, 60, 45
local TOSSED, TOSSED_AWAY, POPPED, KNOCKED = 950, 60, 125, 170
local HANG, HOVERS, FALLS, SLOWS, CARRIED, JOLT = 34, 380, 1700, 0.92, 0.6, 0.9
local LOOSENS = 0.55
local GATHERS, RUSHES, FOLLOWS, LINGERS = 7, 800, 0.72, 6
local TILTS = {
	vector.create(-0.6, 0, 0.3),
	vector.create(0.5, 0.6, -0.7),
	vector.create(-1, -0.7, 0),
	vector.create(0.2, 1, 0.9),
	vector.create(-1.4, 0.3, -0.4),
}
local SECONDS = 1 / 30
local SPIKED, SPIKED_AWAY, PLUNGED = 1100, 220, 40
local BLAST, BLOWN, CRATER = 340, 34, 1.2
local FLINCH = 0.05

local M = {}
local rigs = {}
local before = nil

local function idOf(actor)
	return Native.read(actor, ACTOR.id, "u32")
end

local function release(id)
	if rigs[id] then
		Crowd.float(id, false)
		rigs[id]:release()
		rigs[id] = nil
	end
end

local function heading(rig)
	local along = rig:joint(rig.foe.head) - rig:joint(rig.foe.root)
	return math.atan2(along.x, along.z)
end

local function standUp(actor, rig)
	local turn = (rig.heading - heading(rig)) / math.pi * HALF_TURN
	local facing = (Native.read(actor, FACING, "i16") + turn + HALF_TURN) % (2 * HALF_TURN) - HALF_TURN
	Native.write(actor, FACING, "i16", math.floor(facing))
	rig:rise()
end

local function followBody(actor, rig)
	Native.write(actor, PLACE, "f32", rig.root.x)
	Native.write(actor, PLACE + 8, "f32", rig.root.z)
	Native.write(actor, SPEED, "f32", 0)
	rig.heading = heading(rig)
end

local function land(actor, rig)
	rig.aloft, rig.flight = nil, nil
	Crowd.float(idOf(actor), false)
end

local function hover(actor, rig)
	local slot = Crowd.slot(idOf(actor))
	if not slot then
		return false
	end
	local want = (slot + vector.create(0, rig.foe.hips, 0) - rig.root) * GATHERS
	local size = vector.magnitude(want)
	if size > RUSHES then
		want *= RUSHES / size
	end
	rig.flight += (want - rig.flight) * (1 - Clock.fade(FOLLOWS))
	rig.hang, rig.aloft = math.max(rig.hang, LINGERS), AFLOAT
	return true
end

local function sink(rig)
	local flight = rig.flight
	rig.hang -= Clock.step
	local weight = if rig.hang > 0 and flight.y <= POPPED then HOVERS else FALLS
	rig.flight = vector.create(flight.x, 0, flight.z) * Clock.fade(SLOWS) + vector.create(0, flight.y - weight * SECONDS * Clock.step, 0)
end

local function glide(actor, rig)
	if not hover(actor, rig) then
		sink(rig)
	end
	local along = vector.create(rig.flight.x, 0, rig.flight.z)
	if vector.magnitude(along) > 1 and Ground.wallBetween(actor, along * SECONDS) then
		rig.flight -= along
	end
	local poise = if rig.hang > 0 then 1 - Clock.fade(LOOSENS) else 0
	rig:carry(rig.flight + vector.create(0, FALLS * SECONDS * Clock.step, 0), CARRIED, poise, rig.tilt)
end

local function float(actor, rig, point)
	local high = rig.root.y - (if point then point.y else rig.root.y)
	rig.aloft = rig.aloft - Clock.step
	if rig.aloft <= 0 or (rig.aloft < SETTLED and high < LOW) then
		land(actor, rig)
		return
	end
	Native.write(actor, PLACE + 4, "f32", rig.root.y - rig.foe.hips)
	Native.write(actor, SPEED_Y, "f32", 0)
	rig.foe:expose(actor)
end

local function crash(rig, point)
	if not point or rig.root.y - point.y > LOW then
		return
	end
	rig.spiked = nil
	Impact.quake(Balance.striker(), point, CRATER)
	Crowd.throw(point, BLAST, vector.zero, 1, BLOWN, 0)
	Crowd.jolt(point, BLAST, true)
end

local function pose(foe, actor)
	local id = idOf(actor)
	local model = foe:model(actor)
	local rig = rigs[id] or Rig.new(model, foe.flesh)
	rigs[id] = rig
	if not rig then
		return
	end
	rig.foe = foe
	if rig.down then
		local point, up = Ground.under(actor, foe.collision, rig.root)
		if point then
			rig:ground(point, up)
		end
		if rig.aloft then
			float(actor, rig, point)
		end
		if rig.aloft then
			glide(actor, rig)
		end
		if rig.spiked then
			crash(rig, point)
		end
		if rig.plunged then
			rig.foe:expose(actor)
			rig.plunged = if rig.plunged > 0 then rig.plunged - Clock.step else nil
		end
		if not foe:down(actor) then
			standUp(actor, rig)
		end
	end
	rig:step()
	rig.root = rig:joint(foe.root)
	if rig.down then
		followBody(actor, rig)
	end
	foe:arm(actor, model)
end

local function open(actor)
	local rig = rigs[idOf(actor)]
	if rig and rig.aloft and rig.swing ~= Balance.swings() then
		rig.foe:shield(actor, 0)
	end
end

local function brace(foe, actor)
	open(actor)
	before = { health = Native.read(actor, ACTOR.health, "i16"), point = foe:struckAt(actor) }
end

local function launch(actor, rig, way)
	for _, share in ipairs(ROOM) do
		if not Ground.wallBetween(actor, way * LAUNCHED * FLIGHT * share) then
			rig:launch(way * LAUNCHED * share + vector.create(0, LIFTED, 0))
			return
		end
	end
	rig:launch(vector.create(0, LIFTED, 0))
end

local function spike(actor, rig, way)
	rig.foe:act(actor, "thrown")
	land(actor, rig)
	rig:launch(way * SPIKED_AWAY - vector.create(0, SPIKED, 0))
	rig.spiked = true
end

local function chestOf(actor, rig)
	return Fields.point(actor, PLACE) + vector.create(0, rig.foe.chest, 0)
end

local function flinch(rig, point, push)
	rig:ease(FLINCH)
	rig:reel(point, push)
end

local function plunge(actor)
	local rig = rigs[idOf(actor)]
	rig.foe:act(actor, "thrown")
	land(actor, rig)
	rig:launch(vector.create(0, -SPIKED, 0))
	rig.plunged = PLUNGED
end

local function juggle(actor, rig, point, way)
	rig.foe:act(actor, "thrown")
	local lift = if rig.aloft then Balance.lift(rig.juggles) else 1
	if rig.aloft then
		rig.juggles += 1
		rig.flight = way * KNOCKED + vector.create(0, POPPED * lift, 0)
	else
		rig.juggles = 0
		rig.flight = way * TOSSED_AWAY + vector.create(0, TOSSED, 0)
	end
	rig.aloft, rig.hang = AFLOAT, HANG * lift
	local tilt = TILTS[(idOf(actor) + rig.juggles) % #TILTS + 1]
	rig.tilt = vector.create(way.z, 0, -way.x) * tilt.x + vector.create(0, tilt.y, 0) + way * tilt.z
	Crowd.float(idOf(actor), plunge)
	local swing = Player.swing()
	local chop = if vector.magnitude(swing) > 0 then vector.normalize(swing) else way
	rig:collapse(point, (chop + way * LIFT) * JOLT)
end

local function jolt(actor, away, thrown, lifted)
	local rig = rigs[idOf(actor)]
	if not rig or rig.down or vector.magnitude(away) == 0 then
		return
	end
	local way = vector.normalize(away)
	if lifted then
		juggle(actor, rig, chestOf(actor, rig), way)
		return
	end
	if thrown then
		rig.foe:act(actor, "thrown")
		launch(actor, rig, way)
		return
	end
	rig.foe:act(actor, "hurt")
	flinch(rig, chestOf(actor, rig), way * HEAVY)
end

local function wayOf(foe, actor)
	local toward = foe:hitFrom(actor) / HALF_TURN * math.pi
	return vector.create(-math.sin(toward), 0, -math.cos(toward))
end

local function hurt(foe, actor)
	local health = Native.read(actor, ACTOR.health, "i16")
	local rig = rigs[idOf(actor)]
	if not rig or not before.point or before.health <= health and not Balance.spared(idOf(actor)) then
		return
	end
	rig.swing, rig.plunged = Balance.swings(), nil
	local move, way = Reaction(), wayOf(foe, actor)
	local wants = move and move.enemies
	if move and move.rapid then
		foe:shield(actor, RAPID)
	end
	if wants == "spike" and rig.aloft then
		spike(actor, rig, way)
		return
	end
	if health > 0 and (wants == "toss" or rig.aloft) then
		juggle(actor, rig, before.point, way)
		return
	end
	if wants == "spike" then
		wants = "throw"
	end
	if wants == "throw" then
		foe:act(actor, "thrown")
	end
	if (wants == "throw" or wants == "shove") and foe:down(actor) then
		launch(actor, rig, way)
		return
	end
	local swing = Player.swing()
	if vector.magnitude(swing) > 0 then
		way = vector.normalize(way + vector.normalize(swing))
	end
	if foe:down(actor) then
		rig:collapse(before.point, (way + vector.create(0, LIFT, 0)) * HEAVY)
	else
		flinch(rig, before.point, way * LIGHT)
	end
end

local function shutdown()
	for id in pairs(rigs) do
		release(id)
	end
end

function M.of(where, given)
	local foe = Foe.new(where, given)
	local function setup(id)
		local function on(name, when, act)
			Mixin.register(foe[name], when, function(ctx)
				act(foe, ctx.self)
			end, 0, id)
		end
		Crowd.onJolt(foe.kind, jolt)
		on("poses", "after", pose)
		on("hurts", "before", brace)
		on("hurts", "after", hurt)
		Mixin.register(foe.leaves, "before", function()
			release(idOf(Mixin.arg(0, "ptr")))
		end, 0, id)
	end
	return { setup = setup, shutdown = shutdown }
end

return M
