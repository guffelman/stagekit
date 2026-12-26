--!nocheck
local Mixin = require("Augment.Mixin")

local LOAD_ARCHIVE = "_Z15dComIfG_resLoadP30request_of_phase_process_classPKcP7JKRHeap"
local LONGEST_NAME = 16
local PLAYER_ARCHIVES = { @archives@ }

return function(id)
	Mixin.register(LOAD_ARCHIVE, "before", function()
		if PLAYER_ARCHIVES[Mixin.read_str(Mixin.arg(1, "ptr"), 0, LONGEST_NAME)] then
			Mixin.set_arg(2, "u64", 0)
		end
	end, 0, id)
end
