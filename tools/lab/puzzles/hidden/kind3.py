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


rep('void Snapshot(CvPlayerAI& kPlayer, const Battlefield& kField, const std::vector<CvUnit*>& aUnits, const std::vector< std::vector<Spot> >& aUnitSpots)\n{',
    '''CvString PromoJson(const CvUnit* pUnit, bool bKnown)
{
	CvString strOut;
	for(int iP = 0; iP < GC.getNumPromotionInfos() && bKnown; iP++)
	{
		const CvPromotionEntry* pkPromo = GC.getPromotionInfo((PromotionTypes)iP);
		if(pkPromo && pUnit->isHasPromotion((PromotionTypes)iP))
			strOut += CvString::format("%s\\"%s\\"", strOut.empty() ? "" : ",", pkPromo->GetType());
	}
	return strOut;
}

void Snapshot(CvPlayerAI& kPlayer, const Battlefield& kField, const std::vector<CvUnit*>& aUnits, const std::vector< std::vector<Spot> >& aUnitSpots)
{''')
rep('\tstd::vector<const CvUnit*> aHidden;\n', '\tstd::vector<const CvUnit*> aHidden;\n\tstd::vector<Target> aHiddenTargets;\n')
rep('''			if(pUnit->IsCanAttack() && IsEnemy(kPlayer, (PlayerTypes)iPlayer) && !Sees(kPlayer, pUnit))
				aHidden.push_back(pUnit);
''', '''			if(pUnit->IsCanAttack() && IsEnemy(kPlayer, (PlayerTypes)iPlayer) && !Sees(kPlayer, pUnit))
				aHidden.push_back(pUnit);
			strUnits.resize(strUnits.size() - 1);
			strUnits += CvString(",\\"promos\\":[") + PromoJson(pUnit, iPlayer == kPlayer.GetID() || Sees(kPlayer, pUnit)) + "]}";
			if(IsEnemy(kPlayer, (PlayerTypes)iPlayer) && !Sees(kPlayer, pUnit) && pUnit->IsCombatUnit() && pUnit->getDomainType() != DOMAIN_AIR && !pUnit->plot()->isCity() && pUnit->plot()->getBestDefender((PlayerTypes)iPlayer).pointer() == pUnit)
			{
				Target kHiddenTarget = {const_cast<CvPlot*>(pUnit->plot()), const_cast<CvUnit*>(pUnit), NULL, 0, 0, false, false, false};
				aHiddenTargets.push_back(kHiddenTarget);
			}
''')
rep('''			const CvString strOne = pUnit->isEmbarked() ? CvString() : FightJson(kPlayer, pUnit, kTarget, apRegion);
			if(!strOne.empty())
				strFight += (strFight.empty() ? "" : ",") + strOne;
		}
''', '''			const CvString strOne = pUnit->isEmbarked() ? CvString() : FightJson(kPlayer, pUnit, kTarget, apRegion);
			if(!strOne.empty())
				strFight += (strFight.empty() ? "" : ",") + strOne;
		}
		CvString strFightHidden;
		for(size_t iT = 0; iT < aHiddenTargets.size(); iT++)
		{
			const CvString strOne = pUnit->isEmbarked() ? CvString() : FightJson(kPlayer, pUnit, aHiddenTargets[iT], apRegion);
			if(!strOne.empty())
				strFightHidden += (strFightHidden.empty() ? "" : ",") + strOne;
		}
''')
rep('"],\\"fight\\":[" + strFight + "],\\"', '"],\\"fight\\":[" + strFight + "],\\"fighth\\":[" + strFightHidden + "],\\"')
open(p, 'w', encoding='utf-8', newline='').write(s)
print('patched', p)
