--!nocheck
local Pose = require("stagekit_creature_pose")

local NAME = "^trail%..*%.(%d+)$"
local LONG, PROBES = 6, 12
local LONGEST = 2.3

local Trail = {}
Trail.__index = Trail

function Trail.of(about)
	local ribbons = {}
	for index, joint in ipairs(about.joints) do
		local age = tonumber(string.match(joint.name, NAME))
		if age then
			local ribbon = ribbons[joint.parent] or { ribs = {}, oldest = 1, past = {} }
			ribbons[joint.parent] = ribbon
			ribbon.oldest = math.max(ribbon.oldest, age)
			table.insert(ribbon.ribs, { joint = index, age = age })
		end
	end
	return setmetatable({ ribbons = ribbons }, Trail)
end

local function remember(past, held)
	table.insert(past, 1, held)
	past[LONG + 2] = nil
end

local function heldAt(past, age)
	local whole = math.min(math.floor(age), #past - 1)
	local now, before = past[whole + 1], past[whole + 2]
	return if before then Pose.between(now, before, age - whole) else now
end

local function swept(past, from, to)
	local path = { { age = from, turn = 0, held = heldAt(past, from) } }
	for probe = 1, PROBES do
		local last = path[#path]
		local age = from + (to - from) * probe / PROBES
		local held = heldAt(past, age)
		table.insert(path, { age = age, turn = last.turn + Pose.angle(last.held, held), held = held })
	end
	return path
end

local function ageAfter(path, turn)
	for index = 2, #path do
		local newer, older = path[index - 1], path[index]
		if older.turn >= turn and older.turn > newer.turn then
			return newer.age + (older.age - newer.age) * (turn - newer.turn) / (older.turn - newer.turn)
		end
	end
	return path[#path].age
end

local function lay(ribbon, model, from, to)
	local path = swept(ribbon.past, from, to)
	local long = math.min(path[#path].turn, LONGEST)
	for _, rib in ipairs(ribbon.ribs) do
		Pose.putJoint(model, rib.joint, heldAt(ribbon.past, ageAfter(path, long * rib.age / ribbon.oldest)))
	end
end

local function fold(ribbon, model, held)
	for _, rib in ipairs(ribbon.ribs) do
		Pose.putJoint(model, rib.joint, { v = held.v, w = held.w, place = held.place, scale = vector.zero })
	end
end

function Trail:place(model, joints, swing, isShown)
	for weapon, ribbon in pairs(self.ribbons) do
		remember(ribbon.past, joints[weapon])
		local from = swing and swing.over or 0
		local to = if swing then math.min(swing.age, LONG) else 0
		if to > from and isShown(weapon) then
			lay(ribbon, model, from, to)
		else
			fold(ribbon, model, joints[weapon])
		end
	end
end

return Trail
