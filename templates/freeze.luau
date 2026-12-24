--!nocheck
local ActorClass = require("Courage.ActorClass")
local Mixin = require("Augment.Mixin")

local SKY = "fopKy_Execute"
local STILL = { "fopCam_Execute", "_ZN13dPa_control_c6calc3DEv", "_ZN13dPa_control_c6calc2DEv" }

local owner = nil
local hooks = nil
local steps = {}
local skySteps = false

local function skip(ctx)
	ctx.cancelled = true
	ctx.ret = 1
end

local function skipActor(ctx)
	local actor = Mixin.arg(0, "ptr")
	if next(steps) == nil or not steps[ActorClass.id_of(actor)] then
		skip(ctx)
	end
end

local function endActor()
	if next(steps) == nil then
		return
	end
	local id = ActorClass.id_of(Mixin.arg(0, "ptr"))
	local finish = steps[id]
	if finish then
		steps[id] = nil
		finish()
	end
end

local function skipSky(ctx)
	if not skySteps then
		skip(ctx)
	end
end

local function start()
	hooks = {
		Mixin.register("fopAc_Execute", "before", skipActor, 0, owner),
		Mixin.register("fopAc_Execute", "after", endActor, 0, owner),
		Mixin.register(SKY, "before", skipSky, 0, owner),
	}
	for _, symbol in ipairs(STILL) do
		table.insert(hooks, Mixin.register(symbol, "before", skip, 0, owner))
	end
end

local function stop()
	for _, hook in ipairs(hooks) do
		Mixin.unregister(hook)
	end
	hooks, steps = nil, {}
end

local M = {}

function M.setup(id)
	owner = id
end

function M.isOn()
	return hooks ~= nil
end

function M.set(on)
	if on and not hooks then
		start()
	elseif hooks and not on then
		stop()
	end
end

function M.step(id, finish)
	if hooks then
		steps[id] = finish
	end
end

function M.stepSky()
	skySteps = hooks ~= nil
end

function M.tick()
	skySteps = false
end

return M
