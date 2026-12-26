--!nocheck
local ActorClass = require("Courage.ActorClass")
local Events = require("Petrichor.Events")
local Hooks = require("Courage.Hooks")

local PARTS_IN_A_MESSAGE = 100
local LONGEST_TEXT = 60
local STEP = 1 / 30

local M = {}
local seen = nil
local pause = nil
local sentSteps, sentValues = {}, {}

local function written(value)
	if type(value) == "table" then
		return value[1]
	elseif type(value) == "boolean" then
		return if value then "yes" else "no"
	elseif type(value) == "number" then
		return if value % 1 == 0 and math.abs(value) < 1e15 then string.format("%d", value) else string.format("%.2f", value)
	elseif type(value) == "vector" then
		return string.format("%.0f, %.0f, %.0f", value.x, value.y, value.z)
	end
	return `"{tostring(value):sub(1, LONGEST_TEXT)}"`
end

local function onSeen(now)
	if seen and now.version < seen.version then
		now.open = true
		return
	end
	seen, now.open = now, true
	seen.pause = pause
	M.forget()
end

function M.setup()
	Events.on("stagekit:flow", onSeen)
end

function M.shutdown()
	Events.off("stagekit:flow", onSeen)
end

function M.forget()
	sentSteps, sentValues = {}, {}
end

function M.pause(at)
	pause = at
	if seen then
		seen.pause = at
	end
end

function M.force(first, last)
	if not seen then
		error("this flow has not run yet", 0)
	end
	seen.force = { first, last }
end

local function entryFor(name, method)
	local found = nil
	Events.fire("stagekit:scripts", function(entry)
		if not found and entry.name == name and entry.script[method] then
			found = entry
		end
	end)
	return found
end

function M.try(name, method, given)
	local entry = entryFor(name, method)
	if not entry then
		error("Nothing here uses this flow. Go to a place that has it, then try again", 0)
	end
	local script = entry.script
	if not given and entry.id ~= 0 then
		local actor = ActorClass.find_any(entry.id)
		given = { actor, Hooks.actorView(actor) }
	end
	script:start(function()
		script[method](script, table.unpack(given or { STEP }))
	end)
end

local function newSteps()
	local list = {}
	for at, count in pairs(seen.steps) do
		if sentSteps[at] ~= count then
			sentSteps[at] = count
			list[#list + 1] = { at, count }
		end
	end
	return list
end

local function newValues()
	local list = {}
	for first, own in pairs(seen.values) do
		local sent = sentValues[first] or {}
		sentValues[first] = sent
		for last, value in pairs(own) do
			local text = written(value)
			if sent[last] ~= text then
				sent[last] = text
				list[#list + 1] = { first, last, text }
			end
		end
	end
	return list
end

local function partOf(list, part)
	local from = (part - 1) * PARTS_IN_A_MESSAGE
	return table.move(list, from + 1, math.min(from + PARTS_IN_A_MESSAGE, #list), 1, {})
end

function M.send(send, isPaused)
	if not seen then
		return
	end
	if not isPaused then
		seen.paused = nil
	end
	local steps, values = newSteps(), newValues()
	local parts = math.ceil(math.max(#steps, #values, 1) / PARTS_IN_A_MESSAGE)
	for part = 1, parts do
		send("flow", {
			name = seen.name,
			version = seen.version,
			steps = partOf(steps, part),
			values = partOf(values, part),
			paused = seen.paused,
		})
	end
end

return M
