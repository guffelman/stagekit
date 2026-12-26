local Balance = require("stagekit_combat.balance")
local Charge = require("stagekit_combat.plays.charge")
local Cut = require("stagekit_combat.plays.cut")
local Dive = require("stagekit_combat.plays.dive")
local Effects = require("stagekit_combat.effects")
local Impact = require("stagekit_combat.impact")
local Late = require("stagekit_combat.late")
local Link = require("stagekit_movement.link")
local Mixin = require("Augment.Mixin")
local Screen = require("stagekit_combat.screen")
local Slash = require("stagekit_combat.plays.slash")
local Storm = require("stagekit_combat.plays.storm")

local STEP = "_ZN9daAlink_c7executeEv"
local ALWAYS, WOUND_FOR, WOUND_FROM = 1000, 14, 2
local FOLLOWS, CUTS, SWINGS = 6, 2, 0.75
local QUAKE_AHEAD, QUAKE_SIZE = 115, 0.6

local M = {}
local last, hitSeen, quaked, swung, readied = nil, false, false, false, false

local function striking(link)
	local move = Storm.active() or Dive.falling() or Charge.active() or Cut.current(link) or Slash.current(link)
	if not move then
		return nil, false, 0
	end
	if not move.strike then
		return move, true, 1
	end
	local frame = Link.frame(link)
	return if frame <= move.strike[2] + FOLLOWS then move else nil, frame <= move.strike[2] + CUTS, frame / move.strike[1]
end

local function idle(whirling)
	return { cutting = false, share = 0, winding = false, whirling = whirling }
end

local function stageOf(link)
	local whirling = Storm.active() ~= nil
	local move, cutting, share = striking(link)
	if move then
		return { move = move, cutting = cutting, share = share, winding = false, whirling = whirling }
	end
	local ready, wound = Cut.winding(link, ALWAYS)
	if ready and wound > WOUND_FROM then
		return { move = ready, cutting = false, share = wound / WOUND_FOR, winding = true, whirling = false }
	end
	return idle(whirling)
end

local function strike(link, stage)
	local move = stage.move
	if move ~= last then
		last, hitSeen, quaked, swung = move, Balance.hit(move), false, false
	end
	if not move then
		return
	end
	if stage.share >= SWINGS and stage.cutting and not swung then
		swung = true
		Effects.call(move, "swing", link, move)
	end
	local hit = Balance.hit(move)
	if hit and not hitSeen and Balance.at then
		Effects.call(move, "hit", link, move, Balance.at)
	end
	hitSeen = hit
	if move.quake and not quaked and Cut.current(link) == move and Link.frame(link) >= move.quake then
		quaked = true
		Impact.quake(link, Link.place(link) + Link.ahead(link) * QUAKE_AHEAD, QUAKE_SIZE)
	end
end

local function step(ctx)
	local link = ctx.self
	local stage = stageOf(link)
	local effect = Effects.of(stage.move)
	Impact.charged = stage.cutting and effect ~= nil
	Impact.blast = Impact.blast and Effects.showing()
	if effect then
		Impact.paint = stage.move.blade
	end
	strike(link, stage)
	if stage.winding and not readied then
		Effects.call(stage.move, "ready", link, stage.move)
	end
	readied = effect ~= nil
	Screen.step(if stage.winding and effect and effect.dusk then math.min(stage.share, 1) else 0, effect and effect.dusk)
	local others = idle(stage.whirling)
	for _, one in Effects.known do
		if one.step then
			one.step(link, if one == effect then stage else others)
		end
	end
end

function M.reset()
	Screen.reset()
	last = nil
end

function M.setup(id)
	Late.setup(id)
	Screen.setup(id)
	Impact.setup(id)
	Mixin.register(STEP, "after", step, 0, id)
end

return M
