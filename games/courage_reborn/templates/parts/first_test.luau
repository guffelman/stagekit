local Test = require("stagekit_test")

local M = Test.new({ @start@limit = 60 })

function M:testLinkCanWalk()
	local before = self:spot()
	self:walk(0)
	self:wait(1)
	self:stand()
	self:expect(self:farFrom(before) > 100, "Link to walk")
end

return M
