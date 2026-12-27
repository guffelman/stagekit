--!nocheck
local ActorClass = require("Courage.ActorClass")
local Actors = require("Courage.Actors")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local Events = require("Petrichor.Events")
local ActorList = require("stagekit_actor_list")
local actorClasses = require("stagekit_actor_classes")
local Console = require("stagekit_console")

local ANY_ACTOR = { "fopAc_ac_c" }
local SIZES = { bool = 1, u8 = 1, i8 = 1, u16 = 2, i16 = 2, u32 = 4, i32 = 4, f32 = 4, f64 = 8 }
local FRACTIONS = { f32 = true, f64 = true }
local FIELDS_IN_A_MESSAGE = 120
local LONGEST_ARRAY, LARGEST_PART = 8, 12

local VALUES_IN_A_SCRIPT = 60
local LONGEST_TEXT = 80

local M = {}
local watched = nil

local function fieldsOf(struct, prefix, start)
	local list = {}
	for _, field in ipairs(Native.fields(struct)) do
		local name, offset = prefix .. field.name, start + field.offset
		local size = SIZES[field.kind]
		local inside = string.match(field.kind, "^struct:(.+)")
		if inside then
			local parts = fieldsOf(inside, name .. ".", offset)
			if #parts <= LARGEST_PART then
				table.move(parts, 1, #parts, #list + 1, list)
			end
		elseif size and field.len <= 1 then
			list[#list + 1] = { name = name, offset = offset, kind = field.kind }
		elseif size and field.len <= LONGEST_ARRAY then
			for index = 0, field.len - 1 do
				list[#list + 1] =
					{ name = string.format("%s[%d]", name, index), offset = offset + index * size, kind = field.kind }
			end
		end
	end
	return list
end

local function written(value, kind)
	if type(value) ~= "number" then
		return tostring(value)
	end
	return string.format(if FRACTIONS[kind] then "%.7g" else "%d", value)
end

local function canEdit(value)
	return type(value) == "boolean"
		or (type(value) == "number" and math.abs(value) < math.huge)
		or (type(value) == "string" and #value <= LONGEST_TEXT)
end

local function described(value)
	if type(value) == "table" and getmetatable(value) then
		return if value.script then "linked to " .. value.script.name else "an object"
	end
	return Console.shown(value):sub(1, LONGEST_TEXT)
end

local function valuesOf(entry)
	local values = {}
	for name, value in pairs(entry.script) do
		local isOwn = type(value) ~= "function" and not (name == "name" and value == entry.name)
		if isOwn and #values < VALUES_IN_A_SCRIPT then
			values[#values + 1] = if canEdit(value) then { tostring(name), value } else { tostring(name), described(value), true }
		end
	end
	table.sort(values, function(one, other)
		return one[1] < other[1]
	end)
	return values
end

local function sendScripts(send)
	local id = watched and watched.id or 0
	local scripts = {}
	Events.fire("stagekit:scripts", function(entry)
		if entry.id == id then
			scripts[#scripts + 1] = { name = entry.name, values = valuesOf(entry) }
		end
	end)
	send("scripts", { id = id, list = scripts })
end

function M.setScriptValue(id, scriptName, name, value)
	Events.fire("stagekit:scripts", function(entry)
		if entry.id == id and entry.name == scriptName then
			entry.script[name] = value
		end
	end)
end

function M.send(send)
	sendScripts(send)
	local actor = watched and ActorClass.find_any(watched.id)
	if not actor then
		return
	end
	local fields = watched.fields
	local parts = math.ceil(#fields / FIELDS_IN_A_MESSAGE)
	for part = 1, parts do
		local values = {}
		for index = (part - 1) * FIELDS_IN_A_MESSAGE + 1, math.min(part * FIELDS_IN_A_MESSAGE, #fields) do
			local field = fields[index]
			values[#values + 1] = { field.name, written(Mixin.read(actor, field.offset, field.kind), field.kind) }
		end
		send("fields", { id = watched.id, class = watched.class, part = part, parts = parts, values = values })
	end
end

function M.watch(id)
	watched = nil
	local actor = if id ~= 0 then ActorClass.find_any(id) else nil
	if actor then
		local classes = actorClasses[Actors.proc_name(Actors.proc_of(actor))] or ANY_ACTOR
		watched = { id = id, class = classes[1], fields = {} }
		for _, class in ipairs(classes) do
			local fields = fieldsOf(class, "", 0)
			table.move(fields, 1, #fields, #watched.fields + 1, watched.fields)
		end
		if #watched.fields == 0 then
			watched.fields = fieldsOf(ANY_ACTOR[1], "", 0)
		end
	end
end

function M.set(name, text)
	for _, field in ipairs(watched and watched.fields or {}) do
		if field.name == name then
			local value = if field.kind == "bool" then text == "true" else tonumber(text)
			if value == nil then
				error(name .. " takes a number", 0)
			end
			Mixin.write(ActorList.need(watched.id), field.offset, field.kind, value)
			return
		end
	end
	error("the actor has no " .. name, 0)
end

return M
