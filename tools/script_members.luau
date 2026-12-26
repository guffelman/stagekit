local Log = require("Petrichor.Log")
local Script = {}

local function keysOf(value)
	local keys = {}
	for key in pairs(value) do
		keys[#keys + 1] = tostring(key)
	end
	table.sort(keys)
	return keys
end

local function described(value)
	return if type(value) == "table" then "{" .. table.concat(keysOf(value), " ") .. "}" else type(value)
end

function Script:create()
	for _, name in ipairs({ @modules@ }) do
		local ok, module = pcall(require, name)
		for _, key in ipairs(if ok then keysOf(module) else {}) do
			Log.info("MEMBER", name .. " " .. key .. "=" .. described(module[key]))
		end
	end
	for _, key in ipairs(keysOf(getfenv(0))) do
		Log.info("MEMBER", "globals " .. key .. "=" .. type(getfenv(0)[key]))
	end
end

return Script
