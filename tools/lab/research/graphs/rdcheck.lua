local out = io.open("rdcheck.txt", "w")
local function w(s) out:write(s .. "\n") print(s) end
w("turn " .. Game.GetGameTurn() .. " state " .. tostring(Game.GetGameState()) .. " start " .. Game.GetStartTurn())
for i = 0, GameDefines.MAX_CIV_PLAYERS - 1 do
	local p = Players[i]
	if p and p:IsEverAlive() then
		local ok, res = pcall(function() return p:GetReplayData() end)
		if ok then
			local nds, nrows, sets = 0, 0, {}
			for name, turns in pairs(res) do
				local n = 0
				for t, v in pairs(turns) do n = n + 1 end
				nds = nds + 1
				nrows = nrows + n
				sets[#sets + 1] = name .. "=" .. n
			end
			table.sort(sets)
			w(string.format("p%d %s human=%s minor=%s alive=%s ok datasets=%d rows=%d", i, p:GetCivilizationShortDescription(), tostring(p:IsHuman()), tostring(p:IsMinorCiv()), tostring(p:IsAlive()), nds, nrows))
			if nds < 20 then w("  " .. table.concat(sets, " ")) end
		else
			w(string.format("p%d %s human=%s minor=%s alive=%s ERROR %s", i, p:GetCivilizationShortDescription(), tostring(p:IsHuman()), tostring(p:IsMinorCiv()), tostring(p:IsAlive()), tostring(res)))
		end
	end
end
out:close()
