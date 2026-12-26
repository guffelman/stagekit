--!nocheck
local Events = require("Petrichor.Events")
local Log = require("Petrichor.Log")
local Mixin = require("Augment.Mixin")
local Memory = require("stagekit_memory")

local RESET = "_ZN6J3DSys8reinitGXEv"
local AFTER_THE_WORLD = "_ZN13mDoGph_gInf_c7bloom_c4drawEv"
local EYE = Memory.offsetIn("view_class", "lookat")
local TO_CAMERA = Memory.offsetIn("view_class", "viewMtx")
local TO_SCREEN = Memory.offsetIn("view_class", "projMtx")

local QUADS, PERSPECTIVE = 0x80, 0
local POSITION, COLOR = 9, 11
local MOST_CORNERS = 8000
local THICKNESS = 0.0015
local BALL_SIDES = 16
local X, Y, Z = vector.create(1, 0, 0), vector.create(0, 1, 0), vector.create(0, 0, 1)
local BALL_RINGS = { { X, Y }, { X, Z }, { Y, Z } }
local COLORS = {
	red = { 255, 70, 70, 255 },
	green = { 90, 230, 110, 255 },
	blue = { 90, 160, 255, 255 },
	yellow = { 255, 215, 70, 255 },
	white = { 255, 255, 255, 255 },
}
local SETUP = {
	{ "GXSetNumChans", { "u8" }, { 1 } },
	{ "GXSetNumTexGens", { "u8" }, { 0 } },
	{ "GXSetTevOrder", { "i32", "i32", "i32", "i32" }, { 0, 0xFF, 0xFF, 4 } },
	{ "GXSetTevOp", { "i32", "i32" }, { 0, 4 } },
	{ "GXSetCullMode", { "i32" }, { 0 } },
	{ "GXSetZMode", { "u8", "i32", "u8" }, { 0, 7, 0 } },
	{ "GXClearVtxDesc", {}, {} },
	{ "GXSetVtxDesc", { "i32", "i32" }, { POSITION, 1 } },
	{ "GXSetVtxDesc", { "i32", "i32" }, { COLOR, 1 } },
	{ "GXSetVtxAttrFmt", { "i32", "i32", "i32", "i32", "u8" }, { 0, POSITION, 1, 4, 0 } },
	{ "GXSetVtxAttrFmt", { "i32", "i32", "i32", "i32", "u8" }, { 0, COLOR, 1, 5, 0 } },
}

local M = {}
local owner = nil
local view = nil

local function addLine(corners, eye, from, to, color)
	local across = vector.cross(to - from, from - eye)
	if vector.magnitude(across) == 0 then
		return
	end
	local side = vector.normalize(across) * THICKNESS
	local first, last = side * vector.magnitude(from - eye), side * vector.magnitude(to - eye)
	for _, spot in ipairs({ from - first, from + first, to + last, to - last }) do
		corners[#corners + 1] = { spot = spot, color = color }
	end
end

local function addBall(corners, eye, center, radius, color)
	for _, ring in ipairs(BALL_RINGS) do
		local last = center + ring[1] * radius
		for step = 1, BALL_SIDES do
			local angle = step / BALL_SIDES * 2 * math.pi
			local spot = center + (ring[1] * math.cos(angle) + ring[2] * math.sin(angle)) * radius
			addLine(corners, eye, last, spot, color)
			last = spot
		end
	end
end

local function cornersOf()
	local corners = {}
	local eye =
		vector.create(Mixin.read(view, EYE, "f32"), Mixin.read(view, EYE + 4, "f32"), Mixin.read(view, EYE + 8, "f32"))
	Events.fire("stagekit:scripts", function(entry)
		for _, shape in ipairs(entry.shapes) do
			local color = COLORS[shape.color] or COLORS.yellow
			if shape.radius then
				addBall(corners, eye, shape.from, shape.radius, color)
			else
				addLine(corners, eye, shape.from, shape.to, color)
			end
		end
	end)
	return corners
end

local function paint(corners)
	local count = math.min(#corners, MOST_CORNERS)
	local address = Memory.addressOf(view)
	Mixin.call(RESET, { "ptr" }, { view })
	for _, step in ipairs(SETUP) do
		Mixin.call(step[1], step[2], step[3])
	end
	Mixin.call("GXSetProjection", { "u64", "i32" }, { address + TO_SCREEN, PERSPECTIVE })
	Mixin.call("GXLoadPosMtxImm", { "u64", "u32" }, { address + TO_CAMERA, 0 })
	Mixin.call("GXBegin", { "i32", "i32", "u16" }, { QUADS, 0, count })
	for index = 1, count do
		local corner = corners[index]
		Mixin.call("GXPosition3f32", { "f32", "f32", "f32" }, { corner.spot.x, corner.spot.y, corner.spot.z })
		Mixin.call("GXColor4u8", { "u8", "u8", "u8", "u8" }, corner.color)
	end
	Mixin.call("GXEnd", {}, {})
	Mixin.call(RESET, { "ptr" }, { view })
end

local function draw()
	local ok, problem = pcall(function()
		local corners = view and cornersOf() or {}
		if #corners > 0 then
			paint(corners)
		end
	end)
	if not ok then
		view = nil
		Log.err(owner, "drawing for scripts stopped: " .. tostring(problem))
	end
end

function M.forgetView()
	view = nil
end

function M.setup(id)
	owner, view = id, nil
	Mixin.register("camera_draw", "before", function()
		view = Mixin.arg(0, "ptr")
	end, 0, owner)
	Mixin.register(AFTER_THE_WORLD, "after", draw, 0, owner)
end

return M
