local out = io.open("luxmap.txt", "w")
local function w(s) out:write(s .. "\n") end
w("turn " .. Game.GetGameTurn())
for i = 0, GameDefines.MAX_CIV_PLAYERS - 1 do
	local p = Players[i]
	if p and p:IsEverAlive() then
		local sp = p:GetStartingPlot()
		w(string.format("player %d %s minor %s start %d %d", i, p:GetCivilizationShortDescription(), tostring(p:IsMinorCiv()), sp and sp:GetX() or -1, sp and sp:GetY() or -1))
		for c in p:Cities() do
			w(string.format("city %d %d %d founded %d %s", i, c:GetX(), c:GetY(), c:GetGameTurnFounded(), c:GetName()))
		end
	end
end
for idx = 0, Map.GetNumPlots() - 1 do
	local pl = Map.GetPlotByIndex(idx)
	local r = pl:GetResourceType(-1)
	if r >= 0 then
		local info = GameInfo.Resources[r]
		if info and info.ResourceClassType == "RESOURCECLASS_LUXURY" then
			w(string.format("lux %s %d %d owner %d water %s", info.Type, pl:GetX(), pl:GetY(), pl:GetOwner(), tostring(pl:IsWater())))
		end
	end
end
out:close()
