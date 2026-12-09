#include "CvGameCoreDLLPCH.h"
#include "CvPlayerAI.h"
#include "CvGameCoreUtils.h"
#include "CvTypes.h"
#include "CvUnitMovement.h"
#include "CvMinorCivAI.h"
#include "HumanizedEconomy.h"
#include "HumanizedJournal.h"
#include "HumanizedWar.h"
#include "HumanizedExplore.h"
#include "HumanizedTactics.h"
#include "LintFree.h"

namespace
{
const int MAX_STEPS = 8;
const int FRONTIER_RANGE = 30;
const int SAFE_RANGE = 6;
const int GOODY_PATHS = 4;

struct Node
{
	int iLeft;
	int iParent;
};

void Log(const CvPlayer& kPlayer, const char* szKind, const CvString& strWhat, int iValue)
{
	CvString strEntry;
	strEntry.Format("explore, %s, %s, %d", szKind, strWhat.c_str(), iValue);
	HumanizedJournal::AiLog(kPlayer.GetID(), strEntry.c_str());
	FILogFile* pLog = GC.getLogging() && GC.getAILogging() ? LOGFILEMGR.GetLog("HumanizedExploreLog.csv", FILogFile::kDontTimeStamp) : NULL;
	if(!pLog)
		return;
	CvString strLog;
	strLog.Format("%03d, %d, %s", GC.getGame().getElapsedGameTurns(), (int)kPlayer.GetID(), strEntry.c_str());
	pLog->Msg(strLog);
}

int Distance(const CvPlot* pA, const CvPlot* pB)
{
	return plotDistance(pA->getX(), pA->getY(), pB->getX(), pB->getY());
}

bool MinorTrespass(const CvPlayer& kPlayer, const CvPlot* pPlot)
{
	const PlayerTypes eOwner = pPlot->getOwner();
	if(eOwner == NO_PLAYER || !GET_PLAYER(eOwner).isMinorCiv() || kPlayer.GetPlayerTraits()->IsAngerFreeIntrusionOfCityStates())
		return false;
	CvMinorCivAI* pMinor = GET_PLAYER(eOwner).GetMinorCivAI();
	return !pMinor->IsPlayerHasOpenBorders(kPlayer.GetID()) && pMinor->GetAngerFreeIntrusionCounter(kPlayer.GetID()) == 0 && !pMinor->IsAtWarWithPlayersTeam(kPlayer.GetID());
}

struct Danger
{
	std::vector<const CvUnit*> aUnits;
	std::vector<const CvCity*> aCities;
};

void CollectDanger(const CvPlayer& kPlayer, Danger& kDanger)
{
	kDanger.aUnits.clear();
	kDanger.aCities.clear();
	const TeamTypes eTeam = kPlayer.getTeam();
	for(int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
	{
		CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || !GET_TEAM(eTeam).isAtWar(kOther.getTeam()))
			continue;
		int iLoop = 0;
		for(const CvUnit* pUnit = kOther.firstUnit(&iLoop); pUnit != NULL; pUnit = kOther.nextUnit(&iLoop))
		{
			if(!pUnit->isDelayedDeath() && pUnit->IsCanAttack() && pUnit->plot()->isVisible(eTeam) && !pUnit->isInvisible(eTeam, false))
				kDanger.aUnits.push_back(pUnit);
		}
		for(const CvCity* pCity = kOther.firstCity(&iLoop); pCity != NULL; pCity = kOther.nextCity(&iLoop))
		{
			if(pCity->plot()->isRevealed(eTeam))
				kDanger.aCities.push_back(pCity);
		}
	}
}

bool NearDanger(const Danger& kDanger, const CvPlot* pPlot)
{
	for(size_t i = 0; i < kDanger.aUnits.size(); i++)
	{
		if(Distance(kDanger.aUnits[i]->plot(), pPlot) <= SAFE_RANGE)
			return true;
	}
	return false;
}

int Gain(const CvPlayer& kPlayer, const CvUnit* pUnit, const CvPlot* pPlot)
{
	const TeamTypes eTeam = kPlayer.getTeam();
	const int iRange = pUnit->visibilityRange();
	int iGain = 0;
	for(int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for(int iDY = -iRange; iDY <= iRange; iDY++)
		{
			const CvPlot* pLoop = plotXYWithRangeCheck(pPlot->getX(), pPlot->getY(), iDX, iDY, iRange);
			if(pLoop && !pLoop->isRevealed(eTeam) && pPlot->canSeePlot(pLoop, eTeam, iRange, NO_DIRECTION))
				iGain++;
		}
	}
	return iGain;
}

bool Walkable(const CvUnit* pUnit, const CvPlot* pPlot)
{
	const bool bSea = pUnit->getDomainType() == DOMAIN_SEA;
	if(pPlot->isImpassable() || pPlot->isWater() != bSea || !pUnit->canEnterTerrain(*pPlot) || pPlot->isVisibleEnemyUnit(pUnit->getOwner()))
		return false;
	return !pPlot->isCity() || pPlot->isFriendlyCity(*pUnit, false);
}

bool CanEnd(const CvUnit* pUnit, const CvPlot* pPlot)
{
	for(int i = 0; i < pPlot->getNumUnits(); i++)
	{
		const CvUnit* pOther = pPlot->getUnitByIndex(i);
		if(pOther && pOther != pUnit && pOther->getOwner() == pUnit->getOwner() && pOther->IsCombatUnit() && pOther->getDomainType() == pUnit->getDomainType())
			return false;
	}
	return true;
}

void Reachable(const CvUnit* pUnit, std::map<int, Node>& aNodes)
{
	aNodes.clear();
	const int iBase = pUnit->baseMoves();
	const int iFull = iBase * GC.getMOVE_DENOMINATOR();
	const TeamTypes eTeam = pUnit->getTeam();
	Node kStart = {pUnit->getMoves(), -1};
	aNodes[pUnit->plot()->GetPlotIndex()] = kStart;
	std::vector<const CvPlot*> apOpen(1, pUnit->plot());
	while(!apOpen.empty())
	{
		size_t iPick = 0;
		for(size_t i = 1; i < apOpen.size(); i++)
		{
			if(aNodes[apOpen[i]->GetPlotIndex()].iLeft > aNodes[apOpen[iPick]->GetPlotIndex()].iLeft)
				iPick = i;
		}
		const CvPlot* pAt = apOpen[iPick];
		apOpen.erase(apOpen.begin() + iPick);
		const int iLeft = aNodes[pAt->GetPlotIndex()].iLeft;
		if(iLeft <= 0)
			continue;
		for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
		{
			const CvPlot* pTo = plotDirection(pAt->getX(), pAt->getY(), (DirectionTypes)iDir);
			if(pTo == NULL || !pTo->isRevealed(eTeam) || !Walkable(pUnit, pTo))
				continue;
			const bool bStop = CvUnitMovement::ConsumesAllMoves(pUnit, pAt, pTo) || CvUnitMovement::IsSlowedByZOC(pUnit, pAt, pTo);
			const int iNext = bStop ? 0 : std::max(0, iLeft - CvUnitMovement::MovementCost(pUnit, pAt, pTo, iBase, iFull, iLeft));
			std::map<int, Node>::iterator it = aNodes.find(pTo->GetPlotIndex());
			if(it == aNodes.end() || iNext > it->second.iLeft)
			{
				Node kNode = {iNext, pAt->GetPlotIndex()};
				aNodes[pTo->GetPlotIndex()] = kNode;
				apOpen.push_back(pTo);
			}
		}
	}
}

bool WarLand(const CvPlayer& kPlayer, const CvPlot* pPlot)
{
	const PlayerTypes eOwner = pPlot->getOwner();
	return eOwner != NO_PLAYER && eOwner != kPlayer.GetID() && GET_TEAM(kPlayer.getTeam()).isAtWar(GET_PLAYER(eOwner).getTeam());
}

bool CampSide(const CvPlayer& kPlayer, const CvPlot* pPlot)
{
	const ImprovementTypes eCamp = (ImprovementTypes)GC.getBARBARIAN_CAMP_IMPROVEMENT();
	const TeamTypes eTeam = kPlayer.getTeam();
	for(int iDir = -1; iDir < NUM_DIRECTION_TYPES && eCamp != NO_IMPROVEMENT; iDir++)
	{
		const CvPlot* pLoop = iDir < 0 ? pPlot : plotDirection(pPlot->getX(), pPlot->getY(), (DirectionTypes)iDir);
		if(pLoop && pLoop->getRevealedImprovementType(eTeam) == eCamp && !(pLoop->isVisible(eTeam) && pLoop->getNumUnits() == 0))
			return true;
	}
	return false;
}

bool Safe(const CvPlayer& kPlayer, const HumanizedTactics::Danger& kDanger, const CvUnit* pUnit, const CvPlot* pPlot)
{
	return !WarLand(kPlayer, pPlot) && !CampSide(kPlayer, pPlot) && kDanger.Incoming(pUnit, pPlot) <= 0;
}

int EndScore(const CvPlayer& kPlayer, const CvUnit* pUnit, const HumanizedTactics::Danger& kDanger, const CvPlot* pPlot, int iGain)
{
	if(!CanEnd(pUnit, pPlot) || !Safe(kPlayer, kDanger, pUnit, pPlot))
		return -1;
	if(MinorTrespass(kPlayer, pPlot))
		return iGain * 4;
	const int iCover = pUnit->getDomainType() == DOMAIN_LAND ? pPlot->defenseModifier(kPlayer.getTeam(), false) / 25 : 0;
	return 1 + iGain * 8 + iCover;
}

const CvPlot* FirstStep(const CvUnit* pUnit, const std::map<int, Node>& aNodes, const CvPlot* pGoal)
{
	const int iHere = pUnit->plot()->GetPlotIndex();
	int iAt = pGoal->GetPlotIndex();
	for(int iGuard = 0; iGuard < 64; iGuard++)
	{
		std::map<int, Node>::const_iterator it = aNodes.find(iAt);
		if(it == aNodes.end())
			return NULL;
		if(it->second.iParent == iHere)
			return GC.getMap().plotByIndexUnchecked(iAt);
		if(it->second.iParent < 0)
			return NULL;
		iAt = it->second.iParent;
	}
	return NULL;
}

bool Passable(const CvUnit* pUnit, const CvPlot* pTo, TeamTypes eTeam)
{
	return pTo != NULL && pTo->isRevealed(eTeam) && !pTo->isImpassable() && pTo->isWater() == (pUnit->getDomainType() == DOMAIN_SEA) && !(pTo->isCity() && !pTo->isFriendlyCity(*pUnit, false));
}

const CvPlot* Frontier(const CvPlayer& kPlayer, const CvUnit* pUnit, const HumanizedTactics::Danger& kDanger)
{
	const TeamTypes eTeam = kPlayer.getTeam();
	std::set<int> aiSeen;
	std::vector<const CvPlot*> apLayer(1, pUnit->plot());
	aiSeen.insert(pUnit->plot()->GetPlotIndex());
	for(int iDepth = 0; iDepth < FRONTIER_RANGE && !apLayer.empty(); iDepth++)
	{
		const CvPlot* pBest = NULL;
		int iBest = 0;
		std::vector<const CvPlot*> apNext;
		for(size_t i = 0; i < apLayer.size(); i++)
		{
			const CvPlot* pAt = apLayer[i];
			if(iDepth > 0 && !WarLand(kPlayer, pAt))
			{
				const int iGain = Gain(kPlayer, pUnit, pAt) * (MinorTrespass(kPlayer, pAt) ? 1 : 2);
				if(iGain > iBest && Safe(kPlayer, kDanger, pUnit, pAt))
				{
					iBest = iGain;
					pBest = pAt;
				}
			}
			for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
			{
				const CvPlot* pTo = plotDirection(pAt->getX(), pAt->getY(), (DirectionTypes)iDir);
				if(Passable(pUnit, pTo, eTeam) && !WarLand(kPlayer, pTo) && aiSeen.insert(pTo->GetPlotIndex()).second)
					apNext.push_back(pTo);
			}
		}
		if(pBest)
			return pBest;
		apLayer.swap(apNext);
	}
	return NULL;
}

std::map<int, int>& Claims(PlayerTypes ePlayer)
{
	static std::map<int, int> s_aClaims[MAX_PLAYERS];
	return s_aClaims[ePlayer];
}

const CvPlot* BestGoody(const CvPlayer& kPlayer, CvUnit* pUnit, const HumanizedTactics::Danger& kDanger)
{
	if(pUnit->getDomainType() != DOMAIN_LAND)
		return NULL;
	const TeamTypes eTeam = kPlayer.getTeam();
	std::map<int, int>& aClaims = Claims(kPlayer.GetID());
	std::vector< std::pair<int, const CvPlot*> > aCandidates;
	for(int iPlot = 0; iPlot < GC.getMap().numPlots(); iPlot++)
	{
		const CvPlot* pPlot = GC.getMap().plotByIndexUnchecked(iPlot);
		if(!pPlot->isRevealedGoody(eTeam) || pPlot->getArea() != pUnit->getArea() || WarLand(kPlayer, pPlot))
			continue;
		std::map<int, int>::const_iterator it = aClaims.find(iPlot);
		if(it != aClaims.end() && it->second != pUnit->GetID())
			continue;
		const int iDistance = Distance(pUnit->plot(), pPlot);
		if(iDistance <= FRONTIER_RANGE)
			aCandidates.push_back(std::make_pair(iDistance, pPlot));
	}
	std::sort(aCandidates.begin(), aCandidates.end());
	const CvPlot* pBest = NULL;
	int iBest = MAX_INT;
	for(size_t i = 0; i < aCandidates.size() && i < GOODY_PATHS; i++)
	{
		const CvPlot* pPlot = aCandidates[i].second;
		int iTurns = 0;
		if(!Safe(kPlayer, kDanger, pUnit, pPlot) || !pUnit->GeneratePath(pPlot, 0, false, &iTurns))
			continue;
		if(iTurns < iBest)
		{
			iBest = iTurns;
			pBest = pPlot;
		}
	}
	if(pBest)
		aClaims[pBest->GetPlotIndex()] = pUnit->GetID();
	return pBest;
}

bool TravelTo(const CvPlayer& kPlayer, CvUnit* pUnit, const HumanizedTactics::Danger& kDanger, const CvPlot* pGoal, const char* szKind)
{
	int iTurns = 0;
	if(!pUnit->GeneratePath(pGoal, 0, false, &iTurns))
		return false;
	const CvPathNodeArray& kPath = pUnit->GetPathNodeArray();
	const CvPlot* pEnd = NULL;
	const CvPlot* pTrespass = NULL;
	for(int i = (int)kPath.size() - 1; i >= 0; i--)
	{
		if(kPath[i].m_iData2 > 1)
			break;
		const CvPlot* pPlot = GC.getMap().plot(kPath[i].m_iX, kPath[i].m_iY);
		if(pPlot == NULL || pPlot == pUnit->plot() || !CanEnd(pUnit, pPlot) || !Safe(kPlayer, kDanger, pUnit, pPlot))
			continue;
		if(MinorTrespass(kPlayer, pPlot))
			pTrespass = pPlot;
		else
			pEnd = pPlot;
	}
	if(pEnd == NULL)
		pEnd = pTrespass;
	if(pEnd == NULL)
		return false;
	Log(kPlayer, szKind, CvString::format("%s %d from %d:%d to %d:%d goal %d:%d", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pUnit->getX(), pUnit->getY(), pEnd->getX(), pEnd->getY(), pGoal->getX(), pGoal->getY()), iTurns);
	pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), pEnd->getX(), pEnd->getY());
	return true;
}

