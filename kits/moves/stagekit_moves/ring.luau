local Clock = require("stagekit_moves.clock")
local Eye = require("stagekit_moves.eye")
local Fields = require("stagekit_moves.fields")
local Glow = require("stagekit_moves.glow")
local Ground = require("stagekit_moves.ground")
local Impact = require("stagekit_moves.impact")
local Late = require("stagekit_moves.late")
local Link = require("stagekit_moves.link")
local Mixin = require("Augment.Mixin")
local Model = require("Courage.Model")
local Particles = require("stagekit_moves.particles")
local Screen = require("stagekit_moves.screen")
local Sounds = require("stagekit_moves.sounds")
local Turns = require("stagekit_moves.turns")

local STEP, DRAW = "_ZN9daAlink_c7executeEv", "_ZN9daAlink_c4drawEv"
local PROBE = Fields.of("daAlink_c").mLinkGndChk
local ARCHIVE = "TwStorm"
local SPOKES, CUBES, PUFFS, WAVES = 16, 24, 12, 32
local ORBS, STRANDS = 24, 4
local BEAM = 2
local MIDDLE = BEAM + 1
local CUBE = MIDDLE + 1
local INNER = CUBE + CUBES
local ORB = INNER + SPOKES
local PUFF = ORB + ORBS
local RIM = PUFF + PUFFS
local STRAND = RIM + SPOKES
local WAVE = STRAND + STRANDS
local FULL, OPENS, SPIN, STEEP, SAMPLED = 270, 0.14, 0.075, 90, 4
local GOLDEN, SOARS, CLIMBS = 2.4, 330, 0.03
local BEAM_HIGH, BEAM_WIDE = 500, 0.32
local BURST_FOR, BLOWN, SHUTS = 30, 620, 6
local SWELLS, ORB_HIGH, TWISTS = 4.2, 60, 0.22
local FLUNG, THROWN, WEIGHT = 15, 26, 2.3
local SQUARES = 0x9F4
local UP = vector.create(0, 1, 0)
local NOTHING = vector.one * 0.001

local M = {}
local model, place, blade = nil, nil, nil
local open, tick, burst, height = 0, 0, nil, 0
local floors, next = {}, 0

local function load()
	if not model and Model.arc_request(ARCHIVE) then
		model = Model.from_res(ARCHIVE, "model.bmd")
	end
	return model
end

local function spokeAt(spoke, away)
	local turn = spoke / SPOKES * 2 * math.pi
	return vector.create(math.cos(turn) * away, 0, math.sin(turn) * away)
end

local function sample(link, spoke)
	local at = place + spokeAt(spoke, FULL)
	local floor = Ground.height(link, PROBE, at)
	floors[spoke] = if floor and math.abs(floor - place.y) < STEEP then floor else place.y
end

local function survey(link)
	for _ = 1, SAMPLED do
		next = (next + 1) % SPOKES
		sample(link, next)
	end
end

local function floorAt(turn, away)
	local at = turn / (2 * math.pi) * SPOKES % SPOKES
	local first = math.floor(at)
	local rim = floors[first] + (floors[(first + 1) % SPOKES] - floors[first]) * (at - first)
	return place.y + (rim - place.y) * away / FULL
end

local function spot(turn, away)
	return vector.create(place.x + math.cos(turn) * away, floorAt(turn, away), place.z + math.sin(turn) * away)
end

local function put(joint, turn, scale)
	Turns.write(Model.joint_mtx(model, joint), turn, scale)
end

local function flat(at)
	return Turns.spun(UP, 0, at)
end

local function poseDisc(reach)
	local spin = tick * SPIN
	local size = if reach > 1 then vector.one else NOTHING
	put(MIDDLE, flat(place), size)
	for spoke = 0, SPOKES - 1 do
		local turn = spin + spoke / SPOKES * 2 * math.pi
		put(INNER + spoke, flat(spot(turn, reach / 2)), size)
		put(RIM + spoke, flat(spot(turn, reach)), size)
	end
end

local function poseWave(share)
	for spoke = 0, WAVES - 1 do
		local turn = spoke / WAVES * 2 * math.pi
		if share then
			local away = 40 + (BLOWN - 40) * (1 - (1 - share) ^ 3)
			local left = 1 - share
			put(WAVE + spoke, Turns.spun(UP, -turn, spot(turn, away)), vector.create(left, math.max(1.9 * left * left, 0.001), 1))
		else
			put(WAVE + spoke, flat(place), NOTHING)
		end
	end
end

