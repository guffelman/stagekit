--!nocheck
local Events = require("Petrichor.Events")
local UI = require("Courage.UI")

local LONGEST_PART = 3500

local M = {}
local jobs, lastJob, texts = {}, 0, 0

local function finish(number)
	while jobs[1] and jobs[1].number <= number do
		table.remove(jobs, 1)
	end
	if #jobs == 0 then
		UI.hidePopup()
	end
end

local function sendText(send, kind, text)
	texts += 1
	local parts = math.ceil(#text / LONGEST_PART)
	for part = 1, parts do
		local first = (part - 1) * LONGEST_PART + 1
		local piece = string.sub(text, first, first + LONGEST_PART - 1)
		send("text", { name = kind, number = texts, part = part, parts = parts, text = piece })
	end
end

function M.ask(what, id, value)
	lastJob += 1
	jobs[#jobs + 1] = { number = lastJob, what = what, id = id, value = value }
	UI.setState({ jobs = jobs })
	UI.showPopup()
end

function M.setup(id, send)
	Events.on(id .. ":text", function(told)
		sendText(send, told.kind, told.text)
	end)
	Events.on(id .. ":problem", function(told)
		send("problem", { text = told.text })
	end)
	Events.on(id .. ":done", function(told)
		finish(told.number)
	end)
end

return M