void Finish(CvUnit* pUnit)
{
	if(pUnit->isDelayedDeath())
		return;
	pUnit->SetTurnProcessed(true);
	if(pUnit->GetLengthMissionQueue() > 0)
		pUnit->ClearMissionQueue();
	if(pUnit->canMove())
		pUnit->PushMission(CvTypes::getMISSION_SKIP());
}

bool Shelter(const CvPlayer& kPlayer, CvUnit* pUnit, const HumanizedTactics::Danger& kDanger, const std::map<int, Node>& aNodes)
{
	const int iHP = pUnit->GetCurrHitPoints();
	const CvPlot* pBest = NULL;
	int iBestHit = MAX_INT;
	int iBestTie = MIN_INT;
	for(std::map<int, Node>::const_iterator it = aNodes.begin(); it != aNodes.end(); ++it)
	{
		const CvPlot* pPlot = GC.getMap().plotByIndexUnchecked(it->first);
		if(pPlot != pUnit->plot() && !CanEnd(pUnit, pPlot))
			continue;
		const int iHit = std::min(kDanger.Incoming(pUnit, pPlot), iHP);
		const int iTie = (WarLand(kPlayer, pPlot) ? 0 : 8) + (CampSide(kPlayer, pPlot) ? 0 : 4) + (MinorTrespass(kPlayer, pPlot) ? 0 : 2) + (pPlot->getOwner() == kPlayer.GetID() ? 1 : 0);
		if(iHit < iBestHit || (iHit == iBestHit && iTie > iBestTie))
		{
			iBestHit = iHit;
			iBestTie = iTie;
			pBest = pPlot;
		}
	}
	if(pBest == NULL)
		return false;
	Log(kPlayer, "shelter", CvString::format("%s %d from %d:%d to %d:%d hp %d incoming %d", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pUnit->getX(), pUnit->getY(), pBest->getX(), pBest->getY(), iHP, iBestHit), iBestHit);
	if(pBest != pUnit->plot())
		pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), pBest->getX(), pBest->getY());
	return true;
}

