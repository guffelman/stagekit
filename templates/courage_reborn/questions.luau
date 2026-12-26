
local function showWindow(script, shown)
	if inside(script).task == nil then
		error("words and questions only work inside self:start", 3)
	end
	return Questions.show(MOD_ID, function(seconds)
		script:wait(seconds)
	end, shown)
end

function Base:speak(words, who)
	showWindow(self, { text = tostring(words), who = who })
end

function Base:ask(question, who)
	return showWindow(self, { text = tostring(question), who = who, asks = true }) == Questions.YES
end
