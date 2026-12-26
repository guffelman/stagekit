--!nocheck
local ActorClass = require("Courage.ActorClass")
local Actors = require("Courage.Actors")
local Hook = require("Augment.Hook")
local Mixin = require("Augment.Mixin")
local Player = require("Courage.Player")
local Memory = require("stagekit_memory")

local STAGE_NAME = "_Z14dStage_getNamesa"
local NEXT, PREVIOUS, DATA = 16, 0, 24
local MOST = 2000

local ACTOR_TAG = Memory.offsetIn("fopAc_ac_c", "actor_tag")
local names = {}

local M = {}

function M.nameOf(actor)
	local process, argument = Actors.proc_of(actor), Hook.View("fopAc_ac_c", actor).argument
	local key = process * 256 + argument
	if names[key] == nil then
		local found = Mixin.call(STAGE_NAME, { "i16", "i8" }, { process, argument })
		names[key] = Hook.readCString(found, 8) or Actors.proc_name(process) or ""
	end
	return names[key]
end

function M.need(id)
	local actor = ActorClass.find_any(id)
	if actor == nil then
		error("the actor is gone", 0)
	end
	return actor
end

function M.each(visit)
	local link = Player.actor()
	local left = link and MOST or 0
	for _, way in ipairs({ PREVIOUS, NEXT }) do
		local node = link and Memory.follow(link, ACTOR_TAG + way)
		while node and left > 0 do
			visit(Mixin.read(node, DATA, "ptr"))
			node = Memory.follow(node, way)
			left -= 1
		end
	end
end

return M
