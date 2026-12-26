local Ask = require("stagekit_movement.ask")
local Charge = require("stagekit_combat.plays.charge")
local Cut = require("stagekit_combat.plays.cut")
local Dive = require("stagekit_combat.plays.dive")
local Slash = require("stagekit_combat.plays.slash")
local Spin = require("stagekit_combat.plays.spin")

return function()
	local link = Ask.now.link
	return Dive.falling() or Dive.landing() or Spin.active() or Slash.current(link) or Cut.current(link) or Charge.active()
end
