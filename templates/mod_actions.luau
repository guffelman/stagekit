--!nocheck
local Memory = require("stagekit_memory")
local Player = require("Courage.Player")
local World = require("Courage.World")

local FIRST_PLACE, FIRST_ROOM = 0, 0

local actions = {
	give_item = Memory.giveItem,
	give_rupees = function(count)
		Player.set_rupees(math.max(Player.get_rupees() + count, 0))
	end,
	heal = function(count)
		Player.set_hearts(math.max(Player.get_hearts() + count, 0))
	end,
	flag_on = function(flag)
		Memory.setEvent(flag, true)
	end,
	flag_off = function(flag)
		Memory.setEvent(flag, false)
	end,
	play_scene = Memory.playScene,
	go = function(stage)
		World.warp(stage, FIRST_PLACE, FIRST_ROOM)
	end,
}

return function(tellScripts, playSound, startMission)
	return function(name, value)
		if name == "tell" then
			tellScripts("pressed", value)
		elseif name == "start_mission" then
			startMission(value)
		elseif name == "play_sound" then
			playSound(value)
		else
			actions[name](value)
		end
	end
end
