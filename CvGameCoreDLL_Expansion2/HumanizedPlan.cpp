#include "CvGameCoreDLLPCH.h"
#include "CvGameCoreUtils.h"
#include "HumanizedEconomy.h"
#include "HumanizedJournal.h"
#include "HumanizedPlan.h"
#include "HumanizedWar.h"
#include "LintFree.h"

namespace
{
const int PLAN_STATE_VERSION = 3;
const int THREAT_RANGE = 6;

const char* const MODE_NAMES[NUM_PLAN_MODES] = {"develop", "expand", "prepare", "campaign", "consolidate", "defend"};

struct VictoryPolicy
{
	const char* szName;
	bool bConquest;
	bool bStopForSpace;
};

const VictoryPolicy VICTORY_POLICIES[NUM_PLAN_VICTORIES] =
{
	{"science", false, true},
	{"domination", true, false},
	{"culture", false, true},
	{"diplomacy", false, true},
};

void Log(const CvPlayer& kPlayer, const char* szKind, const CvString& strWhat, int iValue)
{
	bool bFile = GC.getLogging() && GC.getAILogging();
	if(!bFile && !HumanizedJournal::IsEnabled())
		return;
	CvString strEntry;
	strEntry.Format("plan, %s, %s, %d", szKind, strWhat.c_str(), iValue);
	HumanizedJournal::AiLog(kPlayer.GetID(), strEntry.c_str());
	FILogFile* pLog = bFile ? LOGFILEMGR.GetLog("HumanizedPlanLog.csv", FILogFile::kDontTimeStamp) : NULL;
	if(!pLog)
		return;
	CvString strLog;
	strLog.Format("%03d, %d, %s", GC.getGame().getElapsedGameTurns(), (int)kPlayer.GetID(), strEntry.c_str());
	pLog->Msg(strLog);
}

int Isqrt(int iValue)
{
	int iRoot = 0;
	while((iRoot + 1) * (iRoot + 1) <= iValue)
		iRoot++;
	return iRoot;
}

CvCity* PlotCity(int iPlot)
{
	const CvPlot* pPlot = iPlot >= 0 ? GC.getMap().plotByIndex(iPlot) : NULL;
	return pPlot ? pPlot->getPlotCity() : NULL;
}

int OwnDefense(const CvPlayer& kPlayer, const CvCity* pCity, int iRange)
{
	int iDefense = pCity->getStrengthValue() / 100;
	int iLoop = 0;
	for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pUnit->isDelayedDeath() || !pUnit->IsCombatUnit() || pUnit->getDomainType() != DOMAIN_LAND)
			continue;
		if(plotDistance(pUnit->getX(), pUnit->getY(), pCity->getX(), pCity->getY()) <= iRange)
			iDefense += std::max(pUnit->GetBaseCombatStrength(), pUnit->GetBaseRangedCombatStrength()) * pUnit->GetCurrHitPoints() / pUnit->GetMaxHitPoints();
	}
	return iDefense;
}

const CvCity* ThreatenedCity(const CvPlayer& kPlayer, int& iThreat, int& iDefense)
{
	int iLoop = 0;
	for(const CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		iThreat = HumanizedWar::CityThreat(kPlayer, pCity, THREAT_RANGE);
		if(iThreat == 0)
			continue;
		iDefense = OwnDefense(kPlayer, pCity, THREAT_RANGE);
		if(iThreat > iDefense)
			return pCity;
	}
	return NULL;
}

HumanizedVictory ChooseVictory(CvPlayer& kPlayer)
{
	if(!GC.getGame().isOption(GAMEOPTION_ALWAYS_PEACE) && HumanizedWar::Aggression(kPlayer) >= 2)
		return PLAN_VICTORY_DOMINATION;
	return PLAN_VICTORY_SCIENCE;
}

bool AtWarWith(const CvPlayer& kPlayer, const CvCity* pCity)
{
	return pCity && pCity->getOwner() != kPlayer.GetID() && GET_TEAM(kPlayer.getTeam()).isAtWar(GET_PLAYER(pCity->getOwner()).getTeam());
}

