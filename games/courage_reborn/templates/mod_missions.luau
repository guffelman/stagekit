--!nocheck
local ActorList = require("stagekit_actor_list")
local Hooks = require("Courage.Hooks")
local Json = require("Petrichor.Json")
local Log = require("Petrichor.Log")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Player = require("Courage.Player")
local Save = require("Courage.Save")
local Storage = require("Petrichor.Storage")
local UI = require("Courage.UI")
local World = require("Courage.World")

local NOT_STARTED, DONE = 0, 0xFF
local LOOKS_EVERY = 10
local TITLE, DETAIL = 40, 52
local NODE_VALUES = 4

local M = {}
local missions = Json.decode(Storage.asset("missions.json"))
local byKey, byNumber, byByte = {}, {}, {}
local act, tellScripts
local shown = nil
local notices = {}

for _, mission in ipairs(missions) do
	mission.byte = bit32.rshift(mission.mark, 8)
	byKey[mission.key], byNumber[mission.number], byByte[mission.byte] = mission, mission, mission
end

local function find(key)
	return byKey[key] or error("the mod has no mission called " .. tostring(key), 0)
end

local function stepOf(mission)
	return Mixin.read(Save.event_bits(), mission.byte, "u8")
end

local function countOf(mission)
	return Mixin.read(Save.event_bits(), mission.byte + 1, "u8")
end

local function setCount(mission, count)
	Mixin.write(Save.event_bits(), mission.byte + 1, "u8", count)
end

local function short(text, most)
	if #text <= most then
		return text
	end
	local cut = most - 3
	while cut > 0 and bit32.band(string.byte(text, cut + 1), 0xC0) == 0x80 do
		cut -= 1
	end
	return string.sub(text, 1, cut) .. "..."
end

local function announce(mission, step)
	local current = mission.steps[step]
	table.insert(notices, {
		title = short(mission.name, TITLE),
		detail = if current then short(current.text, DETAIL) else "Finished",
		tone = if current then "info" else "success",
	})
end

local function reward(mission, step)
	local given = step.reward
	if given.action == "" then
		return
	end
	local ok, problem = pcall(act, given.action, given.value)
	if not ok then
		Log.err("mission", mission.name .. ": " .. tostring(problem))
	end
end

local function move(mission, step)
	local before = stepOf(mission)
	if step == before then
		return
	end
	Mixin.write(Save.event_bits(), mission.byte, "u8", step)
	setCount(mission, 0)
	if step ~= NOT_STARTED then
		announce(mission, step)
	end
	if step > before and mission.steps[before] then
		reward(mission, mission.steps[before])
	end
	tellScripts("missionMoved", mission.key, step)
end

local function finishStep(mission)
	local step = stepOf(mission)
	move(mission, if step < #mission.steps then step + 1 else DONE)
end

local reached = {
	item = function(step)
		return Memory.hasItem(step.value)
	end,
	rupees = function(step)
		return Player.get_rupees() >= step.value
	end,
	beat = function(step, mission)
		return countOf(mission) >= step.count
	end,
	stage = function(step)
		return World.current_stage() == step.value
	end,
	switch = function(step)
		return World.current_stage() == step.stage and Memory.isSwitch(step.value, World.current_room())
	end,
	story = function(step)
		return Memory.isEvent(step.value)
	end,
}

local function onKilled(hit)
	local name = ActorList.nameOf(hit.enemyPtr)
	for _, mission in ipairs(missions) do
		local step = mission.steps[stepOf(mission)]
		if step and step.goal == "beat" and step.value == name then
			setCount(mission, math.min(countOf(mission) + 1, step.count))
		end
	end
end

local function look()
	for _, mission in ipairs(missions) do
		local step = mission.steps[stepOf(mission)]
		local isReached = step and reached[step.goal]
		if isReached and isReached(step, mission) then
			finishStep(mission)
		end
	end
end

local function listed()
	local lines = {}
	for _, mission in ipairs(missions) do
		local at = stepOf(mission)
		local step = mission.steps[at]
		if step then
			local count = if step.goal == "beat" then string.format(" (%d of %d)", countOf(mission), step.count) else ""
			table.insert(lines, { name = mission.name, text = step.text .. count, done = false })
		elseif at == DONE then
			table.insert(lines, { name = mission.name, text = "Finished", done = true })
		end
	end
	return lines
end

local function showNotices()
	for _, notice in ipairs(notices) do
		UI.toast(notice)
	end
	table.clear(notices)
end

local function showChanges(show)
	local lines = listed()
	local now = Json.encode(lines)
	if now ~= shown then
		shown = now
		show(lines)
	end
end

local function missionAt(mark)
	return byByte[bit32.rshift(mark, 8)], bit32.band(mark, 0xFF)
end

local function answerTalks(mod)
	mod:before("dMsgFlow_c_query001", function(ctx)
		local mission, step = missionAt(Mixin.read(Mixin.arg(0, "ptr"), NODE_VALUES, "u16"))
		if mission then
			ctx.cancelled, ctx.ret = true, if stepOf(mission) == step then 0 else 1
		end
	end)
	mod:before("dMsgFlow_c_event000", function(ctx)
		local values = Mixin.read(Mixin.arg(0, "ptr"), NODE_VALUES, "u32")
		local mission, step = missionAt(bit32.rshift(values, 16))
		if mission then
			ctx.cancelled, ctx.ret = true, 1
			move(mission, step)
		end
	end)
end

function M.begin(number)
	local mission = byNumber[number] or error("the mod has no mission " .. tostring(number), 0)
	if stepOf(mission) == NOT_STARTED then
		move(mission, 1)
	end
end

function M.open(key)
	M.begin(find(key).number)
end

function M.finishStep(key)
	local mission = find(key)
	if mission.steps[stepOf(mission)] then
		finishStep(mission)
	end
end

function M.step(key)
	return stepOf(find(key))
end

function M.isDone(key)
	return stepOf(find(key)) == DONE
end

function M.start(mod, runAction, tell, show)
	act, tellScripts = runAction, tell
	answerTalks(mod)
	Hooks.onEnemyKilled(mod, onKilled)
	local frames = 0
	mod:after("daAlink_c_execute", function()
		showNotices()
		frames += 1
		if frames % LOOKS_EVERY == 0 then
			look()
			showChanges(show)
		end
	end)
end

return M
