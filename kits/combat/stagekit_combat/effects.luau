local Check = require("stagekit_movement.check")
local Impact = require("stagekit_combat.impact")

local M = { known = {} }
local storm = nil

function M.of(move)
	return if move and move.blade then M.known[move.blade] else nil
end

function M.call(move, name, ...)
	local effect = M.of(move)
	if effect and effect[name] then
		effect[name](...)
	end
end

function M.use(given, sets)
	M.known = given or {}
	for _, set in sets do
		for _, name in set.order do
			local move = set.moves[name]
			if move.blade and not M.of(move) then
				Check.fail(move, `there is no effect {move.blade}{Check.guess(move.blade, M.known)}`)
			end
		end
	end
end

function M.open(link, move, at)
	local effect = M.of(move)
	storm = effect and effect.storm
	if storm then
		storm.open(link, at)
	end
end

function M.showing()
	return storm ~= nil and storm.showing()
end

function M.burst(link)
	storm.burst(link)
end

function M.close()
	if storm then
		storm.close()
	end
end

function M.reset()
	for _, effect in M.known do
		if effect.reset then
			effect.reset()
		end
	end
end

function M.setup(id)
	for name, effect in M.known do
		if effect.sparks then
			Impact.mix(name, effect.sparks)
		end
		if effect.setup then
			effect.setup(id)
		end
	end
end

return M
