local Balance = require("stagekit_moves.balance")
local Charge = require("stagekit_moves.plays.charge")
local Clock = require("stagekit_moves.clock")
local Cut = require("stagekit_moves.plays.cut")
local Dive = require("stagekit_moves.plays.dive")
local Fields = require("stagekit_moves.fields")
local Impact = require("stagekit_moves.impact")
local Late = require("stagekit_moves.late")
local Link = require("stagekit_moves.link")
local Mixin = require("Augment.Mixin")
local Model = require("Courage.Model")
local Native = require("Augment.Native")
local Particles = require("stagekit_moves.particles")
local Screen = require("stagekit_moves.screen")
local Slash = require("stagekit_moves.plays.slash")
local Sounds = require("stagekit_moves.sounds")
local Storm = require("stagekit_moves.plays.storm")
local Turns = require("stagekit_moves.turns")

local STEP, DRAW, PLAIN_TRAIL = "_ZN9daAlink_c7executeEv", "_ZN9daAlink_c4drawEv", "_ZN14daAlink_blur_c4drawEv"
local SWORD = Fields.of("daAlink_c").mSwordModel
local ARCHIVE = { twilight = "Twilight" }
local RIBS, SHARDS, FLAMES, PULSES = 32, 12, 16, 3
local SHELL = 2
local FIRST_FLAME = SHELL + 1
local FIRST_PULSE = FIRST_FLAME + FLAMES
local FIRST_RIB = FIRST_PULSE + PULSES
local FIRST_SHARD = FIRST_RIB + RIBS
local LONG, SPARE, GROWS, FADES = 7, 2, 0.2, 0.09
local SQUARES, EVERY, SQUARE_SIZE = 0x9F4, 3, 0.35
local TIP, ALONG = vector.create(110, 0, 0), vector.create(1, 0, 0)
local ALWAYS, WOUND_FOR, FLARE_ENDS = 1000, 14, 0.8
local FAR, SPINS, SCATTER, GRAVITY = 75, 5, 9, 0.9
local QUAKE_AHEAD, SWINGS, SURGE = 115, 0.75, 0.7
local GOLDEN, DRIFT, BILLOW = 2.4, 26, 0.05

local M = {}
local model, asked = nil, nil
local path, size, tick, live, gathered, flare = {}, 0, 0, 0, 0, 0
local swung, readied = false, false
local last, hitSeen, quaked, swell, loose = nil, false, false, 1, nil
local whirled, resting = false, 0
local RAISES = 6
local moved = vector.create(0, 0, 1)

local function load(name)
	if asked ~= name then
		asked, model = name, nil
	end
	if not model and Model.arc_request(ARCHIVE[name]) then
		model = Model.from_res(ARCHIVE[name], "model.bmd")
	end
end

local function striking(link)
	local move = Storm.active() or Dive.falling() or Charge.active() or Cut.current(link) or Slash.current(link)
	if not (move and move.blade) then
		return nil, false, 0
	end
	if not move.strike then
		return move, true, 1
	end
	local frame = Link.frame(link)
	return if frame <= move.strike[2] + 6 then move else nil, frame <= move.strike[2] + 2, frame / move.strike[1]
end

local function wanted(link)
	local move, cutting, share = striking(link)
	if move then
		return move, cutting, share, false
	end
	local ready, wound = Cut.winding(link, ALWAYS)
	if ready and ready.blade and wound > 2 then
		return ready, false, wound / WOUND_FOR, true
	end
	return nil, false, 0, false
end

local function remember(link)
	local before = path[1]
	table.insert(path, 1, Turns.read(Model.base_mtx(Fields.pointer(link, SWORD))))
	for old = #path, math.ceil(LONG / Clock.step) + SPARE + 1, -1 do
		path[old] = nil
	end
	if before then
		local way = Turns.undo(path[1], Turns.point(before, TIP) - Turns.point(path[1], TIP))
		way = vector.create(0, way.y, way.z)
		local pace = vector.magnitude(way) / Clock.step
		moved += (if pace > 6 then vector.normalize(way) else vector.normalize(Turns.undo(path[1], vector.create(0.01, 1, 0.01)))) * 0.45 * Clock.step
		moved = vector.normalize(moved + vector.create(0, 0, 0.001))
	end
end