bool BankCovers(CvPlayer& kPlayer, int iTurns, int iNewUnits, int iSpend = 0)
{
	CvTreasury* pTreasury = kPlayer.GetTreasury();
	int iFree = 0;
	int iPaid = 0;
	int iBase = 0;
	int iExtra = 0;
	const int iUnitCost = pTreasury->CalculateUnitCost(iFree, iPaid, iBase, iExtra);
	const int iPerUnit = iPaid > 0 ? iUnitCost / iPaid : 0;
	return pTreasury->GetGold() - iSpend + (pTreasury->CalculateBaseNetGold() - iNewUnits * iPerUnit) * iTurns >= 0;
}

int Assign(CvPlayer& kPlayer, const HumanizedSiege& kSiege, CvHumanizedPlanState* pOrders)
{
	std::vector<CvCity*> apCities;
	std::vector<int> aiBusy;
	int iLoop = 0;
	for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		apCities.push_back(pCity);
		aiBusy.push_back(HumanizedWar::SuppliesNow(pCity, kSiege) ? std::max(0, pCity->getProductionTurnsLeft()) : 0);
	}
	int iReady = kSiege.iTravel;
	for(size_t m = 0; m < kSiege.aeMissing.size(); m++)
	{
		int iBest = -1;
		int iBestDone = MAX_INT;
		int iBestBuild = 0;
		for(size_t c = 0; c < apCities.size(); c++)
		{
			int iTravel = 0;
			const int iBuild = HumanizedWar::SupplyTurns(apCities[c], kSiege, kSiege.aeMissing[m], iTravel);
			if(iBuild < 0)
				continue;
			const int iDone = aiBusy[c] + iBuild + iTravel;
			if(iDone < iBestDone)
			{
				iBest = (int)c;
				iBestDone = iDone;
				iBestBuild = iBuild;
			}
		}
		if(iBest < 0)
			return -1;
		const int iCity = apCities[iBest]->GetID();
		if(pOrders && std::find(pOrders->m_aiOrderCity.begin(), pOrders->m_aiOrderCity.end(), iCity) == pOrders->m_aiOrderCity.end())
		{
			pOrders->m_aiOrderCity.push_back(iCity);
			pOrders->m_aiOrderUnit.push_back(kSiege.aeMissing[m]);
		}
		aiBusy[iBest] += iBestBuild;
		iReady = std::max(iReady, iBestDone);
	}
	return iReady;
}

bool Feasible(CvPlayer& kPlayer, const HumanizedSiege& kSiege, CvHumanizedPlanState* pOrders, int& iReady, CvString& strNo)
{
	if(!kSiege.bFeasible)
	{
		strNo = "force limit";
		return false;
	}
	iReady = Assign(kPlayer, kSiege, pOrders);
	if(iReady < 0)
	{
		strNo = "no city can build";
		return false;
	}
	if(!BankCovers(kPlayer, iReady + kSiege.iFallTurns, (int)kSiege.aeMissing.size()))
	{
		strNo = "treasury";
		return false;
	}
	return true;
}

CvString SiegeText(const HumanizedSiege& kSiege)
{
	return CvString::format("%s at %d:%d volley %d heal %d hp %d incoming %d pool %d fall %d hold %d units %d missing %d travel %d", kSiege.pTarget->getNameKey(), kSiege.pTarget->getX(), kSiege.pTarget->getY(), kSiege.iVolley, kSiege.iHeal, kSiege.iCityHP, kSiege.iIncoming, kSiege.iPool, kSiege.iFallTurns == MAX_INT ? -1 : kSiege.iFallTurns, kSiege.iHoldTurns == MAX_INT ? -1 : kSiege.iHoldTurns, (int)kSiege.aiUnits.size(), (int)kSiege.aeMissing.size(), kSiege.iTravel);
}

void ClearOrders(CvHumanizedPlanState& kState)
{
	kState.m_aiOrderCity.clear();
	kState.m_aiOrderUnit.clear();
}

void DropTarget(CvPlayer& kPlayer, CvHumanizedPlanState& kState, const char* szWhy, int iGap)
{
	const CvCity* pCity = PlotCity(kState.m_iTargetPlot);
	Log(kPlayer, "prepare dropped", CvString::format("%s at %d:%d %s gap %d", pCity ? pCity->getNameKey() : "-", pCity ? pCity->getX() : -1, pCity ? pCity->getY() : -1, szWhy, iGap), GC.getGame().getGameTurn() - kState.m_iModeTurn);
	kState.m_iFailedPlot = iGap > 0 ? kState.m_iTargetPlot : -1;
	kState.m_iFailedGap = iGap;
	kState.m_iFailedFall = 0;
	kState.m_iTargetPlot = -1;
	kState.m_iGap = 0;
	kState.m_iReadyTurn = 0;
	ClearOrders(kState);
}

