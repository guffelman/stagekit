local Native = require("Augment.Native")

local M = {}

local function cell(matrix, row, column)
	return Native.read(matrix, (row * 4 + column) * 4, "f32")
end

function M.read(matrix)
	local xx, yy, zz = cell(matrix, 0, 0), cell(matrix, 1, 1), cell(matrix, 2, 2)
	local place = vector.create(cell(matrix, 0, 3), cell(matrix, 1, 3), cell(matrix, 2, 3))
	local x = math.sqrt(math.max(0, 1 + xx - yy - zz)) / 2
	local y = math.sqrt(math.max(0, 1 - xx + yy - zz)) / 2
	local z = math.sqrt(math.max(0, 1 - xx - yy + zz)) / 2
	local w = math.sqrt(math.max(0, 1 + xx + yy + zz)) / 2
	if w > 0.05 then
		x = (cell(matrix, 2, 1) - cell(matrix, 1, 2)) / (4 * w)
		y = (cell(matrix, 0, 2) - cell(matrix, 2, 0)) / (4 * w)
		z = (cell(matrix, 1, 0) - cell(matrix, 0, 1)) / (4 * w)
	elseif x >= y and x >= z then
		y = (cell(matrix, 0, 1) + cell(matrix, 1, 0)) / (4 * x)
		z = (cell(matrix, 0, 2) + cell(matrix, 2, 0)) / (4 * x)
	elseif y >= z then
		x = (cell(matrix, 0, 1) + cell(matrix, 1, 0)) / (4 * y)
		z = (cell(matrix, 1, 2) + cell(matrix, 2, 1)) / (4 * y)
	else
		x = (cell(matrix, 0, 2) + cell(matrix, 2, 0)) / (4 * z)
		y = (cell(matrix, 1, 2) + cell(matrix, 2, 1)) / (4 * z)
	end
	return { v = vector.create(x, y, z), w = w, place = place }
end

function M.between(from, to, share)
	local v, w = to.v, to.w
	local same = vector.dot(from.v, v) + from.w * w
	if same < 0 then
		v, w, same = -v, -w, -same
	end
	local angle = math.acos(math.min(same, 1))
	local a, b = 1 - share, share
	if angle > 0.01 then
		a, b = math.sin(a * angle) / math.sin(angle), math.sin(b * angle) / math.sin(angle)
	end
	return { v = from.v * a + v * b, w = from.w * a + w * b, place = from.place + (to.place - from.place) * share }
end

function M.spun(axis, angle, place)
	return { v = axis * math.sin(angle / 2), w = math.cos(angle / 2), place = place }
end

function M.join(turn, own)
	return {
		v = turn.v * own.w + own.v * turn.w + vector.cross(turn.v, own.v),
		w = turn.w * own.w - vector.dot(turn.v, own.v),
		place = M.point(turn, own.place),
	}
end

function M.undo(turn, way)
	local side = vector.cross(-turn.v, way) * 2
	return way + side * turn.w + vector.cross(-turn.v, side)
end

function M.point(turn, point)
	local side = vector.cross(turn.v, point) * 2
	return turn.place + point + side * turn.w + vector.cross(turn.v, side)
end

function M.write(matrix, turn, size)
	local x, y, z, w = turn.v.x, turn.v.y, turn.v.z, turn.w
	local cells = {
		(1 - 2 * (y * y + z * z)) * size.x, 2 * (x * y - w * z) * size.y, 2 * (x * z + w * y) * size.z, turn.place.x,
		2 * (x * y + w * z) * size.x, (1 - 2 * (x * x + z * z)) * size.y, 2 * (y * z - w * x) * size.z, turn.place.y,
		2 * (x * z - w * y) * size.x, 2 * (y * z + w * x) * size.y, (1 - 2 * (x * x + y * y)) * size.z, turn.place.z,
	}
	for at, value in cells do
		Native.write(matrix, (at - 1) * 4, "f32", value)
	end
end

return M
