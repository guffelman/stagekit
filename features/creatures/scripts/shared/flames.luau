--!nocheck
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Particles = require("stagekit_particles")

local FIRE = { 0x3AD, 0x3AE, 0x3AF }
local SHINE, DIM = "_Z14dKy_plight_setP15LIGHT_INFLUENCE", "_Z14dKy_plight_cutP15LIGHT_INFLUENCE"
local COLOR, POWER, FLICKER, NUMBER = 0x0C, 0x14, 0x18, 0x1C
local ROOM = string.rep("fire", 9)
local GROWS = 0.04

local Flames = {}
Flames.__index = Flames

function Flames.new(spots, color, power, name)
	local light = Mixin.cstr(ROOM .. name)
	for index, shade in ipairs(color) do
		Mixin.write(light, COLOR + (index - 1) * 2, "i16", shade)
	end
	Mixin.write(light, FLICKER, "f32", 1)
	Mixin.write(light, NUMBER, "i32", 0)
	local emitters = {}
	for index in ipairs(spots) do
		emitters[index] = {}
	end
	return setmetatable({ spots = spots, light = light, power = power, emitters = emitters, share = 0 }, Flames)
end

function Flames:burn(places)
	self.share = math.min(1, self.share + GROWS)
	Memory.writePoint(self.light, 0, Memory.array(places[1]))
	Mixin.write(self.light, POWER, "f32", self.power * self.share)
	Mixin.call(SHINE, { "ptr" }, { self.light })
	for index, spot in ipairs(self.spots) do
		Particles.play(FIRE, self.emitters[index], Memory.array(places[index]), { 0, 0, 0 }, spot.size)
	end
end

function Flames:stop()
	if Mixin.read(self.light, NUMBER, "i32") ~= 0 then
		Mixin.call(DIM, { "ptr" }, { self.light })
		Mixin.write(self.light, NUMBER, "i32", 0)
	end
end

return Flames