void NoteLaunch(const CvPlayer& kPlayer, CvHumanizedPlanState& kState, const HumanizedSiege& kSiege)
{
	if(HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_TARGET_MEMORY", kPlayer.GetID()))
		kState.m_iLaunchFall = kSiege.iFallTurns == MAX_INT ? 0 : kSiege.iFallTurns;
}

bool TrackProgress(CvPlayer& kPlayer, CvHumanizedPlanState& kState, int iMissing, int iReady)
{
	const int iTurn = GC.getGame().getGameTurn();
	if(kState.m_iGap == 0)
	{
		kState.m_iGap = iMissing;
		kState.m_iReadyTurn = iTurn + iReady;
		return true;
	}
	if(iTurn < kState.m_iReadyTurn)
		return true;
	if(iMissing >= kState.m_iGap)
		return false;
	Log(kPlayer, "prepare progress", CvString::format("gap %d -> %d ready in %d", kState.m_iGap, iMissing, iReady), iMissing);
	kState.m_iGap = iMissing;
	kState.m_iReadyTurn = iTurn + iReady;
	return true;
}

bool ContinuePrepare(CvPlayer& kPlayer, CvHumanizedPlanState& kState, bool bDefend, CvString& strWhy)
{
	CvCity* pTarget = PlotCity(kState.m_iTargetPlot);
	if(!AtWarWith(kPlayer, pTarget))
	{
		DropTarget(kPlayer, kState, "target gone", 0);
		return false;
	}
	HumanizedSiege kSiege;
	if(!HumanizedWar::PrepareSiege(kPlayer, pTarget, kSiege))
	{
		DropTarget(kPlayer, kState, "no rally", 0);
		return false;
	}
	int iReady = 0;
	CvString strNo;
	if(!Feasible(kPlayer, kSiege, &kState, iReady, strNo))
	{
		DropTarget(kPlayer, kState, strNo.c_str(), (int)kSiege.aeMissing.size());
		return false;
	}
	const int iMissing = (int)kSiege.aeMissing.size();
	if(kSiege.bReadyNow)
	{
		ClearOrders(kState);
		if(bDefend)
		{
			strWhy = "ready, holding for defense, " + SiegeText(kSiege);
			return true;
		}
		HumanizedWar::Launch(kPlayer, kSiege);
		NoteLaunch(kPlayer, kState, kSiege);
		kState.m_iGap = 0;
		kState.m_iReadyTurn = GC.getGame().getGameTurn();
		strWhy = "launched, " + SiegeText(kSiege);
		return true;
	}
	if(!TrackProgress(kPlayer, kState, iMissing, iReady))
	{
		DropTarget(kPlayer, kState, "no progress", iMissing);
		return false;
	}
	strWhy.Format("ready in %d, %s", iReady, SiegeText(kSiege).c_str());
	return true;
}

bool StartPrepare(CvPlayer& kPlayer, CvHumanizedPlanState& kState, const VictoryPolicy& kPolicy, CvString& strWhy)
{
	if(kPolicy.bStopForSpace && HumanizedEconomy::InSpaceRace(kPlayer))
		return false;
	std::vector<CvCity*> apTargets;
	HumanizedWar::SiegeTargets(kPlayer, !kPolicy.bConquest, apTargets);
	CvCity* pBest = NULL;
	int iBestScore = 0;
	int iBestReady = 0;
	int iBestMissing = 0;
	strWhy.Format("targets %d", (int)apTargets.size());
	if(apTargets.empty())
		strWhy += HumanizedWar::TargetGaps(kPlayer);
	for(size_t i = 0; i < apTargets.size(); i++)
	{
		HumanizedSiege kSiege;
		if(!HumanizedWar::PrepareSiege(kPlayer, apTargets[i], kSiege))
		{
			strWhy += CvString::format(" %s no rally", apTargets[i]->getNameKey());
			continue;
		}
		const int iMissing = (int)kSiege.aeMissing.size();
		if(apTargets[i]->plot()->GetPlotIndex() == kState.m_iFailedPlot && iMissing >= kState.m_iFailedGap && kSiege.iFallTurns >= kState.m_iFailedFall)
		{
			strWhy += CvString::format(" %s failed gap %d fall %d", apTargets[i]->getNameKey(), iMissing, kSiege.iFallTurns == MAX_INT ? -1 : kSiege.iFallTurns);
			continue;
		}
		int iReady = 0;
		CvString strNo;
		if(!Feasible(kPlayer, kSiege, NULL, iReady, strNo))
		{
			strWhy += CvString::format(" %s %s", apTargets[i]->getNameKey(), strNo.c_str());
			continue;
		}
		const int iScore = HumanizedWar::TargetValue(apTargets[i]) * 100 / (iReady + kSiege.iFallTurns + 1);
		if(iScore > iBestScore)
		{
			iBestScore = iScore;
			pBest = apTargets[i];
			iBestReady = iReady;
			iBestMissing = iMissing;
		}
	}
	if(pBest == NULL)
		return false;
	const int iTurn = GC.getGame().getGameTurn();
	kState.m_iTargetPlot = pBest->plot()->GetPlotIndex();
	kState.m_iGap = iBestMissing;
	kState.m_iReadyTurn = iTurn + iBestReady;
	if(kState.m_iFailedPlot == kState.m_iTargetPlot)
		kState.m_iFailedPlot = -1;
	HumanizedSiege kSiege;
	HumanizedWar::PrepareSiege(kPlayer, pBest, kSiege);
	Log(kPlayer, "prepare started", CvString::format("value per turn %d ready in %d, %s", iBestScore, iBestReady, SiegeText(kSiege).c_str()), iBestMissing);
	if(kSiege.bReadyNow)
	{
		HumanizedWar::Launch(kPlayer, kSiege);
		NoteLaunch(kPlayer, kState, kSiege);
		kState.m_iGap = 0;
		strWhy = "launched, " + SiegeText(kSiege);
		return true;
	}
	int iReady = 0;
	CvString strNo;
	Feasible(kPlayer, kSiege, &kState, iReady, strNo);
	strWhy.Format("ready in %d, %s", iReady, SiegeText(kSiege).c_str());
	return true;
}

bool HoldsAtWall(const CvPlayer& kPlayer, const CvCity* pCity)
{
	if(pCity == NULL || !HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_NO_ABORT_AT_WALL", kPlayer.GetID()))
		return false;
	const int iRange = HumanizedWar::CityZone(pCity, kPlayer.getTeam()) + 2;
	if(HumanizedWar::AccessFallTurns(kPlayer, pCity, iRange) > 2)
		return false;
	int iLoop = 0;
	for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pUnit->getDomainType() == DOMAIN_LAND && pUnit->IsCombatUnit() && !pUnit->IsCanAttackRanged() && !pUnit->isNoCapture() && plotDistance(pUnit->getX(), pUnit->getY(), pCity->getX(), pCity->getY()) <= iRange)
			return true;
	}
	return false;
}

