--!nocheck
local DOWN = vector.create(0, -1, 0)
local LOST, HOLD, FLUTTER = 3, 0.94, 0.11

local Strands = {
	CLOTH = { firm = 0.34, keeps = 0.86, widest = 0.62, fall = 0.9, gust = 0.012 },
	HAIR = { firm = 0.13, keeps = 0.91, widest = 0, fall = 0.5, gust = 0.006 },
}

function Strands.new(kind, depth, phase)
	return { kind = kind, firm = kind.firm / (1 + depth), gust = kind.gust / (1 + depth), clock = phase }
end

local function pushedOut(at, goal, guards)
	for _, guard in ipairs(guards) do
		local near, out = vector.magnitude(goal - guard) * HOLD, at - guard
		if vector.magnitude(out) < near then
			at = guard + vector.normalize(out) * near
		end
	end
	return at
end

local function limited(aim, rest, widest)
	local bend = vector.dot(aim, rest)
	if bend >= widest then
		return aim
	end
	local aside = vector.normalize(aim - rest * bend)
	return rest * widest + aside * math.sqrt(1 - widest * widest)
end

function Strands.aim(strand, root, way, long, wind, guards)
	local kind = strand.kind
	local rest = vector.normalize(way + DOWN * kind.fall)
	local goal = root + rest * long
	local tip = strand.tip
	if tip == nil or vector.magnitude(tip - goal) > long * LOST then
		tip, strand.last = goal, goal
	end
	strand.clock += FLUTTER
	local moved = tip + (tip - strand.last) * kind.keeps + wind * long * strand.gust * (1 + math.sin(strand.clock))
	moved = pushedOut(moved + (goal - moved) * strand.firm, goal, guards)
	local aim = limited(vector.normalize(moved - root), rest, kind.widest)
	strand.last, strand.tip = tip, root + aim * long
	return aim
end

function Strands.hold(strand, root)
	return vector.normalize(strand.tip - root)
end

return Strands
