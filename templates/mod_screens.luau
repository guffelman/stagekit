--!nocheck
local Json = require("Petrichor.Json")
local Mixin = require("Augment.Mixin")
local Shaders = require("Courage.Shaders")
local Storage = require("Petrichor.Storage")
local World = require("Courage.World")

local UPDATE_SKY = "dScnKy_env_light_c_exeKankyo"
local FIND_GLOW = "_Z22dKyd_BloomInf_tbl_getpi"
local FULL_SCREEN = "PostProcessing"
local FIRST_GLOW, LAST_GLOW = 4, 9
local FROM, WIDTH, STRENGTH = 1, 2, 3

local screens = Json.decode(Storage.asset("screens.json"))
local plain = {}
local shown
local fullScreen

local function shaderOf(owner, stage)
	return owner .. " screen " .. stage
end

local function setGlow(glow)
	for number = FIRST_GLOW, LAST_GLOW do
		local row = Mixin.call(FIND_GLOW, { "i32" }, { number })
		if row then
			plain[number] = plain[number] or { Mixin.read(row, FROM, "u8"), Mixin.read(row, WIDTH, "u8"), Mixin.read(row, STRENGTH, "u8") }
			local values = glow or plain[number]
			Mixin.write(row, FROM, "u8", values[1])
			Mixin.write(row, WIDTH, "u8", values[2])
			Mixin.write(row, STRENGTH, "u8", values[3])
		end
	end
end

local function findFullScreen()
	local found, library = pcall(require, FULL_SCREEN)
	return if found then library else false
end

local function hide(owner)
	if not screens[shown] then
		return
	end
	if fullScreen then
		fullScreen.remove(owner)
	else
		Shaders.set_enabled(shaderOf(owner, shown), false)
	end
end

local function show(owner, stage)
	if shown == stage then
		return
	end
	if fullScreen == nil then
		fullScreen = findFullScreen()
	end
	hide(owner)
	shown = stage
	local screen = screens[stage]
	if screen and fullScreen then
		fullScreen.add(owner, screen.passes)
	elseif screen then
		Shaders.set_enabled(shaderOf(owner, stage), true)
	end
	Shaders.apply()
	setGlow(screen and screen.glow)
end

return {
	start = function(owner)
		for stage, screen in pairs(screens) do
			Shaders.register_fragment(shaderOf(owner, stage), screen.shader)
			Shaders.set_enabled(shaderOf(owner, stage), false)
		end
		Mixin.register(UPDATE_SKY, "before", function()
			show(owner, World.current_stage())
		end, 0, owner)
	end,
	stop = function(owner)
		hide(owner)
		setGlow(nil)
	end,
}
