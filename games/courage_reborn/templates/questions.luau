--!nocheck
local FrameTimer = require("Courage.FrameTimer")
local GameEvents = require("Courage.GameEvents")
local Mixin = require("Augment.Mixin")
local World = require("Courage.World")
local Memory = require("stagekit_memory")
local Popup = require("stagekit_popup")

local A, B = 0x100, 0x200
local HELD = Memory.offsetIn("JUTGamePad", "mButton")
local PRESSED = HELD + 4
local STICK = Memory.offsetIn("JUTGamePad", "mMainStick")
local PORT = Memory.offsetIn("JUTGamePad", "mPortNum")
local PART = "question"
local FORGOTTEN, POLL = 10, 0.1
local LAST = -100

local M = { YES = 1, NO = 2 }
local window, answer = nil, nil
local isLetGo, isHeld = false, false
local unseen = 0

local function answerOf(held)
	if bit32.btest(held, A) then
		return M.YES
	end
	return if bit32.btest(held, B) then M.NO else nil
end

local function silence(pad)
	Mixin.write(pad, HELD, "u32", 0)
	Mixin.write(pad, PRESSED, "u32", 0)
	for axis = 0, 2 do
		Mixin.write(pad, STICK + axis * 4, "f32", 0)
	end
end

local function onPad(pad)
	local pressed = answerOf(Mixin.read(pad, HELD, "u32"))
	isHeld = isHeld and pressed ~= nil
	if window then
		answer = answer or (isLetGo and pressed or nil)
		isLetGo = isLetGo or pressed == nil
	end
	if window or isHeld then
		silence(pad)
	end
end

function M.start(id)
	Mixin.register("JUTGamePad_update", "after", function(ctx)
		if M.owner == id and Mixin.read(ctx.self, PORT, "s16") == 0 then
			onPad(ctx.self)
		end
	end, LAST, id)
	FrameTimer.every(1, function()
		local isMine = M.owner == id
		unseen += if isMine then 1 else 0
		if unseen > FORGOTTEN then
			window = nil
		end
		Popup.put(id, PART, if isMine then window else nil)
	end)
end

function M.show(id, wait, shown)
	while window or isHeld or GameEvents.running() or not World.has_control() do
		wait(POLL)
	end
	M.owner, answer, isLetGo = id, nil, false
	repeat
		window, unseen = shown, 0
		wait(0)
	until answer
	window, isHeld = nil, true
	return answer
end

return M