bool ExploreUnit(const CvPlayer& kPlayer, CvUnit* pUnit, const HumanizedTactics::Danger& kDanger)
{
	std::map<int, Node> aNodes;
	std::set<int> aiVisited;
	for(int iStep = 0; iStep < MAX_STEPS && !pUnit->isDelayedDeath() && pUnit->canMove(); iStep++)
	{
		aiVisited.insert(pUnit->plot()->GetPlotIndex());
		Reachable(pUnit, aNodes);
		const CvPlot* pGoody = BestGoody(kPlayer, pUnit, kDanger);
		if(pGoody && aNodes.count(pGoody->GetPlotIndex()) == 0)
			return TravelTo(kPlayer, pUnit, kDanger, pGoody, "goody") || Shelter(kPlayer, pUnit, kDanger, aNodes);
		if(pGoody)
		{
			const CvPlot* pStep = FirstStep(pUnit, aNodes, pGoody);
			if(pStep == NULL)
				return Shelter(kPlayer, pUnit, kDanger, aNodes);
			Log(kPlayer, "goody", CvString::format("%s %d from %d:%d to %d:%d goal %d:%d", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pUnit->getX(), pUnit->getY(), pStep->getX(), pStep->getY(), pGoody->getX(), pGoody->getY()), 0);
			const CvPlot* pFrom = pUnit->plot();
			pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), pStep->getX(), pStep->getY());
			if(pUnit->isDelayedDeath() || pUnit->plot() == pFrom)
				return true;
			continue;
		}
		const CvPlot* pBest = NULL;
		int iBest = 0;
		int iBestGain = 0;
		for(std::map<int, Node>::const_iterator it = aNodes.begin(); it != aNodes.end(); ++it)
		{
			const CvPlot* pPlot = GC.getMap().plotByIndexUnchecked(it->first);
			if(pPlot == pUnit->plot() || aiVisited.count(it->first) > 0)
				continue;
			const int iGain = Gain(kPlayer, pUnit, pPlot);
			const int iScore = iGain > 0 ? EndScore(kPlayer, pUnit, kDanger, pPlot, iGain) : -1;
			if(iScore > iBest)
			{
				iBest = iScore;
				pBest = pPlot;
				iBestGain = iGain;
			}
		}
		if(pBest == NULL)
		{
			const CvPlot* pGoal = Frontier(kPlayer, pUnit, kDanger);
			if(pGoal && TravelTo(kPlayer, pUnit, kDanger, pGoal, "frontier"))
				return true;
			if(Safe(kPlayer, kDanger, pUnit, pUnit->plot()) && !MinorTrespass(kPlayer, pUnit->plot()))
				return pGoal != NULL;
			return Shelter(kPlayer, pUnit, kDanger, aNodes);
		}
		const CvPlot* pStep = FirstStep(pUnit, aNodes, pBest);
		if(pStep == NULL)
			return Shelter(kPlayer, pUnit, kDanger, aNodes);
		Log(kPlayer, "step", CvString::format("%s %d from %d:%d to %d:%d goal %d:%d gain %d", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pUnit->getX(), pUnit->getY(), pStep->getX(), pStep->getY(), pBest->getX(), pBest->getY(), iBestGain), iBest);
		const CvPlot* pBefore = pUnit->plot();
		pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), pStep->getX(), pStep->getY());
		if(pUnit->isDelayedDeath() || pUnit->plot() == pBefore)
			return true;
	}
	if(!pUnit->isDelayedDeath() && pUnit->canMove() && !Safe(kPlayer, kDanger, pUnit, pUnit->plot()))
	{
		Reachable(pUnit, aNodes);
		Shelter(kPlayer, pUnit, kDanger, aNodes);
	}
	return true;
}

