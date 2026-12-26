--!nocheck
local World = require("Courage.World")
local Log = require("Petrichor.Log")

local MOD_ID = @id@
local STAGE = @stage@
local TITLE = @title@

local M = mod(MOD_ID)

function M:init()
	World.register_stage(STAGE, { title = TITLE, path = "/res/Stage/" .. STAGE })
	Log.info(MOD_ID, "registered stage " .. STAGE)
end

function M:shutdown()
	World.unregister_stage(STAGE)
end

return M
