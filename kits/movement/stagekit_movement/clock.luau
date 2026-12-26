local M = { step = 1 }

function M.ease(share)
	return 1 - (1 - share) ^ M.step
end

function M.fade(kept)
	return kept ^ M.step
end

function M.passes(count, mark)
	return count >= mark and count - M.step < mark
end

function M.launch(speed, gravity)
	return speed + gravity * (1 - M.step) / 2
end

return M
