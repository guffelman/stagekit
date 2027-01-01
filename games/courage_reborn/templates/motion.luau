--!nocheck
local ActorClass = require("Courage.ActorClass")
local ActorList = require("stagekit_actor_list")
local Clock = require("stagekit_clock")
local Hook = require("Augment.Hook")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Model = require("Courage.Model")
local Player = require("Courage.Player")

local LOOK_AGAIN = 10
local PLAYER, ENEMY, PERSON = 1, 2, 4
local ALIVE = { [PLAYER] = true, [ENEMY] = true, [PERSON] = true }
local FASTEST = 120
local TALLEST = 150
local LOWEST = -1e8
local LIFT = vector.create(0, 60, 0)
local STEEPEST = 40
local TURN = 0.2
local AROUND = { 0, 0.8, -0.8, 1.6, -1.6 }
local WIND, WIND_POWER = "_Z17dKyw_get_wind_vecv", "_Z17dKyw_get_wind_powv"
local CHECK_GROUND, CHECK_WATER = "_ZN11fopAcM_gc_c8gndCheckEPK4cXyz", "_Z16fopAcM_getWaterYPK4cXyzPf"
local DRAW_ACTOR, DRAW_MODEL = "_Z16fpcLf_DrawMethodP21leafdraw_method_classPv", "_Z20mDoExt_modelUpdateDLP8J3DModel"
local CHECK_LINE = "_ZN11fopAcM_lc_c9lineCheckEPK4cXyzS2_PK10fopAc_ac_c"
local GROUND_CROSS = "_ZN4cBgS11GroundCrossEP11cBgS_GndChk"
local LINE_CROSS, FACE_OF = "_ZN4cBgS9LineCrossEP11cBgS_LinChk", "_ZNK4cBgS9GetTriPlaERK13cBgS_PolyInfoP8cM3dGPla"
local LINE = Memory.offsetIn("cBgS_LinChk", "mLin")
local CROSSING, POLYGON = LINE + Memory.offsetIn("cM3dGLin", "mEnd"), LINE - 32
local FACE, FACING = Mixin.cstr("room for a whole plane."), Memory.offsetIn("cM3dGPla", "mNormal")
local POINT, GOAL, HEIGHT = Mixin.cstr("twelve bytes"), Mixin.cstr("twelve more."), Mixin.cstr("four")

local M = { STEP = Clock.BEAT, PLAYER = PLAYER, ENEMY = ENEMY, PERSON = PERSON }
local ground, groundHook, asking = nil, nil, false
local line, lineHook = nil, nil

function M.spotOf(view)
	local at = view.current.pos
	return vector.create(at.x, at.y, at.z)
end

function M.flat(way)
	return vector.create(way.x, 0, way.z)
end

local bodies, places = {}, {}
local poses, drawing = {}, nil
local clock, seconds, seen = 0, 0, -1

local function lookAround()
	bodies = {}
	local now = {}
	local function see(actor)
		local view = Hook.View("fopAc_ac_c", actor)
		local id = ActorClass.id_of(actor)
		local at = M.spotOf(view)
		local before = places[id]
		local moved = before and vector.magnitude(at - before) > 1
		if ALIVE[view.group] or moved then
			table.insert(bodies, { id = id, group = view.group, at = at, speed = vector.zero })
		end
		now[id] = at
	end
	see(Player.actor())
	ActorList.each(see)
	places = now
end

local function follow()
	for index = #bodies, 1, -1 do
		local body = bodies[index]
		local actor = ActorClass.find_any(body.id)
		if actor then
			local now = M.spotOf(Hook.View("fopAc_ac_c", actor))
			body.speed = now - body.at
			if vector.magnitude(body.speed) > FASTEST then
				body.speed = vector.zero
			end
			body.at = now
		else
			table.remove(bodies, index)
		end
	end
end

Clock.onStep(function()
	seconds += Clock.step * Clock.BEAT
	if Clock.isBeat then
		clock += 1
	end
end)

function M.time()
	return seconds
end

function M.bodies()
	if seen ~= clock and Player.actor() then
		seen = clock
		if clock % LOOK_AGAIN == 0 then
			lookAround()
		else
			follow()
		end
	end
	return bodies
end

function M.near(at, reach, visit)
	for _, body in ipairs(M.bodies()) do
		local away = at - body.at
		local flat = M.flat(away)
		local distance = vector.magnitude(flat)
		if distance < reach and distance > 0.01 and math.abs(away.y) < reach + TALLEST then
			visit(body, flat / distance, 1 - distance / reach)
		end
	end
end

function M.spring(value, speed, target, pull, drag, step)
	step = step or M.STEP
	speed += ((target - value) * pull - speed * drag) * step
	return value + speed * step, speed
end

function M.limit(value, most)
	local size = vector.magnitude(value)
	return if size > most then value * (most / size) else value
end

local function readMatrix(matrix)
	local out = table.create(12)
	for index = 1, 12 do
		out[index] = Mixin.read(matrix, (index - 1) * 4, "f32")
	end
	return out
end

local function writeMatrix(matrix, values)
	for index, value in ipairs(values) do
		Mixin.write(matrix, (index - 1) * 4, "f32", value)
	end
end

local function leaned(from, pose)
	local turn = vector.magnitude(pose.lean)
	local axis = if turn > 0.0001 then vector.create(pose.lean.z, 0, -pose.lean.x) / turn else vector.create(1, 0, 0)
	local c, s = math.cos(turn), math.sin(turn)
	local function turned(point)
		return point * c + vector.cross(axis, point) * s + axis * (vector.dot(axis, point) * (1 - c))
	end
	local wide = 1 / math.sqrt(pose.stretch)
	local up = vector.create(0, pose.pivot, 0)
	local at = vector.create(from[4], from[8], from[12]) + up - turned(up)
	local out = table.create(12)
	for column = 1, 3 do
		local side = turned(vector.create(from[column] * wide, from[column + 4] * pose.stretch, from[column + 8] * wide))
		out[column], out[column + 4], out[column + 8] = side.x, side.y, side.z
	end
	out[4], out[8], out[12] = at.x, at.y, at.z
	return out
