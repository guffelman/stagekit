--!nocheck
local Events = require("Petrichor.Events")
local Json = require("Petrichor.Json")
local Log = require("Petrichor.Log")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Net = require("Petrichor.Net")
local Player = require("Courage.Player")
local World = require("Courage.World")
local Console = require("stagekit_console")
local Doing = require("stagekit_doing")
local Edits = require("stagekit_edits")
local Flow = require("stagekit_flow")
local Freeze = require("stagekit_freeze")
local Looks = require("stagekit_looks")
local Menu = require("stagekit_menu")
local PlayerSave = require("stagekit_player")
local Profile = require("stagekit_profile")
local Record = require("stagekit_record")
local Report = require("stagekit_report")
local Shapes = require("stagekit_shapes")
local Sounds = require("stagekit_sounds")
local Suite = require("stagekit_suite")
local Tests = require("stagekit_tests")
local Travel = require("stagekit_travel")
local Watch = require("stagekit_watch")
local makePlayerSpace = require("stagekit_player_space")

local MOD_ID = @mod@
local PORT = @port@
local KEY = @key@
local START = @start@

local HELLO_EVERY = 0.5
local SILENCE = 3
local REPLIES_KEPT = 256
local LARGEST_MESSAGE = 65536
local LARGEST_ANSWER = 9000
local ROOM_PATH = "_Z17dPath_GetRoomPathii"
local PATH_POINT = "_Z12dPath_GetPntPK5dPathi"
local CAMERA_HOOKS = { "view_setup", "camera_draw" }
local EYE, FIELD_OF_VIEW = Memory.offsetIn("view_class", "lookat"), Memory.offsetIn("view_class", "fovy")
local TARGET = EYE + 12

local M = mod(MOD_ID)
local socket = nil
local session = nil
local silent = math.huge
local waited = {}
local view = nil
local lastJob = 0
local replies = {}

local function send(kind, message)
	message.key, message.session, message.kind = KEY, session, kind
	Net.udp_send_data(socket, Json.encode(message))
end

local function report(problem)
	if problem then
		send("problem", { text = problem })
	end
end

local jobs = {
	replace = Edits.replace,
	move = Edits.move,
	link = Edits.link,
	add = Edits.add,
	remove = Edits.remove,
	transform = PlayerSave.transform,
}

function jobs.go(job)
	Freeze.set(false)
	Travel.go(job)
end

function jobs.time(job)
	Travel.setTime(job.time)
	Freeze.stepSky()
end

function jobs.camera(job)
	view = job.eye and job or nil
end

function jobs.number(job)
	PlayerSave.setNumber(job.name, job.value)
end

function jobs.flag(job)
	Memory.setEvent(job.flag, job.on)
end

function jobs.switch(job)
	PlayerSave.setStageBit({ kind = "switch", number = job.number, on = job.on }, job.room)
end

function jobs.watch(job)
	Watch.watch(job.id)
end

function jobs.field(job)
	Watch.set(job.name, job.value)
end

function jobs.point(job)
	local path = Mixin.call(ROOM_PATH, { "i32", "i32" }, { job.path, job.room })
	if not path then
		error("the game has not loaded the room of this path", 0)
	end
	local point = Mixin.call(PATH_POINT, { "ptr", "i32" }, { path, job.point })
	for index, value in ipairs(job.values) do
		Mixin.write(point, index - 1, "u8", value)
	end
	for axis, value in ipairs(job.position) do
		Mixin.write(point, axis * 4, "f32", value)
	end
end

function jobs.item(job)
	PlayerSave.setItem(job.slot, job.item)
end

function jobs.memory()
	return PlayerSave.readMemory()
end

function jobs.textures()
	Menu.ask("textures")
end

function jobs.settings()
	Menu.ask("settings")
end

function jobs.setting(job)
	Menu.ask("setting", job.id, job.value)
end

function jobs.freeze(job)
	Freeze.set(job.on)
end

function jobs.profile(job)
	Profile.set(job.on)
end

function jobs.sound(job)
	Sounds.play(job.number)
end

function jobs.flowPause(job)
	Flow.pause(job.at)
end

function jobs.flowForce(job)
	Flow.force(job.first, job.last)
end

function jobs.flowTry(job)
	Flow.try(job.script, job.method, job.given)
end

function jobs.advance()
	Freeze.advance()
end

function jobs.scriptValue(job)
	Watch.setScriptValue(job.id, job.script, job.name, job.value)
end

function jobs.test(job)
	Tests.run(job.script, job.names)
end

function jobs.suite(job)
	Freeze.set(false)
	Suite.start(job.number, require(job.list))
end

function jobs.stopSuite()
	Suite.stop()
end

function jobs.record()
	Record.start()
end

function jobs.stopRecord()
	Menu.sendText(send, "recording", Record.stop())
end

function jobs.run(job)
	return Console.run(job.name)
end

local function reply(number)
	local kept = replies[number % REPLIES_KEPT]
	if kept and kept[2] == number then
		send(kept[1], { job = number, result = kept[3] })
	end
end

local function sendable(result)
	local ok, text = pcall(Json.encode, result)
	return ok and #text <= LARGEST_ANSWER and utf8.len(result) ~= nil
