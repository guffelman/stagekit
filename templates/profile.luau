--!nocheck
local Events = require("Petrichor.Events")
local Mixin = require("Augment.Mixin")
local ActorList = require("stagekit_actor_list")

local PARTS = {
	step = "_Z7tp_tickv",
	sound = "_Z14mDoAud_Executev",
	draw = "_Z7tp_drawfb",
}
local ACTORS = { move = "fopAc_Execute", pose = "fopAc_Draw" }
local REPORT_EVERY = 1
local ROWS = 30

local M = {}
local owner = nil
local hooks = nil
local measured = nil

local function add(times, name, spent)
	local entry = times[name]
	if not entry then
		entry = { name = name, seconds = 0, calls = 0, slowest = 0 }
		times[name] = entry
	end
	entry.seconds += spent
	entry.calls += 1
	entry.slowest = math.max(entry.slowest, spent)
end

local function addScript(name, spent)
	add(measured.scripts, name, spent)
end

local function forget()
	measured = { frames = 0, seconds = 0, slowest = 0, parts = {}, actors = {}, scripts = {} }
	Events.fire("stagekit:measure", addScript)
end

local function measure(symbol, finish)
	local began = nil
	table.insert(hooks, Mixin.register(symbol, "before", function()
		began = os.clock()
	end, 0, owner))
	table.insert(hooks, Mixin.register(symbol, "after", function()
		if began then
			finish(os.clock() - began)
			began = nil
		end
	end, 0, owner))
end

local function start()
	hooks = {}
	forget()
	for name, symbol in pairs(PARTS) do
		measure(symbol, function(spent)
			add(measured.parts, name, spent)
		end)
	end
	for part, symbol in pairs(ACTORS) do
		measure(symbol, function(spent)
			add(measured.parts, part, spent)
			add(measured.actors, ActorList.nameOf(Mixin.arg(0, "ptr")), spent)
		end)
	end
end

local function stop()
	for _, hook in ipairs(hooks) do
		Mixin.unregister(hook)
	end
	hooks = nil
	Events.fire("stagekit:measure", nil)
end

local function costliest(times)
	local rows = {}
	for _, entry in pairs(times) do
		table.insert(rows, entry)
	end
	table.sort(rows, function(one, other)
		return one.seconds > other.seconds
	end)
	return table.move(rows, 1, math.min(ROWS, #rows), 1, {})
end

function M.setup(id)
	owner = id
end

function M.isOn()
	return hooks ~= nil
end

function M.set(on)
	if on and not hooks then
		start()
	elseif hooks and not on then
		stop()
	end
end

function M.update(delta, send)
	if not hooks then
		return
	end
	measured.frames += 1
	measured.seconds += delta
	measured.slowest = math.max(measured.slowest, delta)
	if measured.seconds >= REPORT_EVERY then
		send("profile", {
			frames = measured.frames,
			seconds = measured.seconds,
			slowest = measured.slowest,
			parts = costliest(measured.parts),
			actors = costliest(measured.actors),
			scripts = costliest(measured.scripts),
		})
		forget()
	end
end

return M
