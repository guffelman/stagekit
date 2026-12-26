local Fields = require("stagekit_movement.fields")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")

local VIEWS = { "_ZN9dCamera_c11chaseCameraEi", "_ZN9dCamera_c12lockonCameraEi" }
local YAW, HALF_TURN = Fields.of("dCamera_c").mViewCache + 6, 32768

local M = { away = 0 }

local function look(ctx)
	M.away = (Native.read(ctx.self, YAW, "i16") / HALF_TURN + 1) * math.pi
end

function M.setup(id)
	for _, view in VIEWS do
		Mixin.register(view, "after", look, 0, id)
	end
end

return M
