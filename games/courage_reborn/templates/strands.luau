--!nocheck
local DOWN = vector.create(0, -1, 0)
local LOST, HOLD, FLUTTER, TINY = 3, 0.94, 0.11, 0.001
local DRAG = 0.25

local Strands = {
	CLOTH = { firm = 0.22, keeps = 0.86, weight = 1.1, first = 0.3, bend = 0.82, gust = 0.012, follows = 0, quickest = 0.95 },
	HAIR = { firm = 0.16, keeps = 0.8, weight = 1.6, first = 0.77, bend = 0.97, gust = 0.006, follows = 0.8, quickest = 0.985 },
}

function Strands.new(kind, depth, phase, chain)
	return {
		kind = kind,
		firm = kind.firm / (1 + depth),
		gust = kind.gust / (1 + depth),
		widest = if depth == 0 then kind.first else kind.bend,
		clock = phase,
		near = chain or {},
	}
end

local function keepNear(strand, goal, guards)
	for index, guard in ipairs(guards) do
		local far = vector.magnitude(goal - guard) * HOLD
		strand.near[index] = math.min(strand.near[index] or far, far)
	end
end

local function pushedOut(at, near, guards)
	for index, guard in ipairs(guards) do
		local out = at - guard
		local far = vector.magnitude(out)
		if far < near[index] and far > TINY then
			at = guard + out * (near[index] / far)
		end
	end
	return at
end

local function limited(aim, way, widest)
	local bend = vector.dot(aim, way)
	if bend >= widest then
		return aim
	end
	local aside = aim - way * bend
	local size = vector.magnitude(aside)
	if size < TINY then
		return way
	end
	return way * widest + aside * (math.sqrt(1 - widest * widest) / size)
end

local function swung(before, now, quickest)
	return if vector.dot(before, now) < quickest then limited(now, before, quickest) else now
end

local function follow(strand, goal)
	local moved = (goal - strand.goal) * strand.kind.follows
	strand.tip += moved
	strand.last += moved
end

function Strands.aim(strand, root, way, long, wind, guards)
	local kind = strand.kind
	way = vector.normalize(way)
	local goal = root + way * long
	if strand.tip == nil or vector.magnitude(strand.tip - goal) > long * LOST then
		strand.tip, strand.last, strand.goal, strand.aim = goal, goal, goal, way
		keepNear(strand, goal, guards)
	end
	follow(strand, goal)
	local tip = strand.tip
	strand.clock += FLUTTER
	local breeze = wind * long * strand.gust * (1 + math.sin(strand.clock))
	local speed = (tip - strand.last) * kind.keeps
	local fast = vector.magnitude(speed) / long
	speed /= 1 + math.max(0, fast - DRAG)
	local moved = tip + speed + DOWN * kind.weight + breeze
	moved = pushedOut(moved + (goal - moved) * strand.firm, strand.near, guards)
	local aim = limited(swung(strand.aim, vector.normalize(moved - root), kind.quickest), way, strand.widest)
	strand.last, strand.tip, strand.goal, strand.aim = tip, root + aim * long, goal, aim
	return aim
end

function Strands.hold(strand, root)
	return vector.normalize(strand.tip - root)
end

return Strands
