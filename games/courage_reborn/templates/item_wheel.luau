--!nocheck
local SLOTS, EMPTY = 24, 0xFF

local M = { SLOTS = SLOTS, EMPTY = EMPTY }
local held = {}
local order, bySlot = {}, {}

local function arrange()
	order, bySlot = {}, {}
	for _, own in pairs(held) do
		for _, item in ipairs(own.items) do
			if bySlot[item.slot] == nil then
				bySlot[item.slot] = { slot = item.slot, number = item.number, key = item.key, has = own.has }
				table.insert(order, bySlot[item.slot])
			end
		end
	end
	table.sort(order, function(a, b)
		return a.slot < b.slot
	end)
end

function M.hold(owner, items, has)
	held[owner] = { items = items, has = has }
	arrange()
end

function M.drop(owner)
	held[owner] = nil
	arrange()
end

function M.itemAt(slot)
	local item = bySlot[slot]
	if item == nil then
		return nil
	end
	return if item.has(item.key) then item.number else EMPTY
end

function M.slotAfter(taken, at)
	local left = at - taken
	for _, item in ipairs(order) do
		if item.has(item.key) then
			if left == 0 then
				return item.slot
			end
			left -= 1
		end
	end
	return EMPTY
end

return M
