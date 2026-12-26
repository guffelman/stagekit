local Use = {}

function Use:use()
	local thrown = self:lift()
	self:take()
	self:waitUntilGone(thrown)
	self:effect()
end

return Use
