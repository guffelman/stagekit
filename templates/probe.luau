local TRIPS = @trips@
local TIME = @clock@
local SETTLE = 3
local PAUSE = 1
local TIMEOUT = 20
local DROP = 20
local SET_POSITION = "_ZN9daAlink_c20setPlayerPosAndAngleEPK4cXyzsi"

local index = 1
local sinceStatus = 0
local warpError = "none"
local sound = 0

local function fail(reason)
	report("fail", index, phase .. ": " .. tostring(reason))
	advance("done")
end

local function check(ok, reason)
	if not ok then
		fail(reason)
	end
	return ok
end

local function reportPlace(kind)
	local x, y, z = Player.get_position()
	if clock < SETTLE or not x then
		return false
	end
	local place = string.format("%s %s %.2f %.2f %.2f", World.current_stage(), tostring(World.current_room()), x, y, z)
	report(kind, index, place, sound)
	return true
end

local function moveLink(target, yaw)
	local point = Mixin.cstr(string.pack("<fff", target.x, target.y + DROP, target.z))
	return Mixin.call(SET_POSITION, { "ptr", "ptr", "i16", "i32" }, { Player.actor(), point, yaw, 1 })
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
	if loads > 0 and clock > SETTLE and Player.get_position() then
		report("start", World.current_stage())
		advance("warp")
	end
end

function steps.warp()
	local trip = TRIPS[index]
	if not trip then
		report("done")
		advance("done")
		return
	end
	local ok, reason = warp(trip.spawn, trip.room)
	if ok then
		advance("travel")
	else
		warpError = tostring(reason)
	end
end

function steps.travel()
	if loads > 0 and World.current_stage() == STAGE and Player.get_position() then
		if check(setTime(TIME)) then
			advance("settle")
		end
	end
end

function steps.settle()
	if reportPlace("stand") then
		loads = 0
		advance("look")
	end
end

function steps.look()
	if clock < PAUSE then
		return
	end
	local trip = TRIPS[index]
	if not trip.exit then
		index += 1
		advance("warp")
	elseif check(moveLink(trip.from or trip.exit, trip.yaw or 0)) then
		advance(trip.from and "ready" or "exit")
	end
end

function steps.ready()
	if loads > 0 then
		fail("Link left before walking")
	elseif clock > PAUSE then
		heading = TRIPS[index].yaw
		advance("exit")
	end
end

function steps.exit()
	if loads == 0 then
		return
	end
	heading = nil
	if Player.get_position() then
		advance("arrive")
	end
end

function steps.arrive()
	if reportPlace("leave") then
		advance("left")
	end
end

function steps.left()
	if clock > PAUSE then
		index += 1
		advance("warp")
	end
end

function steps.done() end

function M:init()
	Events.on("scene_load", onLoad)
	self:after("daAlink_c_setStickData", function(ctx)
		sound = ctx.self.mPolySound
		steer(ctx.self)
	end)
end

function M:shutdown()
	Events.off("scene_load", onLoad)
end

function M:tick(delta)
	clock += delta
	sinceStatus += delta
	if sinceStatus > 5 then
		sinceStatus = 0
		local x, y, z = Player.get_position()
		local position = x and string.format("%.0f %.0f %.0f", x, y, z) or "nowhere"
		report("status", index, phase, tostring(World.current_stage()), tostring(World.current_room()), position, warpError)
	end
	if phase ~= "done" and phase ~= "title" and clock > TIMEOUT then
		fail("nothing happened, last refusal: " .. warpError)
	end
	steps[phase]()
end

return M
