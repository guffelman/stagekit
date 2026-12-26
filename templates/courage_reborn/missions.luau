
function Base:startMission(key)
	Missions.open(key)
end

function Base:finishStep(key)
	Missions.finishStep(key)
end

function Base:missionStep(key)
	return Missions.step(key)
end

function Base:missionDone(key)
	return Missions.isDone(key)
end
