--!nocheck
local ActorClass = require("Courage.ActorClass")
local Mixin = require("Augment.Mixin")

local SKY = "fopKy_Execute"
local CAMERA = "fopCam_Execute"
local PARTICLES = { "_ZN13dPa_control_c6calc3DEv", "_ZN13dPa_control_c6calc2DEv" }

local STEP = 1 / 30

local owner = nil
local hooks = nil
local reason = ""
local asked = nil
local steps = {}
local skySteps = false
local advancing, advanced = false, {}
local worldAdvances = false

local function skip(ctx)
	ctx.cancelled = true
	ctx.ret = 1
end

local function advances(process)
	advancing = advancing and not advanced[process]
	if advancing then
		advanced[process] = true
	end
	return advancing
end

local function skipActor(ctx)
	if next(steps) == nil and not advancing then
		skip(ctx)
		return
	end
	local actor = Mixin.arg(0, "ptr")
	if not steps[ActorClass.id_of(actor)] and not advances(actor) then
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
	if not skySteps and not advances(Mixin.arg(0, "ptr")) then
		skip(ctx)
	end
end

local function skipCamera(ctx)
	if not advances(Mixin.arg(0, "ptr")) then
		skip(ctx)
	end
end

local function skipParticles(ctx)
	if not advancing then
		skip(ctx)
	end
end

local function start()
	hooks = {
		Mixin.register("fopAc_Execute", "before", skipActor, 0, owner),
		Mixin.register("fopAc_Execute", "after", endActor, 0, owner),
		Mixin.register(SKY, "before", skipSky, 0, owner),
		Mixin.register(CAMERA, "before", skipCamera, 0, owner),
	}
	for _, symbol in ipairs(PARTICLES) do
		table.insert(hooks, Mixin.register(symbol, "before", skipParticles, 0, owner))
	end
end

local function stop()
	for _, hook in ipairs(hooks) do
		Mixin.unregister(hook)
	end
	hooks, steps, advancing, reason = nil, {}, false, ""
end

local M = {}

function M.setup(id)
	owner = id
end

function M.isOn()
	return hooks ~= nil
end

function M.reason()
	return reason
end

function M.ask(why)
	asked = asked or why
end

function M.set(on)
	asked = nil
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

function M.advance()
	advancing, advanced = hooks ~= nil, {}
	worldAdvances = advancing
end

function M.pace(delta)
	if hooks then
		return if worldAdvances then STEP else 0
	end
	return delta
end

function M.stepSky()
	skySteps = hooks ~= nil
end

function M.tick()
	skySteps, worldAdvances = false, false
	if asked then
		local why = asked
		M.set(true)
		reason = why
	end
end

return M
