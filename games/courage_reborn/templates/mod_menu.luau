--!nocheck
local Events = require("Petrichor.Events")
local FrameTimer = require("Courage.FrameTimer")
local Json = require("Petrichor.Json")
local Storage = require("Petrichor.Storage")
local UI = require("Courage.UI")

local VALUES = "settings.json"

local M = {}
local pieces = Json.decode(Storage.asset("menu.json")).pieces
local values, missions = {}, {}
local act, tellScripts
local isAsked = false

local function fits(piece, value)
	if type(value) ~= type(piece.value) then
		return false
	end
	if piece.kind == "choice" then
		return table.find(piece.choices, value) ~= nil
	end
	return piece.kind ~= "number" or (value >= piece.least and value <= piece.most)
end

local function readValues()
	local text = Storage.read_file(VALUES)
	local saved = if text then Json.decode(text) else {}
	for _, piece in ipairs(pieces) do
		if piece.key then
			local value = saved[piece.key]
			values[piece.key] = if fits(piece, value) then value else piece.value
		end
	end
end

local function show()
	local state = UI.getState()
	state.pieces, state.values, state.missions = pieces, values, missions
	UI.setState(state)
end

local function change(asked)
	for _, piece in ipairs(pieces) do
		if piece.key == asked.key and fits(piece, asked.value) then
			values[piece.key] = asked.value
			Storage.write_file(VALUES, Json.encode(values))
			show()
			tellScripts("settingChanged", piece.key, asked.value)
		end
	end
end

local function press(asked)
	local button = pieces[asked.number]
	if button.action == "go" then
		UI.hide()
	end
	local ok, problem = pcall(act, button.action, button.value)
	if not ok then
		UI.toast({ title = string.sub(button.text, 1, 40), detail = string.sub(tostring(problem), 1, 52), tone = "warn" })
	end
end

function M.value(key)
	if values[key] == nil then
		error("the menu has no setting called " .. tostring(key), 0)
	end
	return values[key]
end

function M.open()
	isAsked = true
end

function M.showMissions(list)
	missions = list
	show()
end

function M.start(id, runAction, tell)
	act, tellScripts = runAction, tell
	readValues()
	show()
	Events.on(id .. ":change", change)
	Events.on(id .. ":press", press)
	FrameTimer.every(1, function()
		if isAsked then
			isAsked = false
			UI.show()
		end
	end)
end

return M
