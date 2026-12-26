local Assets = require("Courage.Assets")
local Log = require("Petrichor.Log")
local Mixin = require("Augment.Mixin")

local OPEN = "_Z9ma_dlopenP6ma_logPKc"
local CALL_EACH = "_Z12cNdIt_MethodP10node_classPFiS0_PvES1_"
local EMPTY_NODE = 1024
local LIBRARY = "/native/macos/libbody.dylib"

local function opened()
	local open = Mixin.resolve(OPEN)
	if not open then
		return false
	end
	local node = Mixin.cstr(string.rep("\0", EMPTY_NODE))
	local path = Mixin.cstr(Assets.mod_path() .. LIBRARY)
	return Mixin.call(CALL_EACH, { "ptr", "ptr", "ptr" }, { node, open, path }) == 1
end

if opened() then
	return require("stagekit_movement.body")
end
Log.info("stagekit", "no body library for this system, using the luau version")
return require("stagekit_movement.body.translated")
