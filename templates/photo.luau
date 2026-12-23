local Native = require("Augment.Native")

local ROOM = @room@
local SPAWN = @spawn@
local TIME = @clock@
local ROUTE = @route@
local VIEWS = @views@
local SETTLE = 4
local AIM = 1.2
local HOLD = 1.6
local TIMEOUT = 20
local REACH = 70
local CAMERA_HOOKS = { "view_setup", "camera_draw" }
local DRAW_HUD = "dMeter2_Draw"

local index = 0
local goal = 1

local function check(ok, reason)
	if not ok then
		report("fail", phase .. ": " .. tostring(reason))
		advance("done")
	end
	return ok
end

local steps = {}

function steps.title()
	if clock < 2 or not Player.get_position() then
		return
	end
	if check(openStart()) then
		advance("start")
	end
end

function steps.start()
	if loads > 0 and clock > 3 and Player.get_position() then
		advance("warp")
	end
end

function steps.warp()
	if warp(SPAWN, ROOM) then
		advance("travel")
	end
end

function steps.travel()
	if loads > 0 and World.current_stage() == STAGE and Player.get_position() and clock > SETTLE then
		loads = 0
		if check(setTime(TIME)) then
			advance(ROUTE[1] and "walk" or "next")
		end
	end
end

function steps.walk()
	local x, y, z = Player.get_position()
	if not check(loads == 0 and x ~= nil, "Link left the stage on the way to point " .. goal) then
		return
	end
	local point = ROUTE[goal]
	local dx, dz = point.x - x, point.z - z
	if dx * dx + dz * dz < REACH * REACH then
		report("reached", goal, string.format("%.0f %.0f %.0f", x, y, z))
		goal += 1
		clock = 0
	else
		heading = math.floor(math.atan2(dx, dz) * 32767 / math.pi)
		check(clock < TIMEOUT - 1, string.format("Link is stuck at %.0f %.0f %.0f before point %d", x, y, z, goal))
	end
	if not ROUTE[goal] then
		heading = nil
		advance("next")
	end
end

function steps.next()
	index += 1
	if not VIEWS[index] then
		report("done")
		advance("done")
	elseif check(setTime(VIEWS[index].clock)) then
		advance("aim")
	end
end

function steps.aim()
	if clock > AIM then
		report("view", index)
		advance("hold")
	end
end

function steps.hold()
	if clock > HOLD then
		advance("next")
	end
end

function steps.done() end

local offsets = {}
for _, field in ipairs(Native.fields("view_class")) do
	offsets[field.name] = field.offset
end

local function writePoint(camera, offset, point)
	Mixin.write(camera, offset, "f32", point.x)
	Mixin.write(camera, offset + 4, "f32", point.y)
	Mixin.write(camera, offset + 8, "f32", point.z)
end

local function aim()
	local view = VIEWS[index]
	if not view then
		return
	end
	local camera = Mixin.arg(0, "ptr")
	writePoint(camera, offsets.lookat, view.eye)
	writePoint(camera, offsets.lookat + 12, view.target)
	Mixin.write(camera, offsets.fovy, "f32", view.degrees)
end

function M:init()
	Events.on("scene_load", onLoad)
	for _, symbol in ipairs(CAMERA_HOOKS) do
		self:before(symbol, aim)
	end
	self:after("daAlink_c_setStickData", function(ctx)
		steer(ctx.self)
	end)
	self:before(DRAW_HUD, function(ctx)
		ctx.cancelled = true
	end)
end

function M:shutdown()
	Events.off("scene_load", onLoad)
end

function M:tick(delta)
	clock += delta
	if phase ~= "done" and phase ~= "title" and clock > TIMEOUT then
		check(false, "nothing happened in " .. tostring(World.current_stage()))
	end
	steps[phase]()
end

return M
