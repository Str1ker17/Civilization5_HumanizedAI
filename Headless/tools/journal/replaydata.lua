local out = io.open("replay_data.tsv", "w")
out:write("player\tciv\tdataset\tturn\tvalue\n")
for i = 0, GameDefines.MAX_MAJOR_CIVS - 1 do
	local p = Players[i]
	if p and p:IsEverAlive() then
		local civ = Locale.ConvertTextKey(GameInfo.Civilizations[p:GetCivilizationType()].ShortDescription)
		for name, turns in pairs(p:GetReplayData()) do
			for t, v in pairs(turns) do
				out:write(i .. "\t" .. civ .. "\t" .. name .. "\t" .. t .. "\t" .. v .. "\n")
			end
		end
	end
end
out:close()
