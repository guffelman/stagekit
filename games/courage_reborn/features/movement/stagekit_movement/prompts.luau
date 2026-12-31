local Fields = require("stagekit_movement.fields")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")

local DECIDE = "_ZN9daAlink_c20decideCommonDoStatusEv"
local ATTENTION, PLAY = Fields.of("daAlink_c").mAttention, Fields.of("dComIfG_play_c")
local WORD = PLAY.mItemInfo + Fields.of("dComIfG_item_info_class").mDoStatus - PLAY.mAttention
local NONE, PUT_AWAY, DASH, JUMP, ROLL = 0, 4, 9, 25, 121

local FREE = { [NONE] = true, [DASH] = true, [JUMP] = true, [ROLL] = true }

local M = {}

local function show(link, word)
	Native.write(Native.read(link, ATTENTION, "ptr"), WORD, "u8", word)
end

function M.word(link)
	return Native.read(Native.read(link, ATTENTION, "ptr"), WORD, "u8")
end

function M.free(word)
	return FREE[word] == true
end

function M.putAway(link)
	show(link, PUT_AWAY)
end

function M.setup(id, does)
	local isOpen = false
	Mixin.register(DECIDE, "before", function(ctx)
		isOpen = M.word(ctx.self) == NONE
	end, 0, id)
	Mixin.register(DECIDE, "after", function(ctx)
		if not isOpen then
			return
		end
		local word = M.word(ctx.self)
		if word == PUT_AWAY and does.roll(ctx.self) then
			show(ctx.self, ROLL)
		elseif word == PUT_AWAY and does.jump(ctx.self) then
			show(ctx.self, JUMP)
		elseif word == NONE and does.dash(ctx.self) then
			show(ctx.self, DASH)
		end
	end, 0, id)
end

return M
