local script = require("inspected/script")

local function listOf(value)
	local out = {}
	for _, sound in ipairs(if type(value) == "table" then value else { value }) do
		table.insert(out, tostring(sound))
	end
	return out
end

local function addAll(out, moments, isVoice)
	for name, value in pairs(moments or {}) do
		table.insert(out, { name = name, isVoice = isVoice, sounds = listOf(value) })
	end
end

return {
	run = function()
		local out = {}
		addAll(out, script.sounds, false)
		addAll(out, script.voice, true)
		table.sort(out, function(first, second)
			return if first.name == second.name then second.isVoice else first.name < second.name
		end)
		return { moments = out }
	end,
}
