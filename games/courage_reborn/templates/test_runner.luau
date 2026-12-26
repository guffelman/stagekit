local Json = require("Petrichor.Json")
local Test = require("stagekit_test")

local TESTS = {
@tests@}
local SETTLE = 1.5
local HEARTBEAT = 5

local sinceTold = 0
local runner

local function tell(message)
	sinceTold = 0
	report("test", Json.encode(message))
end

function steps.start()
	if loads > 0 and clock > SETTLE and Player.get_position() then
		advance("run")
	end
end

function steps.run() end

function steps.done() end

function M:init()
	Events.on("scene_load", onLoad)
	Test.setup(self, MOD_ID)
	runner = Test.runner(TESTS, tell)
end

function M:shutdown()
	Events.off("scene_load", onLoad)
end

function M:tick(delta)
	clock += delta
	sinceTold += delta
	if sinceTold > HEARTBEAT then
		sinceTold = 0
		report("alive", phase)
	end
	if phase == "run" and not runner:advance(delta) then
		report("done")
		advance("done")
	end
	steps[phase]()
end

return M
