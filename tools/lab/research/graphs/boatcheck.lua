local out = io.open("boatcheck.txt", "w")
local function w(s) out:write(s .. "\n") print(s) end
local eBoat = GameInfoTypes.UNIT_WORKBOAT
local eAstro = GameInfoTypes.TECH_ASTRONOMY
local eOcean = GameInfoTypes.TERRAIN_OCEAN
local eCoast = GameInfoTypes.TERRAIN_COAST

local function probe(pUnit, iPlayer, x, y)
	local c = {}
	for _, k in ipairs({"ocean_own", "ocean_free", "ocean_foreign", "coast_own", "coast_free", "coast_foreign"}) do c[k] = {0, 0} end
	for dx = -5, 5 do
		for dy = -5, 5 do
			local pPlot = Map.PlotXYWithRangeCheck(x, y, dx, dy, 5)
			if pPlot and pPlot:IsWater() and not pPlot:IsImpassable() then
				local t = pPlot:GetTerrainType()
				local kind = (t == eOcean and "ocean" or (t == eCoast and "coast" or nil))
				if kind then
					local o = pPlot:GetOwner()
					local key = kind .. (o == iPlayer and "_own" or ((o == -1 or Players[o]:IsMinorCiv()) and "_free" or "_foreign"))
					local ok = pUnit:CanMoveThrough(pPlot)
					c[key][ok and 1 or 2] = c[key][ok and 1 or 2] + 1
				end
			end
		end
	end
	local s = {}
	for _, k in ipairs({"ocean_own", "ocean_free", "ocean_foreign", "coast_own", "coast_free", "coast_foreign"}) do
		s[#s + 1] = string.format("%s yes %d no %d", k, c[k][1], c[k][2])
	end
	return table.concat(s, "; ")
end

local ok, err = pcall(function()
	w("turn " .. Game.GetGameTurn())
	for iPlayer = 0, GameDefines.MAX_MAJOR_CIVS - 1 do
		local pPlayer = Players[iPlayer]
		if pPlayer and pPlayer:IsAlive() and not pPlayer:IsMinorCiv() then
			local pTeam = Teams[pPlayer:GetTeam()]
			local bHad = pTeam:IsHasTech(eAstro)
			for pCity in pPlayer:Cities() do
				if pCity:IsCoastal() then
					local pUnit = pPlayer:InitUnit(eBoat, pCity:GetX(), pCity:GetY())
					if bHad then
						pTeam:SetHasTech(eAstro, false, iPlayer, false, false)
					end
					w(string.format("p%d %s city %s, no astronomy: %s", iPlayer, pPlayer:GetCivilizationShortDescription(), pCity:GetName(), probe(pUnit, iPlayer, pCity:GetX(), pCity:GetY())))
					pTeam:SetHasTech(eAstro, true, iPlayer, false, false)
					w(string.format("p%d %s city %s, with astronomy: %s", iPlayer, pPlayer:GetCivilizationShortDescription(), pCity:GetName(), probe(pUnit, iPlayer, pCity:GetX(), pCity:GetY())))
					if not bHad then
						pTeam:SetHasTech(eAstro, false, iPlayer, false, false)
					end
					pUnit:Kill(true, -1)
				end
			end
		end
	end
end)
if not ok then w("ERROR " .. tostring(err)) end
out:close()
