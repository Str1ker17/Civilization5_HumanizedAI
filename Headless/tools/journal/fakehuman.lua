local state = { turn = -1, stage = 0, units = {}, ended = false }
math.randomseed(12345)

local function Pick(list)
	if #list == 0 then
		return nil
	end
	return list[math.random(#list)]
end

local function StartTurn(player)
	local pid = player:GetID()
	if player:GetCurrentResearch() == -1 then
		local techs = {}
		for tech in GameInfo.Technologies() do
			if player:CanResearch(tech.ID) then
				techs[#techs + 1] = tech.ID
			end
		end
		local tech = Pick(techs)
		if tech then
			HostNet.Send(HostNetType.Research, pid, tech, 0, -1, 0)
		end
	end
	for city in player:Cities() do
		if city:GetOrderQueueLength() == 0 then
			local options = {}
			for unit in GameInfo.Units() do
				if city:CanTrain(unit.ID) then
					options[#options + 1] = { OrderTypes.ORDER_TRAIN, unit.ID }
				end
			end
			for building in GameInfo.Buildings() do
				if city:CanConstruct(building.ID) then
					options[#options + 1] = { OrderTypes.ORDER_CONSTRUCT, building.ID }
				end
			end
			local choice = Pick(options)
			if choice then
				HostNet.Send(HostNetType.PushOrder, pid, city:GetID(), choice[1], choice[2], 0, 0, 0)
			end
		end
	end
	local policies = {}
	for policy in GameInfo.Policies() do
		if player:CanAdoptPolicy(policy.ID) then
			policies[#policies + 1] = policy.ID
		end
	end
	local policy = Pick(policies)
	if policy then
		HostNet.Send(HostNetType.UpdatePolicies, pid, 1, policy, 1)
	else
		local branches = {}
		for branch in GameInfo.PolicyBranchTypes() do
			if player:CanUnlockPolicyBranch(branch.ID) then
				branches[#branches + 1] = branch.ID
			end
		end
		local branch = Pick(branches)
		if branch then
			HostNet.Send(HostNetType.UpdatePolicies, pid, 0, branch, 1)
		end
	end
	state.units = {}
	for unit in player:Units() do
		state.units[#state.units + 1] = unit:GetID()
	end
end

local function MoveUnit(player, unit)
	local pid = player:GetID()
	if unit:MovesLeft() <= 0 or unit:IsAutomated() then
		return
	end
	if unit:IsFound() then
		if unit:CanFound(unit:GetPlot()) and math.random(3) > 1 then
			HostNet.Send(HostNetType.PushMission, pid, unit:GetID(), MissionTypes.MISSION_FOUND, 0, 0, 0, 0)
			return
		end
	elseif unit:IsWork() then
		HostNet.Send(HostNetType.DoCommand, pid, unit:GetID(), CommandTypes.COMMAND_AUTOMATE, 0, 0, 0)
		return
	elseif unit:IsCombatUnit() and math.random(4) == 1 then
		HostNet.Send(HostNetType.PushMission, pid, unit:GetID(), MissionTypes.MISSION_FORTIFY, 0, 0, 0, 0)
		return
	end
	local plots = {}
	for dx = -2, 2 do
		for dy = -2, 2 do
			local plot = Map.GetPlot(unit:GetX() + dx, unit:GetY() + dy)
			if plot and (dx ~= 0 or dy ~= 0) and not plot:IsWater() and not plot:IsMountain() then
				plots[#plots + 1] = plot
			end
		end
	end
	local plot = Pick(plots)
	if plot then
		HostNet.Send(HostNetType.PushMission, pid, unit:GetID(), MissionTypes.MISSION_MOVE_TO, plot:GetX(), plot:GetY(), 0, 0)
	end
end

function HostFakeHuman()
	local player = Players[Game.GetActivePlayer()]
	if not player or not player:IsAlive() or not player:IsTurnActive() then
		return
	end
	local turn = Game.GetGameTurn()
	if turn ~= state.turn then
		state.turn = turn
		state.stage = 0
		state.ended = false
		state.retry = 0
	end
	if state.ended then
		if not player:HasReceivedNetTurnComplete() then
			state.retry = (state.retry or 0) + 1
			if state.retry == 2 then
				for unit in player:Units() do
					if unit:MovesLeft() > 0 and not unit:IsAutomated() then
						HostNet.Send(HostNetType.PushMission, player:GetID(), unit:GetID(), MissionTypes.MISSION_SKIP, 0, 0, 0, 0)
					end
				end
			elseif state.retry >= 4 then
				state.retry = 0
				HostNet.EndTurn()
			end
		end
		return
	end
	state.stage = state.stage + 1
	if state.stage == 2 then
		StartTurn(player)
	elseif state.stage > 2 and state.stage - 2 <= #state.units then
		local unit = player:GetUnitByID(state.units[state.stage - 2])
		if unit then
			MoveUnit(player, unit)
		end
	elseif state.stage > 2 + #state.units + 3 then
		state.ended = true
		HostNet.EndTurn()
	end
end