end

local function answer(job, ok, result)
	if job.session == session then
		result = result and tostring(result) or nil
		if result and not sendable(result) then
			ok, result = false, "the answer is too long or is not text, so it cannot be shown"
		end
		replies[job.job % REPLIES_KEPT] = { ok and "done" or "failed", job.job, result }
		reply(job.job)
	end
end

local function run(job)
	if job.job ~= lastJob + 1 then
		reply(job.job)
		return
	end
	lastJob = job.job
	local ok, result = pcall(jobs[job.what], job)
	if result ~= Edits.LATER then
		answer(job, ok, result)
	end
end

local function begin(newSession)
	session, lastJob, replies = newSession, 0, {}
	Report.forgetActors()
	Flow.forget()
end

local function receive()
	for _, text in ipairs(Net.udp_recv_nonblock(socket, LARGEST_MESSAGE)) do
		local ok, message = pcall(Json.decode, text)
		if ok and type(message) == "table" and message.key == KEY then
			if message.session ~= session then
				begin(message.session)
			end
			silent = 0
			if message.job and jobs[message.what] then
				run(message)
			end
		end
	end
end

local function onPause(reason)
	if silent <= SILENCE then
		Freeze.ask(reason)
	end
end

local function onPace(pace)
	pace.delta = Freeze.pace(pace.delta)
end

local function release()
	view = nil
	Freeze.set(false)
	Profile.set(false)
	Suite.stop()
end

local function aim()
	if view then
		local camera = Mixin.arg(0, "ptr")
		Memory.writePoint(camera, EYE, view.eye)
		Memory.writePoint(camera, TARGET, view.target)
		Mixin.write(camera, FIELD_OF_VIEW, "f32", view.fovy)
	end
end

local function onLoad()
	Looks.forgetSources()
	Edits.forget()
	Report.forgetActors()
	Shapes.forgetView()
	if Travel.arrive() then
		send("arrived", {})
	end
end

local ALWAYS = {
	{ every = 1, run = Doing.greet },
	{ every = 1 / 30, run = Report.state },
	{ every = 2, run = Looks.forgetSources },
	{ every = 2, run = Flow.forget },
	{ every = 0.1, run = function() Flow.send(send, Freeze.isOn()) end },
}
local IN_THE_WORLD = {
	{ every = 1 / 15, run = Report.actors },
	{ every = 0.1, run = Report.player },
	{ every = 0.2, run = Report.flags },
	{ every = 2, run = Report.repeatAll },
	{ every = 0.1, run = function() Watch.send(send) end },
	{ every = 0.2, run = function() Tests.send(send) end },
}
local GREETING = {
	{ every = HELLO_EVERY, run = function() send("hello", {}) end },
}

local function runDue(tasks, delta)
	for _, task in ipairs(tasks) do
		waited[task] = (waited[task] or 0) + delta
		if waited[task] >= task.every then
			waited[task] = 0
			task.run()
		end
	end
end

function M:init()
	socket = Net.udp_open()
	local problem = Net.udp_connect(socket, "127.0.0.1", PORT)
	if problem then
		Log.err(MOD_ID, problem)
	end
	Events.on("scene_load", onLoad)
	Events.on("stagekit:pause", onPause)
	Events.on("stagekit:pace", onPace)
	Menu.setup(MOD_ID, send)
	makePlayerSpace(MOD_ID)
	Edits.setup(self, MOD_ID)
	Doing.setup(MOD_ID, send)
	Flow.setup()
	Freeze.setup(MOD_ID)
	Profile.setup(MOD_ID)
	Looks.setup(self, socket, KEY)
	PlayerSave.setup(MOD_ID)
	Report.setup(send)
	Sounds.setup(MOD_ID)
	Suite.setup(self, MOD_ID)
	Record.setup(self, MOD_ID)
	local drawsShapes, problem = pcall(Shapes.setup, MOD_ID)
	if not drawsShapes then
		Log.err(MOD_ID, "scripts cannot draw in this game: " .. tostring(problem))
	end
	Travel.setup(self, MOD_ID, START)
	Watch.watch(0)
	for _, symbol in ipairs(CAMERA_HOOKS) do
		self:before(symbol, aim)
	end
end

function M:shutdown()
	Events.off("scene_load", onLoad)
	Events.off("stagekit:pause", onPause)
	Events.off("stagekit:pace", onPace)
	Flow.shutdown()
	release()
	Edits.undo()
end

function M:tick(delta)
	Freeze.tick()
	silent += delta
	receive()
	Looks.listen(silent <= SILENCE)
	if silent > SILENCE then
		Doing.stop()
		if view or Freeze.isOn() or Profile.isOn() then
			release()
		end
		runDue(GREETING, delta)
		return
	end
	Edits.update(delta, answer)
	report(Travel.update())
	Looks.send()
	Profile.update(delta, send)
	Suite.update(delta, send)
	runDue(ALWAYS, delta)
	if World.current_layer() and Player.actor() then
		report(PlayerSave.update(delta))
		runDue(IN_THE_WORLD, delta)
	end
end

return M
