--!nocheck
local ActorClass = require("Courage.ActorClass")
local ActorList = require("stagekit_actor_list")
local Clock = require("stagekit_clock")
local Follow = require("stagekit_follow")
local Log = require("Petrichor.Log")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Motion = require("stagekit_motion")
local Player = require("Courage.Player")
local Save = require("Courage.Save")
local Use = require("@modules@.item_use")

local ON_BUTTON = "_Z22dComIfGp_getSelectItemi"
local PRESSED = "_ZN9daAlink_c16itemTriggerCheckEh"
local REFRESH_BUTTON = "_Z22dComIfGp_setSelectItemi"
local BUTTONS, SLOTS, EMPTY = 2, 24, 0xFF
local CHANGES_ITEM = 12
local ROW = 4 * 4

local M = {}
local running = {}

local WHEEL = Memory.offsetIn("dSv_info_c", "mSavedata")
	+ Memory.offsetIn("dSv_save_c", "mPlayer")
	+ Memory.offsetIn("dSv_player_c", "mItem")
	+ Memory.offsetIn("dSv_player_item_c", "mItemSlots")
	- Memory.EVENTS

local function close(use)
	local ok, problem = Follow.run(use.item.name .. ":close", use.close, use)
	if not ok then
		Log.err("item", use.item.name .. ": " .. tostring(problem))
	end
	running[use.item.number] = nil
end

local function advance(use)
	use.left -= Clock.BEAT
	if use.left > Clock.BEAT / 2 then
		return
	end
	local ok, wait = Follow.resume(use.item.name, use.thread, use)
	if not ok then
		Log.err("item", use.item.name .. " stopped: " .. tostring(wait))
	end
	if coroutine.status(use.thread) == "dead" then
		close(use)
	else
		use.left += math.max(tonumber(wait) or 0, Clock.BEAT)
	end
end

local function advanceAll()
	if not Clock.isBeat then
		return
	end
	Motion.STEP = Clock.BEAT
	local link = ActorClass.id_of(Player.actor())
	for _, use in pairs(table.clone(running)) do
		if use.link == link then
			advance(use)
		else
			running[use.item.number] = nil
		end
	end
end

local function useOf(id)
	for _, use in pairs(running) do
		if use.look == id then
			return use
		end
	end
	return nil
end

local function isHidden(id)
	for _, use in pairs(running) do
		if use.look and use.hidden == id then
			return true
		end
	end
	return false
end

local function buttonOf(number)
	for _, use in pairs(running) do
		if use.rides == number then
			return use.button
		end
	end
	return nil
end

local function copyMatrix(target, targetAt, source, sourceAt, inHand)
	for row = 0, 2 * ROW, ROW do
		local along = {}
		for column = 1, 4 do
			along[column] = Mixin.read(source, sourceAt + row + 4 * (column - 1), "f32")
		end
		if inHand then
			along[1], along[2] = -along[2], along[1]
		end
		for column, value in ipairs(along) do
			Mixin.write(target, targetAt + row + 4 * (column - 1), "f32", value)
		end
	end
end

local function placeLooks(mod)
	mod:before("daDitem_c_setTevStr", function(ctx)
		local use = useOf(ctx.self.id)
		if use == nil then
			return
		end
		local source, offset, inHand = use.place()
		if source then
			local look, at = Use.modelMatrix("daItemBase_c", ActorClass.find_any(use.look))
			copyMatrix(look, at, source, offset, inHand)
			ctx.self.mMaxScale = use.size or 1
		end
	end)
	for _, draw in ipairs({ "daObjCarry_c_draw", "daSpinner_c_draw" }) do
		mod:before(draw, function(ctx)
			if isHidden(ctx.self.id) then
				ctx.cancelled, ctx.ret = true, 1
			end
		end)
	end
end

local function usedSlots()
	local bits = Save.event_bits()
	for at = 0, SLOTS - 1 do
		if Mixin.read(bits, WHEEL + at, "u8") == EMPTY then
			return at
		end
	end
	return SLOTS
end

local function fillWheel(mod, usable, has)
	local bySlot = {}
	for _, item in ipairs(usable) do
		bySlot[item.slot] = item
	end
	mod:before("dSv_player_item_c_getItem", function(ctx)
		local slot = Mixin.arg(0, "i32")
		if slot >= SLOTS and slot < EMPTY then
			local item = bySlot[slot]
			ctx.cancelled, ctx.ret = true, if item and has(item.key) then item.number else EMPTY
		end
	end)
	mod:after("dSv_player_item_c_getLineUpItem", function(ctx)
		local at = Mixin.arg(0, "i32")
		if ctx.ret ~= EMPTY or at >= SLOTS then
			return
		end
		local left = at - usedSlots()
		for _, item in ipairs(usable) do
			if has(item.key) then
				if left == 0 then
					ctx.ret = item.slot
					return
				end
				left -= 1
			end
		end
	end)
end

local function start(item, button, script, tools)
	local use = setmetatable({}, {
		__index = function(_, key)
			local found = script[key]
			return if found == nil then Use[key] else found
		end,
	})
	use.item, use.button, use.left, use.kept = item, button, 0, {}
	use.link = ActorClass.id_of(Player.actor())
	use.eachActor, use.nameOf = ActorList.each, ActorList.nameOf
	for name, tool in pairs(tools) do
		use[name] = tool
	end
	use.thread = coroutine.create(script.use)
	running[item.number] = use
	advance(use)
end

local function answerButtons(mod, usable, scripts, toolsFor)
	local byNumber = {}
	for _, item in ipairs(usable) do
		byNumber[item.number] = item
	end
	local function onButton(button)
		return byNumber[Mixin.call(ON_BUTTON, { "i32" }, { button })]
	end
	mod:before("daAlink_c_checkNewItemChange", function(ctx)
		if onButton(Mixin.arg(0, "u8")) then
			ctx.cancelled, ctx.ret = true, CHANGES_ITEM
		end
	end)
	mod:before("daAlink_c_changeItemTriggerKeepProc", function(ctx)
		local button = Mixin.arg(0, "u8")
		local item = onButton(button)
		if item == nil then
			return
		end
		ctx.cancelled, ctx.ret = true, 1
		if running[item.number] then
			running[item.number].pressed = true
		else
			start(item, button, scripts[item.use], toolsFor(item))
		end
	end)
	mod:after("daAlink_c_checkItemSetButton", function(ctx)
		ctx.ret = buttonOf(Mixin.arg(0, "i32")) or ctx.ret
	end)
	mod:after("daAlink_c_checkSetItemTrigger", function(ctx)
		local button = buttonOf(Mixin.arg(0, "i32"))
		if button then
			ctx.ret = Mixin.call(PRESSED, { "ptr", "u8" }, { Player.actor(), 2 ^ button })
		end
	end)
end

function M.refresh()
	for button = 0, BUTTONS - 1 do
		Mixin.call(REFRESH_BUTTON, { "i32" }, { button })
	end
end

function M.start(mod, items, scripts, act, tell)
	local usable = {}
	for _, item in ipairs(items.list) do
		if item.use ~= "" then
			table.insert(usable, item)
		end
	end
	placeLooks(mod)
	fillWheel(mod, usable, items.has)
	answerButtons(mod, usable, scripts, function(item)
		return {
			tellActor = tell.actor,
			hears = tell.hears,
			effect = function()
				if item.used.action ~= "" then
					act(item.used.action, item.used.value)
				end
				tell.scripts("itemUsed", item.key)
			end,
			take = function()
				items.take(item.key)
				M.refresh()
			end,
		}
	end)
	mod:after("daAlink_c_execute", advanceAll)
end

return M
