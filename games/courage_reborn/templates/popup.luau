--!nocheck
local UI = require("Courage.UI")

local M = {}
local shownBy = {}

function M.put(id, name, part)
	local parts = shownBy[id] or {}
	if parts[name] == part then
		return
	end
	local wasShown = next(parts) ~= nil
	shownBy[id] = parts
	parts[name] = part
	local state = UI.getState()
	state[name] = part
	UI.setState(state)
	local isShown = next(parts) ~= nil
	if isShown and not wasShown then
		UI.showPopup()
	elseif wasShown and not isShown then
		UI.hidePopup()
	end
end

return M
