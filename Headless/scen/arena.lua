Arena = { units = {}, cities = {} }

function Arena.Log(fmt, ...)
	print(string.format("SCEN " .. fmt, ...))
end

local function Disk(x, y, radius)
	local plots = {}
	for dy = -radius, radius do
		for dx = -radius, radius do
			local plot = Map.GetPlot(x + dx, y + dy)
			if plot and Map.PlotDistance(x, y, plot:GetX(), plot:GetY()) <= radius then
				table.insert(plots, plot)
			end
		end
	end
	return plots
end

local function OpenSea(x, y, radius)
	local w, h = Map.GetGridSize()
	if x - radius < 1 or y - radius < 1 or x + radius >= w - 1 or y + radius >= h - 1 then
		return false
	end
	for _, plot in ipairs(Disk(x, y, radius)) do
		if not plot:IsWater() or plot:GetOwner() ~= -1 or plot:GetNumUnits() > 0 then
			return false
		end
	end
	return true
end

function Arena.Setup(radius)
	local center
	for margin = 2, 1, -1 do
		for i = 0, Map.GetNumPlots() - 1 do
			local plot = Map.GetPlotByIndex(i)
			if OpenSea(plot:GetX(), plot:GetY(), radius + margin) then
				center = plot
				break
			end
		end
		if center then
			break
		end
	end
	if center == nil then
		Arena.Log("error no arena radius %d", radius)
		error("no arena")
	end
	local x, y = center:GetX(), center:GetY()
	for _, plot in ipairs(Disk(x, y, radius)) do
		plot:SetPlotType(PlotTypes.PLOT_LAND, true, true)
		plot:SetTerrainType(TerrainTypes.TERRAIN_GRASS, true, true)
		plot:SetFeatureType(FeatureTypes.NO_FEATURE, -1)
		plot:SetResourceType(-1, 0)
	end
	Arena.x, Arena.y, Arena.radius = x, y, radius
	Arena.Log("arena %d %d radius %d", x, y, radius)
	return x, y
end

function Arena.Step(x, y, ...)
	local turn = (SCEN_RESEED or 0) % 6
	for _, step in ipairs({ ... }) do
		for _ = 1, step[2] do
			local plot = Map.PlotDirection(x, y, (step[1] + turn) % 6)
			x, y = plot:GetX(), plot:GetY()
		end
	end
	return { x, y }
end

function Arena.Terrain(pos, plotType, feature)
	local plot = Map.GetPlot(pos[1], pos[2])
	plot:SetPlotType(plotType, true, true)
	if feature then
		plot:SetFeatureType(feature, -1)
	end
end

function Arena.Unit(player, unitType, pos, damage, tag)
	local x, y = pos[1], pos[2]
	local unit = Players[player]:InitUnit(GameInfoTypes[unitType], x, y)
	if unit == nil then
		Arena.Log("error unit %s %s p%d at %d %d", tag, unitType, player, x, y)
		return nil
	end
	if damage and damage > 0 then
		unit:SetDamage(damage)
	end
	table.insert(Arena.units, unit)
	Arena.Log("unit %s p%d id %d type %s at %d %d damage %d", tag, player, unit:GetID(), unitType, unit:GetX(), unit:GetY(), damage or 0)
	return unit
end

function Arena.City(player, pos, pop, buildings, tag)
	local x, y = pos[1], pos[2]
	local city = Players[player]:InitCity(x, y)
	if city == nil then
		Arena.Log("error city %s p%d at %d %d", tag, player, x, y)
		return nil
	end
	city:SetPopulation(pop, true)
	for _, building in ipairs(buildings or {}) do
		city:SetNumRealBuilding(GameInfoTypes[building], 1)
	end
	table.insert(Arena.cities, city)
	Arena.Log("city %s p%d id %d at %d %d pop %d", tag, player, city:GetID(), x, y, pop)
	return city
end

function Arena.Begin(a, b)
	local ta, tb = Players[a]:GetTeam(), Players[b]:GetTeam()
	if not Teams[ta]:IsHasMet(tb) then
		Teams[ta]:Meet(tb, true)
	end
	for _, plot in ipairs(Disk(Arena.x, Arena.y, Arena.radius + 2)) do
		plot:ChangeVisibilityCount(ta, true, -1, true, false)
		plot:ChangeVisibilityCount(tb, true, -1, true, false)
	end
	for _ = 1, SCEN_RESEED or 0 do
		Game.Rand(1000, "scenario reseed")
	end
	Arena.Log("start %s turn %d players %d %d war %s reseed %d rotation %d", SCEN_NAME or "?", Game.GetGameTurn(), a, b, tostring(Teams[ta]:IsAtWar(tb)), SCEN_RESEED or 0, (SCEN_RESEED or 0) % 6)
end
