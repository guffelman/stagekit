local Use = {}

function Use:use()
	self:hold()
	self:effect()
	self:waitForButton()
end

return Use
