--!nocheck
local Actors = require("Courage.Actors")
local Hook = require("Augment.Hook")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local Player = require("Courage.Player")
local Save = require("Courage.Save")

local SET_EVENT = "_ZN11dSv_event_c10onEventBitEt"
local CLEAR_EVENT = "_ZN11dSv_event_c11offEventBitEt"
local IS_EVENT = "_ZNK11dSv_event_c10isEventBitEt"
local TURN_ON, TURN_OFF = "_ZN10dSv_info_c8onSwitchEii", "_ZN10dSv_info_c9offSwitchEii"
local GIVE_ITEM = "_Z11execItemGeth"
local HAS_ITEM = "_Z12checkItemGethi"
local SCENE_STARTER, SCENE_FLAGS = "TagEv", 0xFFFF00
local ADDRESS_SLOT = Mixin.cstr("address!")

local ROOM_STEP, ROOM_STEP_CALLER = "_ZN6daBg_c7executeEv", "_ZL12daBg_ExecuteP6daBg_c"

local M = {
	IS_SWITCH = "_ZNK10dSv_info_c8isSwitchEii",
	UPDATE_ROOM = if Mixin.resolve(ROOM_STEP) then ROOM_STEP else ROOM_STEP_CALLER,
}
local cstrings = {}
local offsets = {}

function M.offsetIn(struct, name)
	if offsets[struct] == nil then
		offsets[struct] = {}
		for _, field in ipairs(Native.fields(struct)) do
			offsets[struct][field.name] = field.offset
		end
	end
	return offsets[struct][name] or error(`this version of Courage Reborn cannot run mods from stagekit, its symbol list lacks {struct}.{name}`)
end

M.EVENTS = M.offsetIn("dSv_info_c", "mSavedata") + M.offsetIn("dSv_save_c", "mEvent")

function M.cstr(text)
	cstrings[text] = cstrings[text] or Mixin.cstr(text)
	return cstrings[text]
end

function M.addressOf(pointer)
	Mixin.write(ADDRESS_SLOT, 0, "ptr", pointer)
	return Mixin.read(ADDRESS_SLOT, 0, "u64")
end

function M.save()
	return M.addressOf(Save.event_bits()) - M.EVENTS
end

function M.game()
	return Hook.View("dSv_info_c", Save.event_bits(), -M.EVENTS)
end

function M.writePoint(pointer, offset, point)
	Mixin.write(pointer, offset, "f32", point[1])
	Mixin.write(pointer, offset + 4, "f32", point[2])
	Mixin.write(pointer, offset + 8, "f32", point[3])
end

function M.array(point)
	return { point.x, point.y, point.z }
end

function M.setEvent(flag, on)
	Mixin.call(if on then SET_EVENT else CLEAR_EVENT, { "ptr", "u16" }, { Save.event_bits(), flag })
end

function M.isEvent(flag)
	return Mixin.call(IS_EVENT, { "ptr", "u16" }, { Save.event_bits(), flag }) ~= 0
end

function M.isSwitch(number, room)
	return Mixin.call(M.IS_SWITCH, { "u64", "i32", "i32" }, { M.save(), number, room }) ~= 0
end

function M.setSwitch(number, room, on)
	Mixin.call(if on then TURN_ON else TURN_OFF, { "u64", "i32", "i32" }, { M.save(), number, room })
end

function M.hasItem(item)
	return Mixin.call(HAS_ITEM, { "u8", "i32" }, { item, 0 }) ~= 0
end

function M.giveItem(item)
	Mixin.call(GIVE_ITEM, { "u8" }, { item })
end

function M.playScene(number)
	local x, y, z = Player.get_position()
	local room = Hook.View("fopAc_ac_c", Player.actor()).current.roomNo
	local params = bit32.bor(bit32.lshift(number, 24), SCENE_FLAGS)
	if not Actors.spawn(SCENE_STARTER, x, y, z, 0, room, params) then
		error("the game cannot start cutscene " .. number, 0)
	end
end

function M.copy(target, point)
	target.x, target.y, target.z = point[1], point[2], point[3]
end

function M.follow(node, offset)
	if Mixin.read(node, offset, "u64") == 0 then
		return nil
	end
	return Mixin.read(node, offset, "ptr")
end

function M.startPoint()
	local offsetIn = M.offsetIn
	local start = offsetIn("dComIfG_inf_c", "play") + offsetIn("dComIfG_play_c", "mStartStage") + offsetIn("dStage_startStage_c", "mPoint")
	return Mixin.read(Save.event_bits(), start - offsetIn("dComIfG_inf_c", "info") - M.EVENTS, "i16")
end

return M
