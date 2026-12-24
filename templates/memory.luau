--!nocheck
local Hook = require("Augment.Hook")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local Save = require("Courage.Save")

local SET_EVENT = "_ZN11dSv_event_c10onEventBitEt"
local CLEAR_EVENT = "_ZN11dSv_event_c11offEventBitEt"
local ADDRESS_SLOT = Mixin.cstr("address!")

local M = {}
local cstrings = {}

function M.offsetIn(struct, name)
	for _, field in ipairs(Native.fields(struct)) do
		if field.name == name then
			return field.offset
		end
	end
	error(struct .. " has no field " .. name)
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

function M.copy(target, point)
	target.x, target.y, target.z = point[1], point[2], point[3]
end

function M.follow(node, offset)
	if Mixin.read(node, offset, "u64") == 0 then
		return nil
	end
	return Mixin.read(node, offset, "ptr")
end

return M
