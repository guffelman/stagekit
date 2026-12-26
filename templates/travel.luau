--!nocheck
local Assets = require("Courage.Assets")
local Hook = require("Augment.Hook")
local Mixin = require("Augment.Mixin")
local Player = require("Courage.Player")
local Save = require("Courage.Save")
local World = require("Courage.World")
local Memory = require("stagekit_memory")
local PlayerSave = require("stagekit_player")

local RESTART = -2
local FIELD_OF_VIEW = 60
local ARRIVE = "dEvent_manager_c_orderStartDemo"
local SET_STAGE = "_Z21dComIfGp_setNextStagePKcsaafjiasii"
local SET_TIME = "_Z19dKy_instant_timechgf"
local ANNOUNCED = "stagekit/announced"
local STAGE_FLAGS_READY = "dSv_info_c_getSave"
local SCENE_READY = "_ZL8phase_01P9dScnPly_c"
local RELOAD_SHARED = "_Z33dScnLogo_pcReloadResidentArchivesv"
local KEEPS_FILES = { "dScnRoom_Delete", "dStage_Delete" }
local LEAVE_EFFECTS = "dPa_control_c_removeScene"
local CHANGE_TO_TITLE = "dComIfG_changeOpeningScene"
local SET_SOUNDS = "mDoAud_setSceneName"
local PLAY_SCENE = 0x0B
local NO_FADE = 0x7FFF
local offsetIn = Memory.offsetIn
local INFO = offsetIn("dComIfG_inf_c", "info") + Memory.EVENTS
local START_NAME = offsetIn("dComIfG_inf_c", "play")
	+ offsetIn("dComIfG_play_c", "mStartStage")
	+ offsetIn("dStage_startStage_c", "mName")
	- INFO
local NEXT_STAGE = offsetIn("dComIfG_inf_c", "play")
	+ offsetIn("dComIfG_play_c", "mNextStage")
	- INFO
local RESTART_CAMERA = offsetIn("dSv_info_c", "mTurnRestart") + offsetIn("dSv_turnRestart_c", "mCamera") - Memory.EVENTS

local M = {}
local start = nil
local trip = nil
local reloading = false
local sharedOld = false

local function findNewFiles()
	Assets.set_override(ANNOUNCED, "main.luau")
	Assets.clear_override(ANNOUNCED)
end

local function depart()
	local save = Memory.game()
	local restart = save.mTurnRestart
	Memory.copy(restart.mPosition, trip.position)
	restart.mParam = 0xFF000000 + trip.room
	restart.mAngleY = trip.angle
	restart.unk18 = trip.room
	restart.mCameraFvy = FIELD_OF_VIEW
	local bits = Save.event_bits()
	for index, point in ipairs({ trip.target, trip.eye, { 0, 1, 0 } }) do
		Memory.writePoint(bits, RESTART_CAMERA + (index - 1) * 12, point)
	end
	local kinds = { "ptr", "i16", "i8", "i8", "f32", "u32", "i32", "i8", "i16", "i32", "i32" }
	Mixin.call(SET_STAGE, kinds, { Memory.cstr(trip.stage), RESTART, trip.room, trip.layer, 0, 0, 1, 0, 0, 1, 0 })
	findNewFiles()
	reloading = true
	sharedOld = trip ~= start
	trip.left = true
end

local function skipTitle()
	if start then
		Mixin.setArg(1, "i16", PLAY_SCENE)
	end
end

local function skipFade()
	if start or trip and trip.left then
		Mixin.setArg(2, "i16", NO_FADE)
	end
end

local function skipTitleSounds()
	if start then
		Mixin.setArg(0, "ptr", Memory.cstr(start.stage))
		Mixin.setArg(1, "i32", start.room)
		Mixin.setArg(2, "i32", start.layer)
	end
end

local function beginAtStart()
	if start then
		local first = trip ~= start
		trip = start
		Hook.View("dStage_nextStage_c", Save.event_bits(), NEXT_STAGE).enabled = 0
		depart()
		if first then
			PlayerSave.prepareSave(start.save, start.memory)
		end
	end
end

local function setBits()
	if trip and trip.left then
		for _, bit in ipairs(trip.bits) do
			PlayerSave.setStageBit(bit, trip.room)
		end
	end
end

local function setPoint(point)
	if trip and trip.left then
		local offset = START_NAME - offsetIn("dStage_startStage_c", "mName") + offsetIn("dStage_startStage_c", "mPoint")
		Mixin.write(Save.event_bits(), offset, "i16", point)
	end
end

local function letGoOfFiles(mod, symbol)
	local first = nil
	mod:before(symbol, function()
		if reloading then
			first = Mixin.read(Save.event_bits(), START_NAME, "u8")
			Mixin.write(Save.event_bits(), START_NAME, "u8", 0x7E)
		end
	end)
	mod:after(symbol, function()
		if first then
			Mixin.write(Save.event_bits(), START_NAME, "u8", first)
			first = nil
		end
	end)
end

local function letGoOfEffects()
	if reloading then
		Mixin.setArg(0, "u8", 1)
	end
end

local function reloadShared()
	if sharedOld then
		sharedOld = false
		Mixin.call(RELOAD_SHARED, {}, {})
	end
end

function M.setup(mod, id, place)
	start = if Player.actor() then nil else place
	trip, reloading, sharedOld = nil, false, false
	for _, symbol in ipairs(KEEPS_FILES) do
		letGoOfFiles(mod, symbol)
	end
	Mixin.register(SCENE_READY, "before", reloadShared, 0, id)
	mod:after(STAGE_FLAGS_READY, setBits)
	mod:before(LEAVE_EFFECTS, letGoOfEffects)
	mod:before(CHANGE_TO_TITLE, skipTitle)
	mod:before(SET_SOUNDS, skipTitleSounds)
	mod:before("fopScnM_ChangeReq", skipFade)
	mod:after(CHANGE_TO_TITLE, beginAtStart)
	mod:before(ARRIVE, function()
		setPoint(0)
	end)
	mod:after(ARRIVE, function()
		setPoint(RESTART)
	end)
end

function M.setTime(time)
	Mixin.call(SET_TIME, { "f32" }, { time })
end

function M.go(place)
	trip = place
end

function M.update()
	if not trip or trip.left or not Player.get_position() then
		return nil
	end
	local ok, reason = pcall(depart)
	if ok then
		return nil
	end
	trip = nil
	return tostring(reason)
end

function M.arrive()
	start = nil
	reloading = false
	if not (trip and trip.left and World.current_stage() == trip.stage) then
		return false
	end
	M.setTime(trip.time)
	trip = nil
	return true
end

return M
