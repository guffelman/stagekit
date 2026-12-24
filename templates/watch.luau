--!nocheck
local ActorClass = require("Courage.ActorClass")
local Actors = require("Courage.Actors")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local ActorList = require("stagekit_actor_list")
local actorClasses = require("stagekit_actor_classes")

local ANY_ACTOR = { "fopAc_ac_c" }
local SIZES = { bool = 1, u8 = 1, i8 = 1, u16 = 2, i16 = 2, u32 = 4, i32 = 4, f32 = 4, f64 = 8 }
local FRACTIONS = { f32 = true, f64 = true }
local FIELDS_IN_A_MESSAGE = 120
local LONGEST_ARRAY, LARGEST_PART = 8, 12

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

function M.send(send)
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
	if id ~= 0 then
		local classes = actorClasses[Actors.proc_name(Actors.proc_of(ActorList.need(id)))] or ANY_ACTOR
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
