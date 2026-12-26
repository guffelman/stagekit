local Items = require("@items@")

local M = mod("@id@")

function M:init()
	Items.start(self)
end

function M:tick() end

function M:shutdown() end

return M
