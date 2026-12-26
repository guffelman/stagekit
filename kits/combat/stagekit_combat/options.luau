local Check = require("stagekit_movement.check")
local Danger = require("stagekit_combat.danger")
local Effects = require("stagekit_combat.effects")
local Movement = require("stagekit_movement.options")
local Reactions = require("stagekit_combat.reactions")
local Rules = require("stagekit_combat.rules")
local Stamina = require("stagekit_combat.stamina")
local View = require("stagekit_combat.view")

local FORMS = table.clone(Movement.FORMS)
FORMS.effects, FORMS.enemies, FORMS.rules, FORMS.camera = "table", "table", "table", "table"
local CAMERA = { stays = "boolean" }

local M = {}

function M.plays(where, options)
	Check.options(where, "play", options, FORMS, {})
	local rules = Rules.use(where, options.rules, options.sets)
	Effects.use(options.effects, options.sets)
	local plays = Movement.plays(where, options)
	for _, play in require("stagekit_combat.plays") do
		table.insert(plays, play)
	end
	for _, enemy in options.enemies or {} do
		table.insert(plays, Reactions.of(where, enemy))
	end
	if rules.danger then
		Danger.times = rules.danger
		table.insert(plays, Danger)
	end
	if rules.stamina then
		Stamina.use(where, rules.stamina)
		table.insert(plays, Stamina)
	end
	if Check.options(where, "camera", options.camera, CAMERA, {}).stays then
		table.insert(plays, View)
	end
	return plays
end

return M
