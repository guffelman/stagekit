local Ask = require("stagekit_moves.ask")
local Clock = require("stagekit_moves.clock")
local Crowd = require("stagekit_moves.crowd")
local Fields = require("stagekit_moves.fields")
local Link = require("stagekit_moves.link")
local Mixin = require("Augment.Mixin")

local BLOCK = "_ZN9daAlink_c17procGuardSlipInitEiP12dCcD_GObjInf"

local ATTACKER = Fields.of("dCcD_GObjInf").mGObjTg + Fields.of("dCcD_GObjTg").mAc

local M = { parry = {} }
local opening = 0

local function turnAside(link, move)
	opening = move.open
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

function M.look()
	opening = math.max(opening - Clock.step, 0)
	return opening > 0
end

function M.close()
	opening = 0
end

M.reset = M.close

function M.setup(id)
	Mixin.register(BLOCK, "before", block, 0, id)
end

return M
