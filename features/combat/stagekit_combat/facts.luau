local Actions = require("stagekit_movement.actions")
local Crowd = require("stagekit_combat.crowd")
local Link = require("stagekit_movement.link")
local Slash = require("stagekit_combat.plays.slash")
local Spin = require("stagekit_combat.plays.spin")

local M = {}

function M.watch(link, now)
	now.cuttingAir = Link.action(link) == Actions.AIR_CUT
	now.juggling = Crowd.aloft(Link.place(link)) ~= nil
	now.lofted, now.airCombo = Spin.lofted(), Slash.asks()
	now.clicking, now.finishing = Slash.clicking(), Slash.finishing()
end

return M
