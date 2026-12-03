local function Text(row)
	if not row then
		return "?"
	end
	if row.Description then
		return Locale.ConvertTextKey(row.Description)
	end
	return row.Type or "?"
end

local function Lookup(tableName)
	return function(arg)
		return Text(GameInfo[tableName][arg])
	end
end

local function PlayerName(arg)
	local player = Players[arg]
	if arg == nil or arg < 0 or not player or not player:IsEverAlive() then
		return tostring(arg)
	end
	if player:IsBarbarian() then
		return "Barbarians"
	end
	if player:IsMinorCiv() then
		return player:GetName()
	end
	return Locale.ConvertTextKey(player:GetCivilizationShortDescriptionKey())
end

local function TeamName(arg)
	for i = 0, GameDefines.MAX_PLAYERS - 1 do
		local player = Players[i]
		if player and player:IsEverAlive() and player:GetTeam() == arg then
			return PlayerName(i)
		end
	end
	return "team " .. tostring(arg)
end

local function PlotName(arg)
	local plot = Map.GetPlotByIndex(arg)
	if not plot then
		return tostring(arg)
	end
	local city = plot:GetPlotCity()
	if city then
		return city:GetName()
	end
	return string.format("(%d,%d)", plot:GetX(), plot:GetY())
end

local function AsIs(arg)
	return tostring(arg)
end

local argTypes = {
	AsIs, Lookup("ArchaeologyChoices"), Lookup("Beliefs"), Lookup("Buildings"), Lookup("CityFocuses"), PlotName,
	Lookup("Commands"), AsIs, AsIs, Lookup("GoodyHuts"), AsIs, Lookup("Missions"), AsIs, AsIs, PlayerName,
	Lookup("PolicyBranchTypes"), Lookup("Policies"), Lookup("Projects"), Lookup("Religions"), Lookup("Resolutions"),
	AsIs, TeamName, Lookup("Technologies"), Lookup("Units"), Lookup("Units"), Lookup("Victories"), Lookup("Yields"),
	Lookup("BuildingClasses"), AsIs, Lookup("UnitPromotions"), Lookup("Improvements"), Lookup("Features"), Lookup("Eras"),
	AsIs, AsIs, Lookup("Terrains"), AsIs, AsIs, Lookup("Builds"), Lookup("Resources"), Lookup("Routes"),
}

local function Order(order, item)
	if order == OrderTypes.ORDER_TRAIN then
		return Text(GameInfo.Units[item])
	elseif order == OrderTypes.ORDER_CONSTRUCT then
		return Text(GameInfo.Buildings[item])
	elseif order == OrderTypes.ORDER_CREATE then
		return Text(GameInfo.Projects[item])
	elseif order == OrderTypes.ORDER_MAINTAIN then
		return Text(GameInfo.Processes[item])
	end
	return tostring(order) .. ":" .. tostring(item)
end

local custom = {
	HumanizedPolicy = function(a)
		if a[2] == 1 then
			return "branch " .. Text(GameInfo.PolicyBranchTypes[a[1]])
		end
		return Text(GameInfo.Policies[a[1]])
	end,
	HumanizedResearch = function(a) return Text(GameInfo.Technologies[a[1]]) end,
	HumanizedProduction = function(a) return PlotName(a[1]) .. ": " .. Order(a[2], a[3]) .. (a[4] == 1 and " (append)" or "") end,
	HumanizedPurchase = function(a)
		local what = a[3] ~= -1 and Text(GameInfo.Units[a[3]]) or a[4] ~= -1 and Text(GameInfo.Buildings[a[4]]) or Text(GameInfo.Projects[a[5]])
		return PlotName(a[1]) .. ": " .. what .. " for " .. Text(GameInfo.Yields[a[2]])
	end,
	HumanizedPlotBought = function(a) return PlotName(a[1]) .. " buys " .. PlotName(a[2]) .. " for " .. a[3] end,
	HumanizedReligion = function(a)
		local kind = ({ [0] = "pantheon", [1] = "founds", [2] = "enhances" })[a[1]] or tostring(a[1])
		local beliefs = {}
		for i = 3, 6 do
			if a[i] and a[i] ~= -1 and a[i] ~= 0 or (a[i] == 0 and i == 3) then
				table.insert(beliefs, Text(GameInfo.Beliefs[a[i]]))
			end
		end
		return kind .. " " .. Text(GameInfo.Religions[a[2]]) .. ": " .. table.concat(beliefs, ", ")
	end,
	HumanizedGreatPerson = function(a) return Text(GameInfo.Units[a[1]]) .. string.format(" at (%d,%d)", a[2], a[3]) end,
	HumanizedWar = function(a) return (a[2] == 1 and "declares war on " or "makes peace with ") .. TeamName(a[1]) end,
	HumanizedCityAcquired = function(a) return PlotName(a[1]) .. " from " .. PlayerName(a[2]) .. (a[3] == 1 and " by conquest" or "") .. (a[4] == 1 and " as gift" or "") end,
	HumanizedGoldenAge = function(a) return a[1] .. " turns" end,
	HumanizedTradeRoute = function(a) return PlotName(a[1]) .. " -> " .. PlotName(a[2]) .. " domain " .. a[3] .. " type " .. a[4] end,
}

local names = {}
local typeColumns = {}
local types = {}
local humanized = { "Policy", "Research", "Production", "Purchase", "PlotBought", "Religion", "GreatPerson", "War", "CityAcquired", "GoldenAge", "TradeRoute" }
for i, name in ipairs(humanized) do
	names[111 + i] = "Humanized" .. name
end
for row in GameInfo.ReplayEvents() do
	names[row.ID] = string.gsub(row.Type, "^REPLAYEVENT_", "")
	typeColumns[row.ID] = { row.Num1Type, row.Num2Type, row.Num3Type, row.Num4Type, row.Num5Type, row.Num6Type, row.Num7Type, row.Num8Type, row.Num9Type, row.Num10Type }
end
for id = 0, 160 do
	table.insert(types, id)
end

local skip = { AddTerrain = true, YieldChanged = true, BuildProgress = true, EnterCityScreen = true }
local events = Game.GetReplayEventsOfTypes(types)
local raw = io.open("replay_events.tsv", "w")
local out = io.open("timeline.txt", "w")
for _, e in ipairs(events) do
	local name = names[e.Type] or tostring(e.Type)
	local args = e.NumericArgs
	raw:write(e.Turn, "\t", e.Timestamp, "\t", e.Player, "\t", name, "\t", table.concat(args, ","), "\t", e.Text or "", "\n")
	local barbarian = Players[e.Player] and Players[e.Player]:IsBarbarian()
	if not skip[name] and not (name == "HumanizedWar" and barbarian) then
		local text
		if custom[name] then
			local ok, result = pcall(custom[name], args)
			text = ok and result or table.concat(args, ",")
		else
			local parts = {}
			for i, arg in ipairs(args) do
				local kind = typeColumns[e.Type] and typeColumns[e.Type][i]
				local decode = kind and argTypes[kind] or AsIs
				local ok, result = pcall(decode, arg)
				table.insert(parts, ok and result or tostring(arg))
			end
			text = table.concat(parts, ", ")
		end
		local seconds = math.floor(e.Timestamp / 1000)
		out:write(string.format("T%03d %3d:%02d  %-12s %-26s %s%s\n", e.Turn, math.floor(seconds / 60), seconds % 60, PlayerName(e.Player), name, text, e.Text and (" \"" .. e.Text .. "\"") or ""))
	end
end
raw:close()
out:close()
print("replay events " .. #events)
