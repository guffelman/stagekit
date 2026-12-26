local Ask = require("stagekit_movement.ask")
local Clock = require("stagekit_movement.clock")
local Crowd = require("stagekit_combat.crowd")
local Fields = require("stagekit_movement.fields")
local Input = require("Courage.Input")
local Link = require("stagekit_movement.link")
local Mixin = require("Augment.Mixin")

local BLOCK = "_ZN9daAlink_c17procGuardSlipInitEiP12dCcD_GObjInf"

local ATTACKER = Fields.of("dCcD_GObjInf").mGObjTg + Fields.of("dCcD_GObjTg").mAc

local M = {}
local opening, guarding = 0, false

local function turnAside(link, move)
	opening = move.open
	Ask.pay(move)
	Link.voice(link, Link.SHOUT)
	Crowd.throw(Link.place(link), move.reach, vector.zero, 1, move.nudge, 0)
	local attacker = Fields.pointer(Mixin.arg(1, "ptr"), ATTACKER)
	if attacker then
		Crowd.stagger(Link.place(link), attacker, move.push)
	end
end

local function block(ctx)
	if opening == 0 then
		local move = Ask.game("blocked")
		if not move then
			return
		end
		turnAside(ctx.self, move)
	end
	ctx.cancelled = true
	ctx.ret = 0
end

function M.watch(_, now)
	local raised = bit32.btest(Input.pad_hold(), Input.BUTTON.L)
	now.shield = if raised and not guarding then 0 else (now.shield or math.huge) + Clock.step
	guarding = raised
	opening = math.max(opening - Clock.step, 0)
	now.parried = opening > 0
end

function M.chosen(_, move)
	if move.kind == "cut" then
		opening = 0
	end
end

function M.reset()
	opening = 0
end

function M.setup(id)
	Mixin.register(BLOCK, "before", block, 0, id)
end

return M
