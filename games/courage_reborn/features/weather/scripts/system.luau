local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local World = require("Courage.World")

local SKY, SKY_MOVES = "dScnKy_env_light_c", "_ZN18dScnKy_env_light_c9exeKankyoEv"
local MOST_RAIN, MOST_SNOW, MOST_MIST = 250, 500, 50
local DIMS = { allcol_ratio = 0.45, vrboxsoracol_ratio = 0.35, vrboxkumocol_ratio = 0.35, fogcol_ratio = 0.2 }
local LIGHTNING_FROM = 0.6
local SHORTEST_FADE = 0.1

local Weather = {}

Weather.properties = {
	rain = 60,
	snow = 0,
	mist = 0,
	lightning = true,
	gloom = 60,
	comesAndGoes = 0,
	fadeSeconds = 8,
	stages = "",
}

function Weather:isHere()
	local here = World.current_stage()
	if self.stages == "" then
		return true
	end
	for name in string.gmatch(self.stages, "[%w_]+") do
		if name == here then
			return true
		end
	end
	return false
end

function Weather:begin(owner)
	self.power, self.time = 0, 0
	self.layers = {
		{ at = Memory.offsetIn(SKY, "raincnt"), most = MOST_RAIN * self.rain / 100 },
		{ at = Memory.offsetIn(SKY, "base_raincnt"), most = MOST_RAIN * self.rain / 100 },
		{ at = Memory.offsetIn(SKY, "mSnowCount"), most = MOST_SNOW * self.snow / 100 },
		{ at = Memory.offsetIn(SKY, "mMoyaCount"), most = MOST_MIST * self.mist / 100 },
	}
	self.dims = {}
	for name, most in pairs(DIMS) do
		table.insert(self.dims, { at = Memory.offsetIn(SKY, name), most = most * self.gloom / 100 })
	end
	self.thunderAt = Memory.offsetIn(SKY, "mThunderEff") + Memory.offsetIn("EF_THUNDER", "mMode")
	Mixin.register(SKY_MOVES, "before", function(ctx)
		if self.isActive then
			self:pour(ctx.self)
		end
	end, 0, owner)
end

function Weather:enter()
	self.power, self.time = 0, 0
	self.isActive = self:isHere()
end

function Weather:wanted()
	if self.comesAndGoes <= 0 then
		return 1
	end
	local turn = self.time / (self.comesAndGoes * 60) * math.pi
	return if math.sin(turn) >= 0 then 1 else 0
end

function Weather:tick(delta)
	self.time += delta
	local step = delta / math.max(self.fadeSeconds, SHORTEST_FADE)
	self.power += math.clamp(self:wanted() - self.power, -step, step)
end

function Weather:pour(sky)
	for _, layer in ipairs(self.layers) do
		if layer.most > 0 then
			Mixin.write(sky, layer.at, "i32", math.floor(layer.most * self.power))
		end
	end
	for _, dim in ipairs(self.dims) do
		local now = Mixin.read(sky, dim.at, "f32")
		Mixin.write(sky, dim.at, "f32", now * (1 - dim.most * self.power))
	end
	if self.lightning then
		Mixin.write(sky, self.thunderAt, "i32", if self.power > LIGHTNING_FROM then 1 else 0)
	end
end

return Weather
