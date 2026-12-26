local Combat = require("stagekit_combat")

local System = {}

System.properties = {
	set = "sword",
	toughness = 1,
	danger = 1,
	stamina = false,
	weight = true,
	body = true,
}

function System:begin(id)
	Combat.play(id, {
		sets = { require("stagekit_combat.sets." .. self.set) },
		enemies = { require("stagekit_combat.enemies.bokoblin") },
		rules = { toughness = self.toughness, danger = self.danger, stamina = self.stamina },
		body = self.body,
		clearance = self.body,
		weight = self.weight,
	})
end

function System:finish()
	Combat.stop()
end

return System