bool Explorer(const CvUnit* pUnit)
{
	const UnitAITypes eAI = pUnit->AI_getUnitAIType();
	if(pUnit->getDomainType() == DOMAIN_LAND)
		return eAI == UNITAI_EXPLORE && !pUnit->isEmbarked();
	return pUnit->getDomainType() == DOMAIN_SEA && eAI == UNITAI_EXPLORE_SEA;
}

bool IdleWarship(const CvPlayer& kPlayer, const CvUnit* pUnit)
{
	if(pUnit->getDomainType() != DOMAIN_SEA || !pUnit->IsCombatUnit() || pUnit->getArmyID() != FFreeList::INVALID_INDEX)
		return false;
	const UnitAITypes eAI = pUnit->AI_getUnitAIType();
	if(eAI != UNITAI_ATTACK_SEA && eAI != UNITAI_RESERVE_SEA)
		return false;
	return HumanizedWar::CampaignGoal(kPlayer, pUnit) == NULL;
}

const CvPlot* HomeWater(const CvPlayer& kPlayer, const CvUnit* pUnit)
{
	std::set<int> aiSeen;
	std::vector<const CvPlot*> apLayer(1, pUnit->plot());
	aiSeen.insert(pUnit->plot()->GetPlotIndex());
	for(int iDepth = 0; iDepth < FRONTIER_RANGE && !apLayer.empty(); iDepth++)
	{
		std::vector<const CvPlot*> apNext;
		for(size_t i = 0; i < apLayer.size(); i++)
		{
			const CvPlot* pAt = apLayer[i];
			if(pAt->getOwner() == kPlayer.GetID() && pAt->isWater() && CanEnd(pUnit, pAt))
				return pAt;
			for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
			{
				const CvPlot* pTo = plotDirection(pAt->getX(), pAt->getY(), (DirectionTypes)iDir);
				if(pTo == NULL || !pTo->isWater() || pTo->isImpassable() || !pTo->isRevealed(kPlayer.getTeam()))
					continue;
				if(aiSeen.insert(pTo->GetPlotIndex()).second)
					apNext.push_back(pTo);
			}
		}
		apLayer.swap(apNext);
	}
	return NULL;
}