void UpdateCampaign(CvPlayer& kPlayer, CvHumanizedPlanState& kState, CvString& strWhy)
{
	const CvHumanizedWarState& kWar = kPlayer.GetHumanizedWar();
	kState.m_iTargetPlot = kWar.m_iTargetPlot;
	CvCity* pTarget = PlotCity(kWar.m_iTargetPlot);
	HumanizedSiege kSiege;
	if(!AtWarWith(kPlayer, pTarget) || !HumanizedWar::PrepareSiege(kPlayer, pTarget, kSiege))
		return;
	const int iMissing = (int)kSiege.aeMissing.size();
	if(kSiege.bReadyNow || iMissing == 0)
	{
		kState.m_iGap = 0;
		strWhy = "force holds, " + SiegeText(kSiege);
		return;
	}
	if(HoldsAtWall(kPlayer, pTarget))
	{
		kState.m_iGap = 0;
		ClearOrders(kState);
		strWhy = "holds at wall, " + SiegeText(kSiege);
		return;
	}
	if(!kSiege.bFeasible)
	{
		Log(kPlayer, "force limit", SiegeText(kSiege), iMissing);
		HumanizedWar::AbortCampaign(kPlayer, "force limit");
		return;
	}
	const int iReady = Assign(kPlayer, kSiege, &kState);
	if(iReady < 0)
	{
		HumanizedWar::AbortCampaign(kPlayer, "no city can build");
		return;
	}
	const bool bPaid = BankCovers(kPlayer, iReady + kSiege.iFallTurns, iMissing);
	if(!bPaid)
		ClearOrders(kState);
	if(!TrackProgress(kPlayer, kState, iMissing, iReady))
	{
		HumanizedWar::AbortCampaign(kPlayer, "reinforcements fall behind");
		return;
	}
	strWhy.Format("%s, ready in %d, %s", bPaid ? "reinforcing" : "no reinforcements, treasury", iReady, SiegeText(kSiege).c_str());
}

