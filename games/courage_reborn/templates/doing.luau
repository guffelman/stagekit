--!nocheck
local Events = require("Petrichor.Events")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")

local FOLLOW = "stagekit:follow"
local LOAD_FILE = "_ZN11dRes_info_c12loadResourceEv"
local LONGEST_NAME = 11

local M = {}
local names = {}
local isOn = false
local send = nil

local function tell()
	send("doing", { script = names[#names] or "" })
end

local watcher = {}

function watcher.began(name)
	table.insert(names, name)
	tell()
end

function watcher.ended()
	table.remove(names)
	tell()
end

local function onFile(ctx)
	send("doing", { file = Mixin.read_str(ctx.self, Memory.offsetIn("dRes_info_c", "mArchiveName"), LONGEST_NAME) })
end

function M.setup(id, sendTo)
	send = sendTo
	Mixin.register(LOAD_FILE, "before", onFile, 0, id)
end

function M.greet()
	isOn = true
	Events.fire(FOLLOW, watcher)
end

function M.stop()
	if isOn then
		isOn = false
		table.clear(names)
		Events.fire(FOLLOW, nil)
	end
end

return M
