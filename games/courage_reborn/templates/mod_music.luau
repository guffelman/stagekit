--!nocheck
local Json = require("Petrichor.Json")
local Mixin = require("Augment.Mixin")
local Storage = require("Petrichor.Storage")

local SET_SOUNDS = "mDoAud_setSceneName"
local STAGE, ROOM, LAYER = 0, 1, 2
local LONGEST_NAME = 16

local places = Json.decode(Storage.asset("music.json"))

return {
	start = function(owner)
		Mixin.register(SET_SOUNDS, "before", function()
			local place = places[Mixin.read_str(Mixin.arg(STAGE, "ptr"), 0, LONGEST_NAME)]
			if place then
				local stage, room = string.match(place, "([%w_]+)/(%d+)")
				Mixin.set_arg(STAGE, "ptr", Mixin.cstr(stage))
				Mixin.set_arg(ROOM, "i32", tonumber(room))
				Mixin.set_arg(LAYER, "i32", 0)
			end
		end, 0, owner)
	end,
}