end

local function startDrawing()
	if next(poses) then
		local id = ActorClass.id_of(Mixin.arg(1, "ptr"))
		drawing = poses[id]
		if drawing and clock - drawing.clock > 1 then
			poses[id], drawing = nil, nil
		end
	end
end

local function bend()
	if drawing then
		drawing.matrix = Model.base_mtx(Mixin.arg(0, "ptr"))
		drawing.from = readMatrix(drawing.matrix)
		writeMatrix(drawing.matrix, leaned(drawing.from, drawing))
	end
end

local function straighten()
	if drawing and drawing.matrix then
		writeMatrix(drawing.matrix, drawing.from)
		drawing.matrix = nil
	end
end

local function endDrawing()
	drawing = nil
end

function M.lean(actor, lean, stretch, pivot)
	poses[ActorClass.id_of(actor)] = { lean = lean, stretch = stretch or 1, pivot = pivot or 0, clock = clock }
end

function M.wind()
	local way = Mixin.call(WIND, {}, {})
	local power = Mixin.call(WIND_POWER, {}, {})
	return vector.create(Mixin.read(way, 0, "f32"), 0, Mixin.read(way, 8, "f32")) * power
end

function M.start(owner)
	groundHook = Mixin.register(GROUND_CROSS, "before", function(ctx)
		if asking then
			ground = { world = ctx.self, check = Mixin.arg(0, "ptr"), place = Memory.offsetIn("cBgS_GndChk", "m_pos") }
		end
	end, 0, owner)
	lineHook = Mixin.register(LINE_CROSS, "before", function(ctx)
		if asking then
			line = { world = ctx.self, check = Mixin.arg(0, "ptr") }
		end
	end, 0, owner)
	Mixin.register(DRAW_ACTOR, "before", startDrawing, 0, owner)
	Mixin.register(DRAW_ACTOR, "after", endDrawing, 0, owner)
	Mixin.register(DRAW_MODEL, "before", bend, 0, owner)
	Mixin.register(DRAW_MODEL, "after", straighten, 0, owner)
end

local function findGround()
	asking = true
	Memory.writePoint(POINT, 0, { 0, 0, 0 })
	Mixin.call(CHECK_GROUND, { "ptr", "ptr" }, { POINT, POINT })
	asking = false
	Mixin.unregister(groundHook)
end

function M.ground(at)
	if ground == nil then
		findGround()
	end
	Memory.writePoint(ground.check, ground.place, { at.x, at.y, at.z })
	local height = Mixin.call(GROUND_CROSS, { "ptr", "ptr" }, { ground.world, ground.check })
	return if height > LOWEST then height else nil
end

local function pointAt(memory, offset)
	return vector.create(Mixin.read(memory, offset, "f32"), Mixin.read(memory, offset + 4, "f32"), Mixin.read(memory, offset + 8, "f32"))
end

local function findLine()
	asking = true
	M.isClear(vector.zero, vector.one, Player.actor())
	asking = false
	Mixin.unregister(lineHook)
end

function M.touch(from, to, actor)
	if line == nil then
		findLine()
	end
	if M.isClear(from, to, actor) then
		return nil
	end
	Mixin.call(FACE_OF, { "ptr", "u64", "ptr" }, { line.world, Memory.addressOf(line.check) + POLYGON, FACE })
	return pointAt(line.check, CROSSING), pointAt(FACE, FACING)
end

function M.isClear(from, to, actor)
	Memory.writePoint(POINT, 0, { from.x, from.y, from.z })
	Memory.writePoint(GOAL, 0, { to.x, to.y, to.z })
	local meets, problem = Mixin.call(CHECK_LINE, { "ptr", "ptr", "ptr", "ptr" }, { POINT, GOAL, actor, POINT })
	if meets == nil then
		error(problem, 2)
	end
	return meets == 0
end

function M.water(at)
	Memory.writePoint(POINT, 0, { at.x, at.y, at.z })
	if Mixin.call(CHECK_WATER, { "ptr", "ptr" }, { POINT, HEIGHT }) == 0 then
		return nil
	end
	return Mixin.read(HEIGHT, 0, "f32")
end

function M.angle(radians)
	return (math.floor(radians / math.pi * 32768) + 32768) % 65536 - 32768
end

function M.face(view, way, pace)
	local wanted = M.angle(math.atan2(way.x, way.z))
	local turn = (wanted - view.shape_angle.y + 32768) % 65536 - 32768
	local angle = (math.floor(view.shape_angle.y + turn * pace) + 32768) % 65536 - 32768
	view.shape_angle.y, view.current.angle.y = angle, angle
end

function M.slide(view, move)
	local at = view.current.pos
	local ground = M.ground(M.spotOf(view) + move + LIFT)
	if ground == nil or math.abs(ground - at.y) > STEEPEST then
		return false
	end
	at.x += move.x
	at.y = ground
	at.z += move.z
	return true
end

function M.walk(view, way, pace)
	for _, turn in ipairs(AROUND) do
		local c, s = math.cos(turn), math.sin(turn)
		local side = vector.create(way.x * c + way.z * s, 0, way.z * c - way.x * s)
		if M.slide(view, side * pace) then
			M.face(view, side, TURN)
			return true
		end
	end
	return false
end

return M
