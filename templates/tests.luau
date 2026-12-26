--!nocheck
local ActorClass = require("Courage.ActorClass")
local Events = require("Petrichor.Events")

local M = {}
local request = nil

local function stopIfGone()
	if request.id ~= 0 and not request.done and not ActorClass.find_any(request.id) then
		request.done = true
		table.insert(request.results, { name = request.names[#request.results + 1], problem = "the actor is gone" })
	end
end

function M.run(script, names)
	request = { script = script, names = names, results = {}, done = false }
	Events.fire("stagekit:test", request)
	if not request.id then
		request = nil
		error(script .. " is not running in this stage", 0)
	end
end

function M.send(send)
	if request then
		stopIfGone()
		send("tests", { script = request.script, done = request.done, list = request.results })
	end
end

return M
