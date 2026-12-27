--!nocheck
local FrameTimer = require("Courage.FrameTimer")
local GameEvents = require("Courage.GameEvents")
local UI = require("Courage.UI")

local M = {}
local bar, shown, isCovered = nil, nil, false

local function put(wanted)
	if wanted == shown then
		return
	end
	local state = UI.getState()
	state.lifeBar = wanted
	UI.setState(state)
	if wanted and not shown then
		UI.showPopup()
	elseif not wanted then
		UI.hidePopup()
	end
	shown = wanted
end

local function watch()
	put(if isCovered or GameEvents.running() then nil else bar)
end

function M.start()
	FrameTimer.every(1, watch)
end

function M.show(title, share, strain)
	bar = { title = title, share = math.clamp(share, 0, 1), strain = math.clamp(strain or 0, 0, 1) }
end

function M.hide()
	bar = nil
end

function M.cover(isOn)
	isCovered = isOn
end

function M.stop()
	put(nil)
end

return M
