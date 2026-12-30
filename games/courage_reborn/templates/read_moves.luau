local script = require("inspected/script")

local function numberOr(value, other)
	return if type(value) == "number" then value else other
end

local function numbersOf(move)
	local out = { power = 1 }
	for name, value in pairs(move) do
		if type(value) == "number" and name ~= "from" and name ~= "to" then
			out[name] = value
		end
	end
	return out
end

local function swingsOf(move)
	local out = {}
	for _, hit in ipairs(move.hits or { move }) do
		table.insert(out, { from = numberOr(hit.from, 0), to = numberOr(hit.to, 0), usesBlade = not (move.area or hit.area or move.casts) })
	end
	return out
end

return {
	run = function()
		local moves = {}
		for name, move in pairs(script.moves or {}) do
			table.insert(moves, { name = name, stands = numberOr(move.stands, numberOr(script.stands, 0)), numbers = numbersOf(move), swings = swingsOf(move) })
		end
		table.sort(moves, function(first, second)
			return first.name < second.name
		end)
		return { reach = numberOr((script.properties or {}).reach, 0), moves = moves }
	end,
}
