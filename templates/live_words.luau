--!nocheck
local Json = require("Petrichor.Json")
local Mixin = require("Augment.Mixin")
local Actors = require("Courage.Actors")
local ActorList = require("stagekit_actor_list")
local Memory = require("stagekit_memory")
local actorClasses = require("stagekit_actor_classes")

local AXES = { angleX = 1, angleZ = 3 }
local settings = Json.decode(@settings@)

local M = {}

function M.write(actor, angle)
	local fields = settings.live[settings.actors[ActorList.nameOf(actor)]]
	for word, field in pairs(fields or {}) do
		local class = actorClasses[Actors.proc_name(Actors.proc_of(actor))][1]
		Mixin.write(actor, Memory.offsetIn(class, field), "i16", angle[AXES[word]])
	end
end

return M
