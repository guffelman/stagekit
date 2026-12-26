local Assets = require("Courage.Assets")
local Audio = require("Courage.Audio")

local FOLDER, LOUD = "moves/%s/%s.wav", 0.55

local M = {}
local root = nil

function M.play(blade, name)
	Audio.play(string.format(root, blade, name), LOUD)
end

function M.setup()
	root = Assets.path(FOLDER)
end

return M
