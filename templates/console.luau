--!nocheck
local FIELDS_SHOWN = 40
local LONGEST_ANSWER = 4000

local M = {}
local printed = {}

function print(...)
	local words = {}
	for index = 1, select("#", ...) do
		words[index] = tostring(select(index, ...))
	end
	printed[#printed + 1] = table.concat(words, " ")
end

local function shown(value, inside)
	if type(value) == "string" and inside then
		return string.format("%q", value)
	end
	if type(value) ~= "table" or inside or getmetatable(value) then
		return tostring(value)
	end
	local parts = {}
	for key, each in pairs(value) do
		if #parts == FIELDS_SHOWN then
			parts[#parts + 1] = "..."
			break
		end
		parts[#parts + 1] = tostring(key) .. " = " .. shown(each, true)
	end
	return "{ " .. table.concat(parts, ", ") .. " }"
end

M.shown = shown

local function firstLine(problem)
	local line = tostring(problem):match("[^\n]*")
	return (line:gsub("^%a+ '[^']*': ", ""):gsub('^%[string "[^"]*"%]:%d+: ', ""))
end

function M.run(name)
	printed = {}
	local ok, result = pcall(require, name .. "value")
	if not ok and tostring(result):find("^compile ") then
		ok, result = pcall(require, name .. "action")
	end
	if not ok then
		printed[#printed + 1] = firstLine(result)
		error(table.concat(printed, "\n"):sub(1, LONGEST_ANSWER), 0)
	end
	for index = 1, result.n do
		printed[#printed + 1] = shown(result[index])
	end
	return table.concat(printed, "\n"):sub(1, LONGEST_ANSWER)
end

return M
