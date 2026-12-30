--!nocheck
local Events = require("Petrichor.Events")

local FOLLOW = "stagekit:follow"

local M = {}
local watcher = nil

local function onFollow(given)
	watcher = given
end

local function finish(seen, ...)
	if seen then
		seen.ended()
	end
	return ...
end

function M.start()
	Events.on(FOLLOW, onFollow)
end

function M.stop()
	Events.off(FOLLOW, onFollow)
	watcher = nil
end

function M.run(name, work, ...)
	local seen = watcher
	if seen then
		seen.began(name)
	end
	return finish(seen, pcall(work, ...))
end

function M.resume(name, thread, ...)
	local seen = watcher
	if seen then
		seen.began(name)
	end
	return finish(seen, coroutine.resume(thread, ...))
end

return M
