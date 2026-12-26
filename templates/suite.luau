--!nocheck
local Player = require("Courage.Player")
local Test = require("stagekit_test")

local RESULT_EVERY = 0.05
local MOST_SAID = 4000

local M = {}
local owner, ownerId = nil, nil
local number = nil
local runner = nil
local hasBegun = false
local results = {}
local turn = 0
local waited = 0

local function add(result, text)
	local said = if result.said == "" then text else result.said .. "\n" .. text
	result.said = said:sub(1, MOST_SAID)
end

local heard = {}

function heard.start()
	table.insert(results, { suite = number, test = #results, state = "running", said = "" })
end

function heard.say(result, message)
	add(result, message.text)
end

function heard.photo(result, message)
	add(result, "no picture of " .. message.photo .. ", stagekit run --shots takes it")
end

function heard.pass(result, message)
	result.state, result.seconds = "passed", message.seconds
end

function heard.fail(result, message)
	result.state, result.seconds, result.problem = "failed", message.seconds, message.problem:sub(1, MOST_SAID)
end

local function tell(message)
	heard[message.kind](results[#results], message)
end

function M.setup(mod, id)
	owner, ownerId = mod, id
end

function M.start(suite, tests)
	if runner then
		runner:stop()
	end
	Test.setup(owner, ownerId)
	number, results, turn, hasBegun = suite, {}, 0, false
	for _, test in ipairs(tests) do
		test.load = function()
			return require(test.module)
		end
	end
	runner = Test.runner(tests, tell)
end

function M.stop()
	if runner then
		runner:stop()
	end
	runner, results = nil, {}
end

function M.update(delta, send)
	hasBegun = hasBegun or Player.get_position() ~= nil
	if runner and hasBegun and not runner:advance(delta) then
		runner = nil
	end
	waited += delta
	if #results > 0 and waited > RESULT_EVERY then
		waited = 0
		turn = turn % #results + 1
		send("suite", results[turn])
		if turn ~= #results then
			send("suite", results[#results])
		end
	end
end

return M
