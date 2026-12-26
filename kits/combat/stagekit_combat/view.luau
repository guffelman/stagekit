local Fields = require("stagekit_movement.fields")
local Link = require("stagekit_movement.link")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")

local FREE, LOCKED = "_ZN9dCamera_c11chaseCameraEi", "_ZN9dCamera_c12lockonCameraEi"
local CAMERA, STYLE = Fields.of("dCamera_c"), Fields.of("dCamParam_c")
local YAW = CAMERA.mViewCache + 6
local TABLE, STYLE_SIZE, FIRST = CAMERA.mCamParam + STYLE.mCamStyleData, 0x78, 8
local SIDE = { [22] = 0.05, [23] = 42, [24] = 34, [27] = 0.05 }

local M = {}
local kept = {}

local function armed(camera)
	local link = Fields.pointer(camera, CAMERA.mpPlayerActor)
	return link ~= nil and Link.armed(link)
end

local function stay(ctx)
	local camera = ctx.self
	if not armed(camera) or Native.read(camera, CAMERA.mHdCamHold, "u8") ~= 0 then
		return
	end
	Native.write(camera, CAMERA.mHdCamHoldYaw, "i16", Native.read(camera, YAW, "i16"))
	Native.write(camera, CAMERA.mHdCamHold, "u8", 1)
end

local function valueAt(value)
	return Mixin.arg(0, "i32") * STYLE_SIZE + FIRST + value * 4
end

local function widen(ctx)
	kept = {}
	if not armed(ctx.self) then
		return
	end
	local styles = Fields.pointer(ctx.self, TABLE)
	for value, wanted in SIDE do
		kept[value] = Native.read(styles, valueAt(value), "f32")
		Native.write(styles, valueAt(value), "f32", wanted)
	end
end

local function restore(ctx)
	local styles = Fields.pointer(ctx.self, TABLE)
	for value, was in kept do
		Native.write(styles, valueAt(value), "f32", was)
	end
end

function M.setup(id)
	Mixin.register(FREE, "before", stay, 0, id)
	Mixin.register(LOCKED, "before", widen, 0, id)
	Mixin.register(LOCKED, "after", restore, 0, id)
end

return M