local function poseBeam(share)
	local wide, high = BEAM_WIDE * open * (1 + 0.18 * math.sin(tick * 0.9)), height / BEAM_HIGH
	if share then
		wide, high = 3.2 * math.min(share * 9, 1) * (1 - share) ^ 2, 1.25
	end
	local size = vector.create(math.max(wide, 0.001), math.max(high, 0.001), math.max(wide, 0.001))
	put(BEAM, Turns.spun(UP, Eye.away, place), size)
	for strand = 0, STRANDS - 1 do
		put(STRAND + strand, Turns.spun(UP, tick * TWISTS * (1 + strand * 0.3), place), size)
	end
end

local function poseOrb(share)
	local shown = if share then math.floor(share * ORBS) else -1
	local facing = Turns.spun(UP, Eye.away, place + UP * ORB_HIGH)
	for frame = 0, ORBS - 1 do
		local size = if frame == shown then 0.6 + SWELLS * (1 - (1 - share) ^ 3) else 0.001
		put(ORB + frame, facing, vector.one * size)
	end
end

local function rising(cube)
	local share = (tick * CLIMBS * (0.7 + cube % 5 * 0.15) + cube * 0.381) % 1
	local turn = cube * GOLDEN + tick * SPIN * 1.6
	local at = spot(turn, FULL * open * (0.95 - 0.5 * share))
	return at + UP * share * SOARS, math.sin(share * math.pi) * open
end

local function flung(cube, age)
	local turn = cube * GOLDEN
	local out = FLUNG * (0.7 + cube % 4 * 0.3)
	local up = THROWN * (0.6 + cube % 3 * 0.35)
	local fall = age * up - WEIGHT * age * age / 2
	local at = place + vector.create(math.cos(turn) * (60 + out * age), 30 + fall, math.sin(turn) * (60 + out * age))
	return at, 1.9 * (1 - age / BURST_FOR)
end

local function poseCubes()
	for cube = 0, CUBES - 1 do
		local at, size
		if burst then
			at, size = flung(cube, burst)
		else
			at, size = rising(cube)
		end
		local axis = vector.normalize(vector.create(math.sin(cube), 1, math.cos(cube)))
		put(CUBE + cube, Turns.spun(axis, tick * 0.22 + cube, at), vector.one * math.max(size, 0.001))
	end
end

local function posePuffs(share)
	for puff = 0, PUFFS - 1 do
		local turn = puff / PUFFS * 2 * math.pi + tick * SPIN * 1.3
		local away, high = FULL * open * 0.92, 24
		local size = open * (0.75 + 0.2 * math.sin(tick * 0.2 + puff * GOLDEN))
		if share then
			size *= math.max(1 - share * 5, 0)
		end
		put(PUFF + puff, Turns.spun(UP, turn * 2, spot(turn, away) + UP * high), vector.one * math.max(size, 0.001))
	end
end

local function pose()
	local share = burst and burst / BURST_FOR
	Turns.write(Model.base_mtx(model), flat(place), vector.one)
	for joint = 0, BEAM - 1 do
		put(joint, flat(place), vector.one)
	end
	poseDisc(FULL * (if burst then math.max(1 - burst / SHUTS, 0) else open))
	poseWave(share)
	poseBeam(share)
	poseOrb(share)
	poseCubes()
	posePuffs(share)
	Model.recalc(model)
end

function M.open(link, at, with)
	local floor = Ground.height(link, PROBE, at)
	if not floor then
		return
	end
	place, blade = vector.create(at.x, floor, at.z), with
	open, burst, tick, height = 0, nil, 0, 0
	for spoke = 0, SPOKES - 1 do
		sample(link, spoke)
	end
	Sounds.play(blade, "gather")
end

function M.floor()
	return place and place.y
end

function M.close()
	if not burst then
		place = nil
	end
end

function M.burst(link)
	burst, Impact.blast = 0, true
	Impact.shake(false)
	Screen.flash(link, 1)
	Sounds.play(blade, "burst")
	for at = 0, 7 do
		Particles.play(SQUARES, place + spokeAt(at * 2, 130) + UP * (50 + at % 3 * 40), 1.6)
	end
end

local function step(ctx)
	if not place then
		return
	end
	tick += Clock.step
	open += (1 - open) * Clock.ease(OPENS)
	height = Link.place(ctx.self).y + 120 - place.y
	survey(ctx.self)
	if burst then
		burst += Clock.step
		if burst >= BURST_FOR then
			place, burst, Impact.blast = nil, nil, false
			return
		end
	end
	if load() then
		pose()
	end
end

local function draw(ctx)
	if model and place then
		Late.draw(ctx.self, model)
	end
end

function M.reset()
	place, burst, Impact.blast = nil, nil, false
end

function M.setup(id)
	Glow.setup()
	Mixin.register(STEP, "after", step, 0, id)
	Mixin.register(DRAW, "after", draw, 0, id)
end

return M
