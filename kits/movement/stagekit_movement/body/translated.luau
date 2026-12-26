local Native = require("Augment.Native")

local module = require("stagekit_movement.body.wasm")({})
local calls, memory = module.func_list, module.memory_list.memory
local PARENT, FLESH, MATRIX = 4, 24, 48

local M = {
	release = calls.release,
	ease = calls.ease,
	lean = calls.lean,
	reel = calls.reel,
	collapse = calls.collapse,
	rise = calls.rise,
	ground = calls.ground,
	hit = calls.hit,
	carry = calls.carry,
}
local sizes = {}

function M.create(joints)
	local body = calls.create(joints)
	sizes[body] = joints * MATRIX
	return body
end

function M.joint(body, index, parent, ...)
	buffer.writei32(memory.data, calls.parents(body) + index * PARENT, parent)
	local flesh = calls.flesh(body) + index * FLESH
	for at, value in { ... } do
		buffer.writef32(memory.data, flesh + (at - 1) * 4, value)
	end
end

function M.step(body, bones, seconds)
	local input, last = calls.input(body), sizes[body] - 4
	for at = 0, last, 4 do
		buffer.writef32(memory.data, input + at, Native.read(bones, at, "f32"))
	end
	calls.step(body, seconds)
	local output = calls.output(body)
	for at = 0, last, 4 do
		Native.write(bones, at, "f32", buffer.readf32(memory.data, output + at))
	end
end

return M
