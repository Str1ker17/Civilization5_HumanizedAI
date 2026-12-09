import sys

p = sys.argv[1]
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'


def rep(old, new):
    global s
    old = old.replace('\n', nl)
    new = new.replace('\n', nl)
    assert s.count(old) == 1, (old[:70], s.count(old))
    s = s.replace(old, new)


rep('CvString DangerJson(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, int iFortify, int* piOk, int* piAll)\n{',
    'CvString DangerJson(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, int iFortify, int* piOk, int* piAll, const std::vector<const CvUnit*>& aHidden, EnemyReach* pHiddenReach)\n{')
rep('''EnemyHit(pEnemy, pUnit, pPlot, iFortify, iOn));
	}
	return strOut;
}''', '''EnemyHit(pEnemy, pUnit, pPlot, iFortify, iOn));
	}
	EnemyReach* pShared = s_pEnemyReach;
	s_pEnemyReach = pHiddenReach;
	for(size_t i = 0; i < aHidden.size(); i++)
	{
		const CvUnit* pEnemy = aHidden[i];
		if(Strikes(pEnemy, pPlot))
			strOut += CvString::format("%s[2,%d,%d,%d,%d]", strOut.empty() ? "" : ",", (int)pEnemy->getOwner(), pEnemy->GetID(), EnemyHit(pEnemy, pUnit, pPlot, iFortify, -iNow), EnemyHit(pEnemy, pUnit, pPlot, iFortify, iOn));
	}
	s_pEnemyReach = pShared;
	return strOut;
}''')
rep('\tCvString strUnits;\n\tCvString strCities;\n', '\tCvString strUnits;\n\tCvString strCities;\n\tstd::vector<const CvUnit*> aHidden;\n\tEnemyReach kHiddenReach(kPlayer.GetID());\n')
lines = s.split(nl)
idx = [i for i, l in enumerate(lines) if l.startswith('\t\t\tstrUnits += CvString::format(')]
assert len(idx) == 1, idx
lines[idx[0] + 1:idx[0] + 1] = ['\t\t\tif(pUnit->IsCanAttack() && IsEnemy(kPlayer, (PlayerTypes)iPlayer) && !Sees(kPlayer, pUnit))', '\t\t\t\taHidden.push_back(pUnit);']
s = nl.join(lines)
rep('&iDangerOk, &iDangerAll);', '&iDangerOk, &iDangerAll, aHidden, &kHiddenReach);')
rep('iGain, NULL, NULL)', 'iGain, NULL, NULL, aHidden, &kHiddenReach)')
open(p, 'w', encoding='utf-8', newline='').write(s)
print('patched', p)
