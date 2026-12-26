local Clock = require("stagekit_moves.clock")
local Fields = require("stagekit_moves.fields")
local Mixin = require("Augment.Mixin")

local CAMERA, BLUR = "_ZN9dCamera_c3RunEv", "_ZN9dCamera_c10StartBlureEiP10fopAc_ac_cff"
local WORLD, SKY = "_Z20dKy_actor_addcol_setsssf", "_Z20dKy_vrbox_addcol_setsssf"
local TINT = { "i16", "i16", "i16", "f32" }
local DUSK, FLASH = vector.create(-88, -80, -30), vector.create(10, 26, 82)
local GATHERS, LEAVES, FLASHED = 0.24, 0.12, 0.55
local BLUR_FOR, BLUR_SHOWN, FAINT = 7, 0.32, 0.02

local M = {}
local dusk, flash, tinted, burst = 0, 0, false, nil

local function tint(color)
	for _, target in { WORLD, SKY } do
		Mixin.call(target, TINT, { math.round(color.x), math.round(color.y), math.round(color.z), 1 })
	end
end

function M.flash(link, strength)
	flash = strength
	burst = { link = link, scale = 1 + 0.12 * strength }
end

function M.step(gathered)
	dusk += (gathered - dusk) * Clock.ease(if gathered > dusk then GATHERS else LEAVES)
	flash *= Clock.fade(FLASHED)
	local shown = dusk > FAINT or flash > FAINT
	if shown or tinted then
		tint(if shown then DUSK * dusk * (1 - math.min(flash, 1)) + FLASH * flash else vector.zero)
	end
	tinted = shown
end

function M.reset()
	dusk, flash, burst = 0, 0, nil
end

function M.setup(id)
	Mixin.register(CAMERA, "before", function(ctx)
		if burst then
			local steps = math.round(BLUR_FOR / Clock.step)
			Mixin.call(BLUR, { "ptr", "i32", "ptr", "f32", "f32" }, { ctx.self, steps, burst.link, BLUR_SHOWN, burst.scale })
			burst = nil
		end
	end, 0, id)
end

return M