local function at(age)
	age /= Clock.step
	local first = math.min(math.floor(age), #path - 1)
	local from, to = path[first + 1], path[first + 2]
	return if to then Turns.between(from, to, math.min(age - first, 1)) else from
end

local function put(joint, turn, scale)
	Turns.write(Model.joint_mtx(model, joint), turn, vector.one * math.max(scale, 0.001))
end

local function homeOf(shard)
	local side = shard * GOLDEN
	local out = vector.create(0, math.sin(side) * 0.35, math.cos(side))
	return vector.create(28 + shard / (SHARDS - 1) * 82, 0, 0) + out * 5, out
end

local function shardAt(shard)
	local home, out = homeOf(shard)
	local share = math.clamp(gathered * 1.6 - shard / SHARDS * 0.6, 0, 1)
	local away = (1 - share) ^ 2
	local spin = Turns.spun(vector.normalize(out + ALONG), away * SPINS, home + (out * FAR - ALONG * 30) * away)
	return Turns.join(path[1], spin), if share > 0 then 0.35 + 0.65 * share else 0
end

local function scatter()
	loose = {}
	for shard = 0, SHARDS - 1 do
		local turn = shardAt(shard)
		local _, out = homeOf(shard)
		local way = Turns.point({ v = path[1].v, w = path[1].w, place = vector.zero }, out * SCATTER - moved * SCATTER)
		loose[shard] = { turn = turn, way = way + vector.create(0, 5, 0), axis = vector.normalize(out + ALONG) }
	end
end

local function fly()
	for _, one in loose do
		one.way -= vector.create(0, GRAVITY * Clock.step, 0)
		local spun = Turns.join({ v = one.turn.v, w = one.turn.w, place = vector.zero }, Turns.spun(one.axis, 0.5 * Clock.step, vector.zero))
		one.turn = { v = spun.v, w = spun.w, place = one.turn.place + one.way * Clock.step }
	end
end

local function poseRibs()
	local reach = vector.create(swell, 1, 1)
	for rib = 0, RIBS - 1 do
		local matrix = Model.joint_mtx(model, FIRST_RIB + rib)
		Turns.write(matrix, at(rib / (RIBS - 1) * live), if live > 0.1 then reach else vector.one * 0.001)
	end
end

local function poseShards()
	for shard = 0, SHARDS - 1 do
		if loose then
			put(FIRST_SHARD + shard, loose[shard].turn, size)
		else
			local turn, scale = shardAt(shard)
			put(FIRST_SHARD + shard, turn, scale)
		end
	end
end

local function posePuffs()
	for puff = 0, FLAMES - 1 do
		local share = (tick * BILLOW + puff * GOLDEN) % 1
		local side = puff * GOLDEN * 2
		local out = vector.create(0, math.sin(side) * 0.6, math.cos(side)) * 0.5 - moved * 0.7
		local home = vector.create(20 + puff / (FLAMES - 1) * 96, 0, 0) + out * DRIFT * share
		local own = Turns.spun(vector.normalize(out + ALONG), side + tick * 0.06, home)
		local scale = math.sin(share * math.pi) * (0.55 + 0.75 * share) * size * math.min(gathered, 1)
		put(FIRST_FLAME + puff, Turns.join(at(share * live), own), scale * (1 + flare * 0.6) * swell)
	end
end

local function posePulses()
	for pulse = 0, PULSES - 1 do
		local share = (tick * 0.055 + pulse / PULSES) % 1
		local own = { v = vector.zero, w = 1, place = vector.create(22 + share * 96, 0, 0) }
		put(FIRST_PULSE + pulse, Turns.join(path[1], own), size * math.sin(share * math.pi) * (1 + flare))
	end
end

local function pose()
	local thick = math.max(size * math.min(gathered, 1) * (1 + 0.07 * math.sin(tick * 1.1) + flare * 0.5), 0.001)
	for joint = 0, SHELL - 1 do
		put(joint, path[1], 1)
	end
	Turns.write(Model.base_mtx(model), path[1], vector.one)
	Turns.write(Model.joint_mtx(model, SHELL), path[1], vector.create(1, thick, thick))
	poseRibs()
	poseShards()
	posePuffs()
	posePulses()
	Model.recalc(model)
end

local function strike(link, move, cutting, share)
	if move ~= last then
		last, hitSeen, quaked, swung = move, Balance.hit(move), false, false
	end
	if not move then
		return
	end
	if share >= SWINGS and cutting and not swung then
		swung, flare = true, SURGE
		Sounds.play(move.blade, "swing")
	end
	local hit = Balance.hit(move)
	if hit and not hitSeen and Balance.at then
		flare = 1
		Impact.hit(link, move.blade, Balance.at, move.swell ~= nil)
	end
	hitSeen = hit
	if move.quake and not quaked and Cut.current(link) == move and Link.frame(link) >= move.quake then
		quaked = true
		Impact.quake(link, Link.place(link) + Link.ahead(link) * QUAKE_AHEAD, 0.6)
	end
end

local function step(ctx)
	local link = ctx.self
	local move, cutting, share, winding = wanted(link)
	tick += Clock.step
	local whirling = Storm.active() ~= nil
	if whirled and not whirling then
		resting = RAISES
	end
	whirled, resting = whirling, math.max(resting - Clock.step, 0)
	if resting > 0 then
		path, live = {}, 0
	end
	remember(link)
	Impact.charged = cutting
	strike(link, move, cutting, share)
	flare *= Clock.fade(FLARE_ENDS)
	if winding and not readied then
		Sounds.play(move.blade, "gather")
	end
	readied = move ~= nil
	Screen.step(if winding then math.min(share, 1) else 0)
	if move then
		load(move.blade)
		loose = nil
		swell = move.swell or 1
		size = math.min(size + GROWS * Clock.step, 1)
		gathered = math.max(gathered, math.min(share, 1))
	elseif size > 0 then
		if not loose then
			scatter()
		end
		fly()
		size = math.max(size - FADES * Clock.step, 0)
	else
		gathered, loose = 0, nil
	end
	live = math.clamp(live + (if cutting then 1 else -0.6) * Clock.step, 0, LONG)
	if model and size > 0 then
		pose()
		if move and tick % EVERY < Clock.step then
			Particles.play(SQUARES, Turns.point(path[1], TIP), SQUARE_SIZE * swell)
		end
	end
end

local function draw(ctx)
	if model and size > 0 then
		Late.draw(ctx.self, model)
	end
end

local function hidePlain(ctx)
	if model and size > 0 then
		ctx.cancelled = true
	end
end

function M.reset()
	Screen.reset()
	path, size, live, gathered, flare, loose, last = {}, 0, 0, 0, 0, nil, nil
end

function M.setup(id)
	Late.setup(id)
	Sounds.setup()
	Screen.setup(id)
	Impact.setup(id)
	Mixin.register(STEP, "after", step, 0, id)
	Mixin.register(DRAW, "after", draw, 0, id)
	Mixin.register(PLAIN_TRAIL, "before", hidePlain, 0, id)
end

return M
