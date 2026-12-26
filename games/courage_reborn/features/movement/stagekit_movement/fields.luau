local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")

local SLOT = Mixin.cstr("address!")

local M = {}

function M.of(struct)
	local found = {}
	for _, field in ipairs(Native.fields(struct)) do
		found[field.name] = field.offset
	end
	return found
end

function M.pointer(base, offset)
	if not base or Native.read(base, offset, "u64") == 0 then
		return nil
	end
	return Native.read(base, offset, "ptr")
end

function M.address(pointer)
	Mixin.write(SLOT, 0, "ptr", pointer)
	return Mixin.read(SLOT, 0, "u64")
end

function M.point(base, offset)
	return vector.create(
		Native.read(base, offset, "f32"),
		Native.read(base, offset + 4, "f32"),
		Native.read(base, offset + 8, "f32")
	)
end

function M.place(matrix, offset)
	return vector.create(
		Native.read(matrix, offset + 12, "f32"),
		Native.read(matrix, offset + 28, "f32"),
		Native.read(matrix, offset + 44, "f32")
	)
end

return M