void NavyHome(const CvPlayer& kPlayer, CvUnit* pUnit, const HumanizedTactics::Danger& kSafety)
{
	Danger kDanger;
	CollectDanger(kPlayer, kDanger);
	if(NearDanger(kDanger, pUnit->plot()))
		return;
	if(pUnit->plot()->getOwner() == kPlayer.GetID() || (pUnit->plot()->isCity() && pUnit->plot()->getOwner() == kPlayer.GetID()))
	{
		Finish(pUnit);
		return;
	}
	const CvPlot* pHome = HomeWater(kPlayer, pUnit);
	if(pHome == NULL)
		return;
	if(TravelTo(kPlayer, pUnit, kSafety, pHome, "navy home"))
		Finish(pUnit);
}

void LeaveMinor(const CvPlayer& kPlayer, CvUnit* pUnit, const HumanizedTactics::Danger& kDanger)
{
	std::map<int, Node> aNodes;
	Reachable(pUnit, aNodes);
	const CvPlot* pBest = NULL;
	int iBest = -1;
	for(std::map<int, Node>::const_iterator it = aNodes.begin(); it != aNodes.end(); ++it)
	{
		const CvPlot* pPlot = GC.getMap().plotByIndexUnchecked(it->first);
		if(MinorTrespass(kPlayer, pPlot) || !Safe(kPlayer, kDanger, pUnit, pPlot) || !CanEnd(pUnit, pPlot))
			continue;
		const int iScore = it->second.iLeft + (pPlot->getOwner() == kPlayer.GetID() ? 1000 : 0);
		if(iScore > iBest)
		{
			iBest = iScore;
			pBest = pPlot;
		}
	}
	if(pBest == NULL)
		return;
	Log(kPlayer, "leave minor", CvString::format("%s %d from %d:%d to %d:%d", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pUnit->getX(), pUnit->getY(), pBest->getX(), pBest->getY()), iBest);
	pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), pBest->getX(), pBest->getY());
	Finish(pUnit);
}

