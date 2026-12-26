--!nocheck
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")

local PLAY = "_ZN7Z2SeMgr17setMultiTriggerSEEjP3Veca"
local PLAY_KINDS, NOTHING, NO_ECHO = { "ptr", "u32", "u64", "i8" }, 0, 0
local PLACE = Mixin.cstr("sound place")

local manager = nil
local numberOf = tonumber

return {
	setup = function(owner)
		Mixin.register("Z2SeMgr_processSeFramework", "before", function(ctx)
			manager = ctx.self
		end, 0, owner)
	end,
	setNames = function(find)
		numberOf = find
	end,
	play = function(sound, place)
		if manager == nil then
			return
		end
		local address = NOTHING
		if place then
			Memory.writePoint(PLACE, 0, Memory.array(place))
			address = Memory.addressOf(PLACE)
		end
		Mixin.call(PLAY, PLAY_KINDS, { manager, numberOf(sound), address, NO_ECHO })
	end,
}