bool Consolidated(CvPlayer& kPlayer, const CvHumanizedPlanState& kState)
{
	const CvCity* pCity = PlotCity(kState.m_iCapturedPlot);
	if(pCity == NULL || pCity->getOwner() != kPlayer.GetID())
		return true;
	return HumanizedWar::LandDefenders(pCity->plot(), kPlayer.GetID()) > 0 && !kPlayer.IsEmpireUnhappy();
}
}

CvHumanizedPlanState::CvHumanizedPlanState()
{
	Reset();
}

void CvHumanizedPlanState::Reset()
{
	m_iVictory = PLAN_VICTORY_SCIENCE;
	m_iMode = PLAN_MODE_DEVELOP;
	m_iModeTurn = 0;
	m_iTargetPlot = -1;
	m_iReadyTurn = 0;
	m_iGap = 0;
	m_iFailedPlot = -1;
	m_iFailedGap = 0;
	m_iFailedFall = 0;
	m_iLaunchFall = 0;
	m_iCapturedPlot = -1;
	m_aiOrderCity.clear();
	m_aiOrderUnit.clear();
}

void CvHumanizedPlanState::Read(FDataStream& kStream)
{
	Reset();
	int iVersion = 0;
	kStream >> iVersion;
	if(iVersion >= 2)
		kStream >> m_iVictory;
	kStream >> m_iMode;
	kStream >> m_iModeTurn;
	kStream >> m_iTargetPlot;
	kStream >> m_iReadyTurn;
	kStream >> m_iGap;
	kStream >> m_iFailedPlot;
	kStream >> m_iFailedGap;
	kStream >> m_iCapturedPlot;
	if(iVersion < 2)
		return;
	int iCount = 0;
	kStream >> iCount;
	for(int i = 0; i < iCount; i++)
	{
		int iCity = 0;
		int iUnit = 0;
		kStream >> iCity;
		kStream >> iUnit;
		m_aiOrderCity.push_back(iCity);
		m_aiOrderUnit.push_back(iUnit);
	}
	if(iVersion < 3)
		return;
	kStream >> m_iFailedFall;
	kStream >> m_iLaunchFall;
}

void CvHumanizedPlanState::Write(FDataStream& kStream) const
{
	kStream << PLAN_STATE_VERSION;
	kStream << m_iVictory;
	kStream << m_iMode;
	kStream << m_iModeTurn;
	kStream << m_iTargetPlot;
	kStream << m_iReadyTurn;
	kStream << m_iGap;
	kStream << m_iFailedPlot;
	kStream << m_iFailedGap;
	kStream << m_iCapturedPlot;
	kStream << (int)m_aiOrderCity.size();
	for(size_t i = 0; i < m_aiOrderCity.size(); i++)
	{
		kStream << m_aiOrderCity[i];
		kStream << m_aiOrderUnit[i];
	}
	kStream << m_iFailedFall;
	kStream << m_iLaunchFall;
}

bool HumanizedPlan::IsActive(const CvPlayer& kPlayer)
{
	return HumanizedWar::IsActive(kPlayer);
}