void LogTrespass(const CvPlayer& kPlayer)
{
	int iLand = 0;
	int iSea = 0;
	int iExplore = 0;
	int iLoop = 0;
	for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pUnit->isDelayedDeath() || pUnit->IsAngerFreeUnit() || !MinorTrespass(kPlayer, pUnit->plot()))
			continue;
		if(Explorer(pUnit))
			iExplore++;
		else if(pUnit->getDomainType() == DOMAIN_SEA)
			iSea++;
		else
			iLand++;
	}
	if(iLand + iSea + iExplore > 0)
		Log(kPlayer, "trespass", CvString::format("explore %d sea %d land %d", iExplore, iSea, iLand), iLand + iSea + iExplore);
}
}

bool HumanizedExplore::Trespass(const CvPlayer& kPlayer, const CvPlot* pPlot)
{
	return MinorTrespass(kPlayer, pPlot);
}

void HumanizedExplore::TurnStart(const CvPlayerAI& kPlayer)
{
	static int s_aiTurn[MAX_PLAYERS] = {0};
	const int iTurn = GC.getGame().getGameTurn() + 1;
	if(s_aiTurn[kPlayer.GetID()] == iTurn)
		return;
	s_aiTurn[kPlayer.GetID()] = iTurn;
	Claims(kPlayer.GetID()).clear();
	if(HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_EXPLORE", kPlayer.GetID()) || HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_NAVY_HOME", kPlayer.GetID()) || HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_CS_LEAVE", kPlayer.GetID()))
		LogTrespass(kPlayer);
}

