local Movement = require("stagekit_movement")

local ready, airborne, press, tap = Movement.ready, Movement.airborne, Movement.press, Movement.tap

local System = {}

System.properties = {
	jump = true,
	dash = true,
	flight = false,
	weight = true,
	body = true,
}

function System:begin(id)
	local order, moves = {}, {}
	local function add(name, move)
		table.insert(order, name)
		moves[name] = move
	end
	if self.flight then
		add("fly", Movement.fly({ when = { airborne, press.A } }))
	elseif self.dash then
		add("dash", Movement.glide({ when = { airborne, press.A } }))
	end
	if self.jump then
		add("jump", Movement.leap({ when = { ready, tap.A } }))
	end
	Movement.play(id, {
		sets = { Movement.set({ name = "Movement", order = order, moves = moves }) },
		body = self.body,
		clearance = self.body,
		weight = self.weight,
	})
end

function System:finish()
	Movement.stop()
end

return System
