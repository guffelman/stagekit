local Actors = require("Courage.Actors")
local Built = require("@modules@.items")
local Define = require("@modules@.define")
local Player = require("Courage.Player")
local Ready = require("@modules@.ready")
local Uses = require("@modules@.item_uses")

local PLACED, STAYS = "item", 0x1FFFF00

local M = {}
local given, built = {}, {}

for _, item in Built.list do
	built[item.key] = item
end

local Item = {}
Item.__index = Item

local function find(item)
	local key = if type(item) == "table" then item.key else item
	return given[key] or error(`there is no item {key}`, 3)
end

local function tell(key, event, ...)
	local item = given[key]
	if item and item[event] then
		item[event](item.handle, ...)
	end
end

function M.add(item)
	local made = Define(item, 2)
	if built[made.key] == nil then
		error(`{made.name} is not built yet. Run "stagekit items" on this mod.`, 2)
	end
	made.handle = setmetatable({ key = made.key, name = made.name }, Item)
	given[made.key] = made
	return made.handle
end

function M.has(item)
	return Built.has(find(item).key)
end

function M.give(item)
	Built.give(find(item).key)
end

function M.take(item)
	Built.take(find(item).key)
	Uses.refresh()
end

function M.place(item, x, y, z)
	local made = find(item)
	local id, problem = Actors.spawn(PLACED, x, y, z, 0, -1, built[made.key].number + STAYS)
	return id or error(`{made.name} could not be placed: {problem}`, 2)
end

function M.present(item)
	return M.place(item, Player.get_position())
end

for _, name in { "has", "give", "take", "place", "present" } do
	Item[name] = M[name]
end

function M.start(mod)
	local uses = table.clone(Ready)
	for key, item in given do
		if type(item.use) == "function" then
			uses[key] = { use = item.use }
		end
	end
	local function nothing() end
	Built.start(mod, nothing, function(event, key)
		tell(key, if event == "itemFound" then "onFound" else "onUsed")
	end)
	Uses.start(mod, Built, uses, nothing, {
		scripts = function(_, key)
			tell(key, "onUsed")
		end,
		actor = function(actor, _, key)
			tell(key, "onGiven", actor)
		end,
		hears = function()
			return false
		end,
	})
end

function M.stop(mod)
	Uses.stop(mod)
	Built.stop(mod)
end

return M