void HumanizedExplore::Update(CvPlayerAI& kPlayer, const HumanizedTactics::Danger& kDanger)
{
	const bool bExplore = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_EXPLORE", kPlayer.GetID());
	const bool bNavy = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_NAVY_HOME", kPlayer.GetID());
	const bool bLeave = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_CS_LEAVE", kPlayer.GetID());
	if(!bExplore && !bNavy && !bLeave)
		return;
	int iLoop = 0;
	for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pUnit->TurnProcessed() || pUnit->isDelayedDeath() || !pUnit->canMove() || pUnit->IsBusy())
			continue;
		if(bExplore && Explorer(pUnit))
		{
			if(ExploreUnit(kPlayer, pUnit, kDanger))
				Finish(pUnit);
		}
		else if(bNavy && IdleWarship(kPlayer, pUnit))
			NavyHome(kPlayer, pUnit, kDanger);
		else if(bLeave && pUnit->getDomainType() == DOMAIN_LAND && pUnit->IsCombatUnit() && !pUnit->isEmbarked() && !Explorer(pUnit) && HumanizedWar::CampaignGoal(kPlayer, pUnit) == NULL && MinorTrespass(kPlayer, pUnit->plot()))
			LeaveMinor(kPlayer, pUnit, kDanger);
	}
}