void HumanizedPlan::DoTurn(CvPlayer& kPlayer)
{
	if(!IsActive(kPlayer))
		return;
	CvHumanizedPlanState& kState = kPlayer.GetHumanizedPlan();
	const int iTurn = GC.getGame().getGameTurn();
	ClearOrders(kState);
	const HumanizedVictory eVictory = ChooseVictory(kPlayer);
	if(eVictory != kState.m_iVictory)
	{
		Log(kPlayer, "victory", CvString::format("%s -> %s", VICTORY_POLICIES[kState.m_iVictory].szName, VICTORY_POLICIES[eVictory].szName), iTurn);
		kState.m_iVictory = eVictory;
	}
	const VictoryPolicy& kPolicy = VICTORY_POLICIES[eVictory];
	int iThreat = 0;
	int iDefense = 0;
	const CvCity* pThreatened = ThreatenedCity(kPlayer, iThreat, iDefense);
	const bool bDefend = pThreatened != NULL;
	const CvHumanizedWarState& kWar = kPlayer.GetHumanizedWar();
	CvString strWhy;
	HumanizedPlanMode eMode = PLAN_MODE_DEVELOP;
	if(kWar.m_iStage > 0)
		UpdateCampaign(kPlayer, kState, strWhy);
	if(kWar.m_iStage > 0)
		eMode = PLAN_MODE_CAMPAIGN;
	else if(kState.m_iCapturedPlot >= 0 && !Consolidated(kPlayer, kState))
	{
		eMode = PLAN_MODE_CONSOLIDATE;
		const CvCity* pCity = PlotCity(kState.m_iCapturedPlot);
		strWhy.Format("%s defenders %d unhappy %d", pCity ? pCity->getNameKey() : "-", pCity ? HumanizedWar::LandDefenders(pCity->plot(), kPlayer.GetID()) : 0, kPlayer.IsEmpireUnhappy() ? 1 : 0);
	}
	else
	{
		kState.m_iCapturedPlot = -1;
		if(kState.m_iTargetPlot >= 0 && ContinuePrepare(kPlayer, kState, bDefend, strWhy))
			eMode = kWar.m_iStage > 0 ? PLAN_MODE_CAMPAIGN : PLAN_MODE_PREPARE;
		else if(!bDefend && HumanizedEconomy::HasSettleSite(kPlayer))
		{
			eMode = PLAN_MODE_EXPAND;
			strWhy.Format("cities %d", kPlayer.getNumCities());
		}
		else if(!bDefend && StartPrepare(kPlayer, kState, kPolicy, strWhy))
			eMode = kWar.m_iStage > 0 ? PLAN_MODE_CAMPAIGN : PLAN_MODE_PREPARE;
		else
			strWhy = CvString::format("cities %d, ", kPlayer.getNumCities()) + strWhy;
	}
	if(bDefend && eMode != PLAN_MODE_CAMPAIGN)
	{
		eMode = PLAN_MODE_DEFEND;
		strWhy.Format("%s threat %d defense %d", pThreatened->getNameKey(), iThreat, iDefense);
	}
	if(eMode != kState.m_iMode)
	{
		Log(kPlayer, "mode", CvString::format("%s -> %s, %s %s", MODE_NAMES[kState.m_iMode], MODE_NAMES[eMode], VICTORY_POLICIES[eVictory].szName, strWhy.c_str()), iTurn - kState.m_iModeTurn);
		kState.m_iMode = eMode;
		kState.m_iModeTurn = iTurn;
	}
	for(size_t i = 0; i < kState.m_aiOrderCity.size(); i++)
	{
		CvCity* pCity = kPlayer.getCity(kState.m_aiOrderCity[i]);
		if(pCity && pCity->getProductionUnit() != (UnitTypes)kState.m_aiOrderUnit[i])
			pCity->AI_setChooseProductionDirty(true);
	}
}

HumanizedVictory HumanizedPlan::Victory(const CvPlayer& kPlayer)
{
	return (HumanizedVictory)const_cast<CvPlayer&>(kPlayer).GetHumanizedPlan().m_iVictory;
}

HumanizedPlanMode HumanizedPlan::Mode(const CvPlayer& kPlayer)
{
	return (HumanizedPlanMode)const_cast<CvPlayer&>(kPlayer).GetHumanizedPlan().m_iMode;
}

const CvPlot* HumanizedPlan::Target(const CvPlayer& kPlayer)
{
	const int iPlot = const_cast<CvPlayer&>(kPlayer).GetHumanizedPlan().m_iTargetPlot;
	return iPlot >= 0 ? GC.getMap().plotByIndex(iPlot) : NULL;
}

