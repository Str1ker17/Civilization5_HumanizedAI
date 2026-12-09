import sys
p = sys.argv[1] + '/CvGameCoreDLL_Expansion2/CvTradeClasses.cpp'
s = open(p, encoding='utf-8', errors='surrogateescape').read()
old = '''	CvUnit *pkUnit = GetVis(iIndex);
	if (pkUnit)
	{
		pkUnit->setXY(kTradeConnection.m_aPlotList[kTradeConnection.m_iTradeUnitLocationIndex].m_iX, kTradeConnection.m_aPlotList[kTradeConnection.m_iTradeUnitLocationIndex].m_iY, true, false, true, true);
	}
'''
new = '''	CvUnit *pkUnit = GetVis(iIndex);
	if (pkUnit)
	{
		const int iUnitID = kTradeConnection.m_unitID;
		kTradeConnection.m_unitID = -1;
		pkUnit->setXY(kTradeConnection.m_aPlotList[kTradeConnection.m_iTradeUnitLocationIndex].m_iX, kTradeConnection.m_aPlotList[kTradeConnection.m_iTradeUnitLocationIndex].m_iY, true, false, true, true);
		if (IsTradeRouteIndexEmpty(iIndex))
		{
			pkUnit->kill(false);
			return false;
		}
		kTradeConnection.m_unitID = iUnitID;
	}
'''
assert s.count(old) == 1, 'pattern'
open(p, 'w', encoding='utf-8', errors='surrogateescape').write(s.replace(old, new))
print('patched', p)
