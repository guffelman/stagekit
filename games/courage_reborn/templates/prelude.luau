--!nocheck
local World = require("Courage.World")
local Player = require("Courage.Player")
local Events = require("Petrichor.Events")
local Mixin = require("Augment.Mixin")
local Log = require("Petrichor.Log")

local MOD_ID = @mod@
local START = { stage = "R_SP01", room = 4, spawn = 0 }
local SET_STAGE = "_Z21dComIfGp_setNextStagePKcsaafjiasii"
local SET_TIME = "_Z19dKy_instant_timechgf"

local M = mod(MOD_ID)

local phase = "title"
local clock = 0
local loads = 0
local heading = nil

local function report(...)
	Log.info(MOD_ID, "probe " .. table.concat({ ... }, " "))
end

local function advance(name)
	phase = name
	clock = 0
end

local function openStart()
	local kinds = { "ptr", "i16", "i8", "i8", "f32", "u32", "i32", "i8", "i16", "i32", "i32" }
	local values = { Mixin.cstr(START.stage), START.spawn, START.room, -1, 0, 0, 1, 0, 0, 1, 0 }
	return Mixin.call(SET_STAGE, kinds, values)
end

local function setTime(time)
	return Mixin.call(SET_TIME, { "f32" }, { time })
end

local function warp(stage, spawn, room)
	loads = 0
	return pcall(World.warp, stage, spawn, room)
end

local function steer(link)
	if heading then
		link.mStickValue = 1
		link.mMoveValue = 1
		link.mMoveAngle = heading
	end
end

local function onLoad()
	loads += 1
end

local where = function()
	return phase
end

local function fail(reason)
	report("fail", where() .. ": " .. tostring(reason))
	advance("done")
end

local function check(ok, reason)
	if not ok then
		fail(reason)
	end
	return ok
end

local steps = {}

function steps.title()
	if clock < 2 or not Player.get_position() then
		return
	end
	if check(openStart()) then
		advance("start")
	end
end