UnitTypes HumanizedPlan::CityOrder(CvPlayer& kPlayer, CvCity* pCity)
{
	const UnitTypes eCurrent = pCity->getProductionUnit();
	if(eCurrent != NO_UNIT && GC.getUnitInfo(eCurrent)->GetCombat() > 0)
		return NO_UNIT;
	const CvHumanizedPlanState& kState = kPlayer.GetHumanizedPlan();
	for(size_t i = 0; i < kState.m_aiOrderCity.size(); i++)
	{
		if(kState.m_aiOrderCity[i] != pCity->GetID())
			continue;
		const UnitTypes eUnit = (UnitTypes)kState.m_aiOrderUnit[i];
		return pCity->canTrain(eUnit) ? eUnit : NO_UNIT;
	}
	return NO_UNIT;
}

void HumanizedPlan::DoPurchases(CvPlayer& kPlayer)
{
	if(!IsActive(kPlayer))
		return;
	const CvHumanizedPlanState& kState = kPlayer.GetHumanizedPlan();
	CvCity* pTarget = PlotCity(kState.m_iTargetPlot);
	if(kState.m_aiOrderCity.empty() || !AtWarWith(kPlayer, pTarget))
		return;
	HumanizedSiege kSiege;
	if(!HumanizedWar::PrepareSiege(kPlayer, pTarget, kSiege) || kSiege.aeMissing.empty())
		return;
	const int iReady = Assign(kPlayer, kSiege, NULL);
	if(iReady < 0)
		return;
	for(size_t i = 0; i < kState.m_aiOrderCity.size(); i++)
	{
		CvCity* pCity = kPlayer.getCity(kState.m_aiOrderCity[i]);
		const UnitTypes eUnit = (UnitTypes)kState.m_aiOrderUnit[i];
		if(pCity == NULL || !pCity->IsCanPurchase(true, true, eUnit, NO_BUILDING, NO_PROJECT, YIELD_GOLD))
			continue;
		const int iCost = pCity->GetPurchaseCost(eUnit);
		if(!BankCovers(kPlayer, iReady + kSiege.iFallTurns, (int)kSiege.aeMissing.size(), iCost))
			continue;
		Log(kPlayer, "plan buy", CvString::format("%s in %s", GC.getUnitInfo(eUnit)->GetType(), pCity->getNameKey()), iCost);
		pCity->Purchase(eUnit, NO_BUILDING, NO_PROJECT, YIELD_GOLD);
	}
}

int HumanizedPlan::ArmyStrength(const CvPlayer& kViewer, const CvPlayer& kOther)
{
	const int iMight = kOther.GetMilitaryMight();
	if(kOther.GetID() != kViewer.GetID() && !GET_TEAM(kViewer.getTeam()).isHasMet(kOther.getTeam()))
		return iMight;
	const int iMultiplier = std::min(200, 100 + Isqrt(std::max(0, kOther.GetTreasury()->GetGold())));
	return iMight * 100 / iMultiplier;
}

void HumanizedPlan::NoteCampaignEnd(CvPlayer& kPlayer, const CvPlot* pTarget, bool bWon)
{
	CvHumanizedPlanState& kState = kPlayer.GetHumanizedPlan();
	if(bWon && pTarget)
		kState.m_iCapturedPlot = pTarget->GetPlotIndex();
	else if(pTarget && kState.m_iGap > 0)
	{
		kState.m_iFailedPlot = pTarget->GetPlotIndex();
		kState.m_iFailedGap = kState.m_iGap;
		kState.m_iFailedFall = 0;
	}
	else if(pTarget && kState.m_iLaunchFall > 0)
	{
		kState.m_iFailedPlot = pTarget->GetPlotIndex();
		kState.m_iFailedGap = 0;
		kState.m_iFailedFall = kState.m_iLaunchFall;
	}
	kState.m_iLaunchFall = 0;
	Log(kPlayer, bWon ? "campaign won" : "campaign lost", CvString::format("target %d:%d gap %d", pTarget ? pTarget->getX() : -1, pTarget ? pTarget->getY() : -1, kState.m_iGap), kState.m_iCapturedPlot);
	kState.m_iTargetPlot = -1;
	kState.m_iGap = 0;
	kState.m_iReadyTurn = 0;
	ClearOrders(kState);
}
