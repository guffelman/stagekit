--!nocheck
local FrameTimer = require("Courage.FrameTimer")
local GameEvents = require("Courage.GameEvents")
local Popup = require("stagekit_popup")

local PART = "lifeBar"

local M = {}
local bar, owner = nil, nil

function M.start(id)
	owner = owner or id
	FrameTimer.every(1, function()
		if owner == id then
			Popup.put(id, PART, if GameEvents.running() then nil else bar)
		end
	end)
end

function M.show(title, share, strain)
	bar = { title = title, share = math.clamp(share, 0, 1), strain = math.clamp(strain or 0, 0, 1) }
end

function M.hide()
	bar = nil
end

function M.stop(id)
	if owner == id then
		Popup.put(id, PART, nil)
		owner = nil
	end
end

return M
