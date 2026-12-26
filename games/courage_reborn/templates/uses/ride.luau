local Use = {}

function Use:use()
	local board = self:ride()
	self:resize(2.5)
	self:effect()
	self:waitUntilGone(board)
end

return Use
