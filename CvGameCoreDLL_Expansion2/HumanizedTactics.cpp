#include "CvGameCoreDLLPCH.h"
#include "CvPlayerAI.h"
#include "CvGameCoreUtils.h"
#include "CvTypes.h"
#include "CvUnitMovement.h"
#include "CvMinorCivAI.h"
#include "HumanizedEconomy.h"
#include "HumanizedExplore.h"
#include "HumanizedJournal.h"
#include "HumanizedPlan.h"
#include "HumanizedWar.h"
#include "HumanizedTactics.h"
#include "LintFree.h"

namespace
{
const int ENGAGE_RANGE = 6;
const int MAX_ACTIONS = 96;
const int WOUNDED_PERCENT = 40;
const int HEAL_PERCENT = 70;
const int TERRAIN_PERCENT = 20;
const int FIGHT_PERCENT = 50;
const int KILL_BONUS_PERCENT = 50;
const int FOCUS_PERCENT = 75;
const int CITY_CAPTURE_VALUE = 2000;
const int APPROACH_COST = 3;
const int CAMPAIGN_PULL = 15;
const int GATHER_PULL = 10;
const int GATHER_STAND = 2;
const int MARCH_STOP = 3;
const int SCREEN_VALUE = 8;
const int IN_RANGE_VALUE = 40;
const int ASSAULT_VALUE = 120;
const int STAGE_STAND = 3;
const int STAGE_PULL = 40;
const int DETOUR_RANGE = 5;
const int CAMP_HUNT_RANGE = 8;
const int CAMP_HUNT_UNIT_RANGE = 10;
const int CAMP_HUNT_TURNS = 6;
const int CAMP_HUNTERS = 2;
const int CAMP_HUNT_HP_PERCENT = 70;
const int SIEGE_READY_VALUE = 60;
const int CAMP_VALUE = 80;
const int TOUCH_RANGE = 6;
const int SIEGE_PRESSURE_PERCENT = 200;
const int SIEGE_FOCUS_PERCENT = 200;
const int LAST_STRIKE_PERCENT = 25;
const int GENERAL_COVER_VALUE = 10;
const int GENERAL_STACK_VALUE = 3;
const int PLAN_SHOT_VALUE = 500;
const int HIT_FIRST_VALUE = 300;
const int RISK_LOG_PERCENT = 50;
const int CLEAR_LIVE_VALUE = 1000;
const int RING_TARGET_PERCENT = 200;
const int HOLD_WALL_VALUE = 60;
const int CHAIN_HIDDEN_COST = 4;
const int CHAIN_FOG_COST = 10;
const int FOG_STEP_COST = 30000;
const int FOG_END_TURN_COST = 15000;
const int SOON_FALL_TURNS = 2;
const int MASS_ATTACK_VALUE = 60;
const int CAPTURER_TARGET_PERCENT = 200;
const int PILLAGE_TIE = 4;
const int FORMATION_TIE = 2;
const int CLEAR_RANGE = 6;
const int CS_LAND_COST = 10;
const int MEMORY_TURNS = 2;
const int TACTICS_STATE_VERSION = 1;

enum ActionType
{
	ACT_NONE,
	ACT_CITY_STRIKE,
	ACT_RANGED,
	ACT_MELEE,
	ACT_ROOM,
	ACT_LAST_STRIKE,
};

struct Target
{
	CvPlot* pPlot;
	CvUnit* pUnit;
	CvCity* pCity;
	int iPotential;
	int iRangedPotential;
	bool bMeleeReach;
	bool bCamp;
	bool bSiege;
};

struct Spot
{
	CvPlot* pPlot;
	int iMoves;
};

struct Action
{
	ActionType eType;
	int iUnitID;
	CvCity* pCity;
	CvPlot* pFrom;
	CvPlot* pTarget;
	int iDealt;
	int iTaken;
	int iValue;
	int iForID;
	int iDeath;
};

struct CapturePlan
{
	const CvPlot* pCity;
	const CvPlot* pHex;
	const CvUnit* pUnit;
	int iVolley;
	int iAfter;
	int iDealt;
	bool bAside;
};

struct Battlefield
{
	std::vector<Target> aTargets;
	std::vector<CvUnit*> aEnemies;
	std::vector<CvCity*> aEnemyCities;
	std::vector<CvUnit*> aOurs;
	std::vector<int> aEnemyCount;
	std::vector<int> aCityCount;
	std::vector<int> aZone;
	std::vector<bool> aZoneOpen;
	std::vector<bool> aFallSoon;
	std::vector<const CvPlot*> aFalling;
	std::vector<const CvPlot*> aEnemyFalling;
	std::vector<const CvPlot*> aEnemyFallSoon;
	int iRisk;
	bool bAssault;
	bool bNoTrade;
	bool bNoTradeSoft;
	bool bRingRisk;
	bool bRingTargets;
	bool bHoldWall;
	bool bPillage;
	bool bRotate;
	bool bStepAside;
	bool bHealCapturer;
	bool bReserveWall;
	bool bHealFirst;
	bool bMassAttack;
	bool bCityTargets;
	bool bFormation;
	bool bCaptureCivilians;
	bool bCaptureStep;
	bool bFogShot;
	bool bAvoidCS;
	bool bRoomSafe;
	bool bHoldWallShoot;
	bool bRotateWounded;
	bool bFocus;
	bool bHiddenGarrison;
	bool bHealSpot;
	bool bAvoidMinor;
	bool bPillageLux;
	bool bPillageSafe;
	bool bScoutSafe;
	bool bWorstRoll;
	bool bTwoTurnCity;
	bool bAllCityStrikes;
	bool bExitBudget;
	bool bPlaceExit;
	bool bWoundedHold;
	bool bWoundedHeal;
	bool bAssaultTiming;
	bool bDoomedFlee;
	bool bGeneralFirst;
	bool bFieldExit;
	bool bReply;
	bool bCsLand;
	bool bMemory;
	std::vector<HumanizedMemo> aRemembered;
	std::vector< std::vector< std::pair<int, int> > > aStrikes;
	std::vector<CvCity*> aGarrison;
	int iGarrisonStrength;
	int iGarrisonRange;
};

void Log(const CvPlayer& kPlayer, const char* szKind, const CvString& strWhat, int iValue)
{
	bool bFile = GC.getLogging() && GC.getAILogging();
	if(!bFile && !HumanizedJournal::IsEnabled())
		return;
	CvString strEntry;
	strEntry.Format("tactics, %s, %s, %d", szKind, strWhat.c_str(), iValue);
	HumanizedJournal::AiLog(kPlayer.GetID(), strEntry.c_str());
	FILogFile* pLog = bFile ? LOGFILEMGR.GetLog("HumanizedTacticsLog.csv", FILogFile::kDontTimeStamp) : NULL;
	if(!pLog)
		return;
	CvString strLog;
	strLog.Format("%03d, %d, %s", GC.getGame().getElapsedGameTurns(), (int)kPlayer.GetID(), strEntry.c_str());
	pLog->Msg(strLog);
}

int UnitValue(const CvUnit* pUnit)
{
	return std::max(20, pUnit->getUnitInfo().GetProductionCost());
}

int CityValue(const CvCity* pCity)
{
	return 300 + 60 * pCity->getPopulation() + (pCity->isCapital() ? 300 : 0);
}

int Strength(const CvUnit* pUnit)
{
	return std::max(pUnit->GetBaseCombatStrength(), pUnit->GetBaseRangedCombatStrength()) * pUnit->GetCurrHitPoints() / pUnit->GetMaxHitPoints();
}

bool IsEnemy(const CvPlayer& kPlayer, PlayerTypes eOther)
{
	return eOther != NO_PLAYER && eOther != kPlayer.GetID() && GET_TEAM(kPlayer.getTeam()).isAtWar(GET_PLAYER(eOther).getTeam());
}

int TurnEndHeal(const CvUnit* pUnit)
{
	if(pUnit->isEmbarked() || !pUnit->IsHurt() || pUnit->isBarbarian())
		return 0;
	const CvPlot* pPlot = pUnit->plot();
	const PlayerTypes eOwner = pPlot->getOwner();
	if(eOwner != NO_PLAYER && eOwner != pUnit->getOwner() && GET_PLAYER(eOwner).getAttritionInsideBorders() > 0 && pUnit->getDomainType() == DOMAIN_LAND && GET_TEAM(pUnit->getTeam()).isAtWar(GET_PLAYER(eOwner).getTeam()))
		return 0;
	int iHeal = pUnit->healRate(pPlot);
	if(pUnit->GetStrategicResourceCombatPenalty() != 0)
		iHeal = std::min(GC.getENEMY_HEAL_RATE(), iHeal);
	return std::min(iHeal, pUnit->getDamage());
}

bool Sees(const CvPlayer& kPlayer, const CvUnit* pUnit)
{
	return pUnit->plot()->isVisible(kPlayer.getTeam()) && !pUnit->isInvisible(kPlayer.getTeam(), false);
}

bool AtSea(const CvUnit* pUnit)
{
	return pUnit->getDomainType() == DOMAIN_SEA || pUnit->isEmbarked();
}

bool HasOwnCombatUnit(const CvPlot* pPlot, PlayerTypes ePlayer, const CvUnit* pExcept)
{
	for(int i = 0; i < pPlot->getNumUnits(); i++)
	{
		const CvUnit* pLoop = pPlot->getUnitByIndex(i);
		if(pLoop && pLoop != pExcept && pLoop->getOwner() == ePlayer && pLoop->IsCombatUnit() && AtSea(pLoop) == AtSea(pExcept))
			return true;
	}
	return false;
}

int Distance(const CvPlot* pA, const CvPlot* pB)
{
	return plotDistance(pA->getX(), pA->getY(), pB->getX(), pB->getY());
}

class EnemyReach
{
public:
	explicit EnemyReach(PlayerTypes ePlayer) : m_ePlayer(ePlayer), m_iClock(0), m_bRanged(HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_RANGED_REACH", ePlayer)), m_bSortie(HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_GARRISON_SORTIE", ePlayer))
	{
	}
	bool RangedOn() const
	{
		return m_bRanged;
	}
	bool SortieOn() const
	{
		return m_bSortie;
	}
	bool Shoots(const CvUnit* pEnemy, const CvPlot* pPlot)
	{
		Entry& kEntry = m_kShots[std::make_pair((int)pEnemy->getOwner(), pEnemy->GetID())];
		if(!kEntry.bValid || kEntry.pAt != pEnemy->plot() || Touched(kEntry))
		{
			FillShots(pEnemy, kEntry.aiPlots);
			kEntry.bValid = true;
			kEntry.pAt = pEnemy->plot();
			kEntry.iClock = m_iClock;
		}
		const int iRange = pEnemy->GetRange();
		const bool bIndirect = pEnemy->IsRangeAttackIgnoreLOS();
		for(std::set<int>::const_iterator it = kEntry.aiPlots.begin(); it != kEntry.aiPlots.end(); ++it)
		{
			const CvPlot* pFrom = GC.getMap().plotByIndexUnchecked(*it);
			if(pFrom && plotDistance(pFrom->getX(), pFrom->getY(), pPlot->getX(), pPlot->getY()) <= iRange && (bIndirect || pFrom->canSeePlot(pPlot, pEnemy->getTeam(), iRange, NO_DIRECTION)))
				return true;
		}
		return false;
	}
	bool Attacks(const CvUnit* pEnemy, const CvPlot* pPlot)
	{
		Entry& kEntry = m_kEntries[std::make_pair((int)pEnemy->getOwner(), pEnemy->GetID())];
		if(!kEntry.bValid || kEntry.pAt != pEnemy->plot() || Touched(kEntry))
		{
			Fill(pEnemy, kEntry.aiPlots);
			kEntry.bValid = true;
			kEntry.pAt = pEnemy->plot();
			kEntry.iClock = m_iClock;
		}
		return kEntry.aiPlots.count(pPlot->GetPlotIndex()) > 0;
	}
	void Touch(const CvPlot* pPlot)
	{
		if(pPlot)
			m_aEvents.push_back(std::make_pair(++m_iClock, pPlot));
	}
private:
	struct Entry
	{
		Entry() : bValid(false), pAt(NULL), iClock(0)
		{
		}
		bool bValid;
		const CvPlot* pAt;
		int iClock;
		std::set<int> aiPlots;
	};
	bool Touched(const Entry& kEntry) const
	{
		for(size_t i = m_aEvents.size(); i-- > 0 && m_aEvents[i].first > kEntry.iClock;)
		{
			if(plotDistance(m_aEvents[i].second->getX(), m_aEvents[i].second->getY(), kEntry.pAt->getX(), kEntry.pAt->getY()) <= 6)
				return true;
		}
		return false;
	}
	void Fill(const CvUnit* pEnemy, std::set<int>& aiPlots) const
	{
		aiPlots.clear();
		const int iBase = pEnemy->baseMoves();
		const int iFull = iBase * GC.getMOVE_DENOMINATOR();
		std::map<int, int> aiLeft;
		std::vector<const CvPlot*> apOpen;
		aiLeft[pEnemy->plot()->GetPlotIndex()] = iFull;
		apOpen.push_back(pEnemy->plot());
		while(!apOpen.empty())
		{
			size_t iPick = 0;
			for(size_t i = 1; i < apOpen.size(); i++)
			{
				if(aiLeft[apOpen[i]->GetPlotIndex()] > aiLeft[apOpen[iPick]->GetPlotIndex()])
					iPick = i;
			}
			const CvPlot* pFrom = apOpen[iPick];
			apOpen.erase(apOpen.begin() + iPick);
			const int iLeft = aiLeft[pFrom->GetPlotIndex()];
			if(iLeft <= 0)
				continue;
			for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
			{
				const CvPlot* pTo = plotDirection(pFrom->getX(), pFrom->getY(), (DirectionTypes)iDir);
				if(pTo == NULL || pTo->isWater() || pTo->isImpassable() || !pEnemy->canEnterTerrain(*pTo))
					continue;
				aiPlots.insert(pTo->GetPlotIndex());
				if((pTo->isCity() && pTo->getOwner() == m_ePlayer) || pTo->isVisibleEnemyDefender(pEnemy))
					continue;
				const bool bStop = CvUnitMovement::ConsumesAllMoves(pEnemy, pFrom, pTo) || CvUnitMovement::IsSlowedByZOC(pEnemy, pFrom, pTo);
				const int iNext = bStop ? 0 : std::max(0, iLeft - CvUnitMovement::MovementCost(pEnemy, pFrom, pTo, iBase, iFull, iLeft));
				std::map<int, int>::iterator it = aiLeft.find(pTo->GetPlotIndex());
				if(it == aiLeft.end() || iNext > it->second)
				{
					aiLeft[pTo->GetPlotIndex()] = iNext;
					apOpen.push_back(pTo);
				}
			}
		}
	}
	void FillShots(const CvUnit* pEnemy, std::set<int>& aiPlots) const
	{
		aiPlots.clear();
		const int iBase = pEnemy->baseMoves();
		const int iFull = iBase * GC.getMOVE_DENOMINATOR();
		std::map<int, int> aiLeft;
		std::vector<const CvPlot*> apOpen;
		aiLeft[pEnemy->plot()->GetPlotIndex()] = iFull;
		aiPlots.insert(pEnemy->plot()->GetPlotIndex());
		apOpen.push_back(pEnemy->plot());
		while(!apOpen.empty())
		{
			size_t iPick = 0;
			for(size_t i = 1; i < apOpen.size(); i++)
			{
				if(aiLeft[apOpen[i]->GetPlotIndex()] > aiLeft[apOpen[iPick]->GetPlotIndex()])
					iPick = i;
			}
			const CvPlot* pFrom = apOpen[iPick];
			apOpen.erase(apOpen.begin() + iPick);
			const int iLeft = aiLeft[pFrom->GetPlotIndex()];
			if(iLeft <= 0)
				continue;
			for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
			{
				const CvPlot* pTo = plotDirection(pFrom->getX(), pFrom->getY(), (DirectionTypes)iDir);
				if(pTo == NULL || pTo->isImpassable() || pTo->isWater() != (pEnemy->getDomainType() == DOMAIN_SEA) || !pEnemy->canEnterTerrain(*pTo))
					continue;
				if((pTo->isCity() && pTo->getOwner() == m_ePlayer) || pTo->isVisibleEnemyDefender(pEnemy))
					continue;
				const bool bStop = CvUnitMovement::ConsumesAllMoves(pEnemy, pFrom, pTo) || CvUnitMovement::IsSlowedByZOC(pEnemy, pFrom, pTo);
				const int iNext = bStop ? 0 : std::max(0, iLeft - CvUnitMovement::MovementCost(pEnemy, pFrom, pTo, iBase, iFull, iLeft));
				if(iNext > 0)
					aiPlots.insert(pTo->GetPlotIndex());
				std::map<int, int>::iterator it = aiLeft.find(pTo->GetPlotIndex());
				if(it == aiLeft.end() || iNext > it->second)
				{
					aiLeft[pTo->GetPlotIndex()] = iNext;
					apOpen.push_back(pTo);
				}
			}
		}
	}
	PlayerTypes m_ePlayer;
	int m_iClock;
	bool m_bRanged;
	bool m_bSortie;
	std::map<std::pair<int, int>, Entry> m_kShots;
	std::map<std::pair<int, int>, Entry> m_kEntries;
	std::vector< std::pair<int, const CvPlot*> > m_aEvents;
};

EnemyReach* s_pEnemyReach = NULL;
bool s_abFogPath[MAX_PLAYERS];
bool s_abLandStep[MAX_PLAYERS];

void StepTowards(const CvPlayer& kPlayer, CvUnit* pUnit, const CvPlot* pGoal, const CvPlot** ppStep)
{
	*ppStep = NULL;
	if(s_abLandStep[kPlayer.GetID()] && pUnit->getDomainType() == DOMAIN_LAND && !pUnit->isEmbarked())
	{
		int iTurns = 0;
		if(pUnit->GeneratePath(pGoal, CvUnit::MOVEFLAG_STAY_ON_LAND, false, &iTurns))
		{
			*ppStep = pUnit->GetPathEndTurnPlot();
			return;
		}
		int iBest = MAX_INT;
		for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
		{
			const CvPlot* pAdjacent = plotDirection(pGoal->getX(), pGoal->getY(), (DirectionTypes)iDir);
			if(pAdjacent == NULL || pAdjacent->isImpassable() || pAdjacent->isWater() || pAdjacent->isCity())
				continue;
			if(pUnit->GeneratePath(pAdjacent, CvUnit::MOVEFLAG_STAY_ON_LAND, false, &iTurns) && iTurns < iBest)
			{
				iBest = iTurns;
				*ppStep = pUnit->GetPathEndTurnPlot();
			}
		}
		if(iBest < MAX_INT)
			return;
	}
	HumanizedWar::PathTurns(pUnit, pGoal, ppStep);
}

struct EnemyReachScope
{
	explicit EnemyReachScope(EnemyReach* pReach)
	{
		s_pEnemyReach = pReach;
	}
	~EnemyReachScope()
	{
		s_pEnemyReach = NULL;
	}
};

bool EnemyReaches(const CvUnit* pEnemy, const CvPlot* pPlot)
{
	const int iDistance = Distance(pEnemy->plot(), pPlot);
	if(pEnemy->IsCanAttackRanged())
	{
		if(iDistance > pEnemy->GetRange() + std::max(0, pEnemy->baseMoves() - 1))
			return false;
		if(s_pEnemyReach == NULL || !s_pEnemyReach->RangedOn() || (pEnemy->plot()->isCity() && !s_pEnemyReach->SortieOn()) || pEnemy->getDomainType() == DOMAIN_AIR)
			return true;
		return s_pEnemyReach->Shoots(pEnemy, pPlot);
	}
	if(pEnemy->getDomainType() == DOMAIN_SEA)
		return pPlot->isWater() && iDistance <= pEnemy->baseMoves() + 1;
	if(pEnemy->getDomainType() != DOMAIN_LAND || pPlot->isWater() || pEnemy->getArea() != pPlot->getArea() || iDistance > pEnemy->baseMoves() + 1)
		return false;
	return s_pEnemyReach == NULL || s_pEnemyReach->Attacks(pEnemy, pPlot);
}

int CityRange(const CvCity* pCity)
{
	int iRange = GC.getCITY_ATTACK_RANGE();
#ifdef BUILDING_CITY_RANGE_MODIFIER
	iRange += pCity->getCityAttackRangeModifier();
#endif
	return iRange;
}

bool CityReaches(const CvCity* pCity, const CvPlot* pPlot)
{
	return Distance(pCity->plot(), pPlot) <= CityRange(pCity);
}

bool CityShootsAt(const CvCity* pCity, const CvPlot* pPlot)
{
	return CityReaches(pCity, pPlot) && (GC.getCAN_CITY_USE_INDIRECT_FIRE() || pCity->plot()->canSeePlot(pPlot, pCity->getTeam(), CityRange(pCity), NO_DIRECTION));
}

bool ExploringSoldier(const CvUnit* pUnit)
{
	return pUnit->AI_getUnitAIType() == UNITAI_EXPLORE && pUnit->getUnitInfo().GetDefaultUnitAIType() != UNITAI_EXPLORE && pUnit->getDomainType() == DOMAIN_LAND && pUnit->IsCombatUnit();
}

bool Usable(const CvUnit* pUnit)
{
	return !pUnit->TurnProcessed() && !pUnit->isDelayedDeath() && pUnit->canMove() && (pUnit->getDomainType() == DOMAIN_SEA || (pUnit->getDomainType() == DOMAIN_LAND && !pUnit->isEmbarked())) &&
		(pUnit->IsCombatUnit() || pUnit->IsCanAttackRanged()) && pUnit->getArmyID() == FFreeList::INVALID_INDEX &&
		(pUnit->AI_getUnitAIType() != UNITAI_EXPLORE || ExploringSoldier(pUnit)) && pUnit->AI_getUnitAIType() != UNITAI_EXPLORE_SEA && pUnit->AI_getUnitAIType() != UNITAI_UNKNOWN;
}

bool Steerable(const CvUnit* pUnit)
{
	return Usable(pUnit) && !ExploringSoldier(pUnit);
}

bool SoleDefender(const CvUnit* pUnit)
{
	const CvPlot* pPlot = pUnit->plot();
	return pUnit->getDomainType() == DOMAIN_LAND && pPlot->isCity() && pPlot->getOwner() == pUnit->getOwner() && HumanizedWar::LandDefenders(pPlot, pUnit->getOwner()) <= 1;
}

bool Engaged(const CvUnit* pUnit, const Battlefield& kField)
{
	for(size_t i = 0; i < kField.aTargets.size(); i++)
	{
		if(Distance(pUnit->plot(), kField.aTargets[i].pPlot) <= ENGAGE_RANGE)
			return true;
	}
	return false;
}

void ReplyRows(Battlefield& kField);

void Count(Battlefield& kField)
{
	ReplyRows(kField);
	kField.aEnemyCount.assign(kField.aEnemies.size(), 0);
	kField.aCityCount.assign(kField.aEnemyCities.size(), 0);
	for(size_t iU = 0; iU < kField.aOurs.size(); iU++)
	{
		const CvUnit* pOur = kField.aOurs[iU];
		if(pOur->isDelayedDeath())
			continue;
		for(size_t i = 0; i < kField.aEnemies.size(); i++)
		{
			if(EnemyReaches(kField.aEnemies[i], pOur->plot()))
				kField.aEnemyCount[i]++;
		}
		for(size_t i = 0; i < kField.aEnemyCities.size(); i++)
		{
			if(CityShootsAt(kField.aEnemyCities[i], pOur->plot()))
				kField.aCityCount[i]++;
		}
	}
}

bool MinorUnitMatters(const CvPlayer& kPlayer, const CvUnit* pUnit)
{
	int iLoop = 0;
	for(const CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		if(Distance(pCity->plot(), pUnit->plot()) <= 3)
			return true;
	}
	const CvPlot* pTarget = HumanizedWar::CampaignTargetPlot(kPlayer);
	return pTarget && Distance(pTarget, pUnit->plot()) <= 3;
}

bool s_bForecastOnly = false;

void Remember(CvPlayerAI& kPlayer, Battlefield& kField)
{
	kField.aRemembered.clear();
	if(!kField.bMemory || s_bForecastOnly)
		return;
	std::vector<HumanizedMemo>& aMemory = kPlayer.GetHumanizedTactics().m_aMemory;
	const int iTurn = GC.getGame().getGameTurn();
	const TeamTypes eTeam = kPlayer.getTeam();
	std::vector<HumanizedMemo> aKeep;
	std::set< std::pair<int, int> > aiSeen;
	for(size_t i = 0; i < kField.aEnemies.size(); i++)
	{
		const CvUnit* pEnemy = kField.aEnemies[i];
		if(pEnemy->getDomainType() == DOMAIN_AIR)
			continue;
		const HumanizedMemo kMemo = {(int)pEnemy->getOwner(), pEnemy->GetID(), (int)pEnemy->getUnitType(), pEnemy->plot()->GetPlotIndex(), pEnemy->getDamage(), iTurn};
		aKeep.push_back(kMemo);
		aiSeen.insert(std::make_pair(kMemo.iOwner, kMemo.iUnit));
	}
	for(size_t i = 0; i < aMemory.size(); i++)
	{
		const HumanizedMemo& kMemo = aMemory[i];
		if(aiSeen.count(std::make_pair(kMemo.iOwner, kMemo.iUnit)) > 0 || iTurn - kMemo.iTurn > MEMORY_TURNS || !IsEnemy(kPlayer, (PlayerTypes)kMemo.iOwner))
			continue;
		const CvPlot* pPlot = GC.getMap().plotByIndex(kMemo.iPlot);
		if(pPlot == NULL || pPlot->isVisible(eTeam) || GC.getUnitInfo((UnitTypes)kMemo.iType) == NULL)
			continue;
		aKeep.push_back(kMemo);
		kField.aRemembered.push_back(kMemo);
	}
	aMemory.swap(aKeep);
}

void Collect(CvPlayerAI& kPlayer, Battlefield& kField)
{
	kField.aTargets.clear();
	kField.aEnemies.clear();
	kField.aEnemyCities.clear();
	kField.aOurs.clear();
	kField.aZone.clear();
	kField.aZoneOpen.clear();
	kField.aFallSoon.clear();
	kField.aFalling.clear();
	kField.bAssault = HumanizedWar::IsAssault(kPlayer);
	kField.bNoTrade = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_NO_TRADE", kPlayer.GetID());
	kField.bNoTradeSoft = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_NO_TRADE_SOFT", kPlayer.GetID());
	kField.bRingRisk = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_RING_RISK", kPlayer.GetID());
	kField.bRingTargets = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_RING_TARGETS", kPlayer.GetID());
	kField.bHoldWall = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_HOLD_WALL", kPlayer.GetID());
	kField.bPillage = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_PILLAGE", kPlayer.GetID());
	kField.bRotate = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_ROTATE", kPlayer.GetID());
	kField.bStepAside = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_STEP_ASIDE", kPlayer.GetID());
	kField.bHealCapturer = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_HEAL_CAPTURER", kPlayer.GetID());
	kField.bReserveWall = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_RESERVE_WALL", kPlayer.GetID());
	kField.bHealFirst = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_HEAL_FIRST", kPlayer.GetID());
	kField.bMassAttack = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_MASS_ATTACK", kPlayer.GetID());
	kField.bCityTargets = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_CITY_TARGETS", kPlayer.GetID());
	kField.bFormation = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_FORMATION", kPlayer.GetID());
	kField.bCaptureCivilians = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_CAPTURE_CIVILIANS", kPlayer.GetID());
	kField.bCaptureStep = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_CAPTURE_STEP", kPlayer.GetID());
	kField.bFogShot = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_FOG_SHOT", kPlayer.GetID());
	kField.bAvoidCS = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_AVOID_CS", kPlayer.GetID());
	kField.bRoomSafe = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_ROOM_SAFE", kPlayer.GetID());
	kField.bHoldWallShoot = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_HOLD_WALL_SHOOT", kPlayer.GetID());
	kField.bRotateWounded = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_ROTATE_WOUNDED", kPlayer.GetID());
	kField.bFocus = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_FOCUS_THREAT", kPlayer.GetID());
	kField.bHiddenGarrison = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_HIDDEN_GARRISON", kPlayer.GetID());
	kField.bHealSpot = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_HEAL_SPOT", kPlayer.GetID());
	kField.bAvoidMinor = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_AVOID_HOSTILE_CS", kPlayer.GetID());
	kField.bPillageLux = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_CS_LUX_PILLAGE", kPlayer.GetID());
	kField.bPillageSafe = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_SAFE_PILLAGE", kPlayer.GetID());
	kField.bScoutSafe = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_SCOUT_SAFE", kPlayer.GetID());
	kField.bWorstRoll = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_WORST_ROLL", kPlayer.GetID());
	kField.bTwoTurnCity = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_TWO_TURN_CITY", kPlayer.GetID());
	kField.bAllCityStrikes = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_ALL_CITY_STRIKES", kPlayer.GetID());
	kField.bExitBudget = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_EXIT_BUDGET", kPlayer.GetID());
	kField.bPlaceExit = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_PLACE_EXIT", kPlayer.GetID());
	kField.bWoundedHold = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_WOUNDED_HOLD", kPlayer.GetID());
	kField.bWoundedHeal = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_WOUNDED_HEAL", kPlayer.GetID());
	kField.bAssaultTiming = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_ASSAULT_TIMING", kPlayer.GetID());
	kField.bDoomedFlee = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_DOOMED_FLEE", kPlayer.GetID());
	kField.bGeneralFirst = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_GENERAL_FIRST", kPlayer.GetID());
	kField.bFieldExit = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_FIELD_EXIT", kPlayer.GetID());
	kField.bReply = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_REPLY_MODEL", kPlayer.GetID());
	kField.bCsLand = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_CS_SIEGE_LAND", kPlayer.GetID());
	kField.bMemory = kField.bReply && HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_ENEMY_MEMORY", kPlayer.GetID());
	const TeamTypes eTeam = kPlayer.getTeam();
	for(int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
	{
		CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || !IsEnemy(kPlayer, kOther.GetID()))
			continue;
		int iLoop = 0;
		for(CvCity* pCity = kOther.firstCity(&iLoop); pCity != NULL; pCity = kOther.nextCity(&iLoop))
		{
			if(!pCity->plot()->isRevealed(eTeam))
				continue;
			kField.aEnemyCities.push_back(pCity);
			Target kTarget = {pCity->plot(), NULL, pCity, 0, 0, false, false, HumanizedWar::IsCampaignTarget(kPlayer, pCity->plot())};
			kField.aTargets.push_back(kTarget);
		}
		for(CvUnit* pUnit = kOther.firstUnit(&iLoop); pUnit != NULL; pUnit = kOther.nextUnit(&iLoop))
		{
			if(pUnit->isDelayedDeath() || !Sees(kPlayer, pUnit))
				continue;
			if(pUnit->IsCanAttack())
				kField.aEnemies.push_back(pUnit);
			if(!pUnit->IsCombatUnit() || pUnit->getDomainType() == DOMAIN_AIR || pUnit->plot()->isCity())
				continue;
			if(pUnit->plot()->getVisibleEnemyDefender(kPlayer.GetID()) != pUnit)
				continue;
			Target kTarget = {pUnit->plot(), pUnit, NULL, 0, 0, false, false, false};
			kField.aTargets.push_back(kTarget);
		}
	}
	const ImprovementTypes eCamp = (ImprovementTypes)GC.getBARBARIAN_CAMP_IMPROVEMENT();
	for(int iPlot = 0; iPlot < GC.getMap().numPlots() && eCamp != NO_IMPROVEMENT; iPlot++)
	{
		CvPlot* pPlot = GC.getMap().plotByIndexUnchecked(iPlot);
		if(pPlot->getRevealedImprovementType(eTeam) != eCamp || !pPlot->isVisible(eTeam) || pPlot->getNumUnits() > 0)
			continue;
		Target kTarget = {pPlot, NULL, NULL, 0, 0, false, true, false};
		kField.aTargets.push_back(kTarget);
	}
	int iOurs = 0;
	int iLoop = 0;
	for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pUnit->isDelayedDeath() || pUnit->getDomainType() == DOMAIN_AIR || pUnit->isEmbarked() || !(pUnit->IsCombatUnit() || pUnit->IsCanAttackRanged()) || !Engaged(pUnit, kField))
			continue;
		kField.aOurs.push_back(pUnit);
		iOurs += Strength(pUnit);
	}
	int iTheirs = 0;
	for(size_t i = 0; i < kField.aEnemies.size(); i++)
	{
		for(size_t iU = 0; iU < kField.aOurs.size(); iU++)
		{
			if(Distance(kField.aEnemies[i]->plot(), kField.aOurs[iU]->plot()) <= ENGAGE_RANGE)
			{
				iTheirs += Strength(kField.aEnemies[i]);
				break;
			}
		}
	}
	for(size_t i = 0; i < kField.aEnemyCities.size(); i++)
	{
		const CvCity* pCity = kField.aEnemyCities[i];
		for(size_t iU = 0; iU < kField.aOurs.size(); iU++)
		{
			if(Distance(pCity->plot(), kField.aOurs[iU]->plot()) <= ENGAGE_RANGE)
			{
				iTheirs += pCity->getStrengthValue() / 100 * (pCity->GetMaxHitPoints() - pCity->getDamage()) / pCity->GetMaxHitPoints();
				break;
			}
		}
	}
	kField.iRisk = iOurs * 100 >= iTheirs * 150 ? 30 : (iOurs >= iTheirs ? 45 : 70);
	kField.aGarrison.clear();
	kField.iGarrisonStrength = 0;
	kField.iGarrisonRange = 0;
	if(kField.bHiddenGarrison)
	{
		int iGarrisonLoop = 0;
		for(const CvUnit* pUnit = kPlayer.firstUnit(&iGarrisonLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iGarrisonLoop))
		{
			if(pUnit->isDelayedDeath() || pUnit->getDomainType() != DOMAIN_LAND || !pUnit->IsCanAttackRanged() || pUnit->GetBaseRangedCombatStrength() <= kField.iGarrisonStrength)
				continue;
			kField.iGarrisonStrength = pUnit->GetBaseRangedCombatStrength();
			kField.iGarrisonRange = pUnit->GetRange();
		}
		for(size_t i = 0; i < kField.aEnemyCities.size() && kField.iGarrisonStrength > 0; i++)
		{
			if(!kField.aEnemyCities[i]->plot()->isVisible(eTeam))
				kField.aGarrison.push_back(kField.aEnemyCities[i]);
		}
	}
	kField.aEnemyFalling.clear();
	for(size_t i = 0; i < kField.aEnemyCities.size() && (kField.bTwoTurnCity || kField.bExitBudget || kField.bPlaceExit); i++)
	{
		const CvCity* pCity = kField.aEnemyCities[i];
		if(HumanizedWar::FallTurns(kPlayer, pCity, HumanizedWar::CityZone(pCity, eTeam) + 2) <= 1)
			kField.aEnemyFalling.push_back(pCity->plot());
	}
	kField.aEnemyFallSoon.clear();
	for(size_t i = 0; i < kField.aEnemyCities.size() && kField.bAssaultTiming; i++)
	{
		const CvCity* pCity = kField.aEnemyCities[i];
		if(HumanizedWar::AccessFallTurns(kPlayer, pCity, HumanizedWar::CityZone(pCity, eTeam) + 2) <= SOON_FALL_TURNS)
			kField.aEnemyFallSoon.push_back(pCity->plot());
	}
	Remember(kPlayer, kField);
	Count(kField);
}

int ZoneOf(const Battlefield& kField, const CvCity* pCity, TeamTypes eTeam)
{
	for(size_t i = 0; i < kField.aEnemyCities.size() && i < kField.aZone.size(); i++)
	{
		if(kField.aEnemyCities[i] == pCity)
			return kField.aZone[i];
	}
	return HumanizedWar::CityZone(pCity, eTeam);
}

bool ClosedZone(const Battlefield& kField, const CvPlot* pPlot)
{
	if(pPlot->isCity())
		return false;
	for(size_t i = 0; i < kField.aEnemyCities.size() && i < kField.aZoneOpen.size(); i++)
	{
		if(!kField.aZoneOpen[i] && Distance(pPlot, kField.aEnemyCities[i]->plot()) <= kField.aZone[i])
			return true;
	}
	return false;
}

bool NoTrade(const Battlefield& kField, const CvCity* pCity)
{
	if(kField.bNoTrade)
		return true;
	if(!kField.bNoTradeSoft || pCity == NULL)
		return false;
	for(size_t i = 0; i < kField.aEnemyCities.size() && i < kField.aFallSoon.size(); i++)
	{
		if(kField.aEnemyCities[i] == pCity)
			return !kField.aFallSoon[i];
	}
	return false;
}

bool IsFalling(const Battlefield& kField, const CvPlot* pPlot)
{
	return std::find(kField.aFalling.begin(), kField.aFalling.end(), pPlot) != kField.aFalling.end();
}

bool SoleDefender(const Battlefield& kField, const CvUnit* pUnit)
{
	return SoleDefender(pUnit) && !IsFalling(kField, pUnit->plot());
}

void FallingCities(const CvPlayer& kPlayer, Battlefield& kField, bool bLog)
{
	kField.aFalling.clear();
	int iLoop = 0;
	for(const CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		const CvPlot* pPlot = pCity->plot();
		const int iHP = pCity->GetMaxHitPoints() - pCity->getDamage();
		int iRanged = 0;
		int iMelee = 0;
		int iCapturers = 0;
		for(size_t i = 0; i < kField.aEnemies.size(); i++)
		{
			const CvUnit* pEnemy = kField.aEnemies[i];
			if(pEnemy->isDelayedDeath() || pEnemy->getDomainType() == DOMAIN_AIR || !EnemyReaches(pEnemy, pPlot))
				continue;
			if(pEnemy->IsCanAttackRanged())
				iRanged += pEnemy->GetRangeCombatDamage(NULL, const_cast<CvCity*>(pCity), false);
			else if(!pEnemy->isOnlyDefensive())
			{
				iMelee += pEnemy->getCombatDamage(pEnemy->GetMaxAttackStrength(pEnemy->plot(), pPlot, NULL), pCity->getStrengthValue(), pEnemy->getDamage(), false, false, true);
				if(!pEnemy->isNoCapture())
					iCapturers++;
			}
		}
		if(iCapturers == 0 || std::min(iRanged, iHP - 1) + iMelee < iHP)
			continue;
		kField.aFalling.push_back(pPlot);
		if(bLog)
			Log(kPlayer, "city falls", CvString::format("%d:%d hp %d ranged %d melee %d capturers %d defenders %d", pPlot->getX(), pPlot->getY(), iHP, iRanged, iMelee, iCapturers, HumanizedWar::LandDefenders(pPlot, kPlayer.GetID())), iHP);
	}
}

int MeleeThreatDamage(const CvUnit* pEnemy, const CvUnit* pUnit, const CvPlot* pPlot)
{
	const int iAttack = pEnemy->GetMaxAttackStrength(NULL, pPlot, pUnit);
	const int iDefense = pUnit->GetMaxDefenseStrength(pPlot, pEnemy);
	return pEnemy->getCombatDamage(iAttack, iDefense, pEnemy->getDamage(), false, false, false);
}

int StrikeDamage(int iAttack, int iDefense, int iRatio);
int RangedDefense(const CvUnit* pUnit, const CvPlot* pPlot, const CvUnit* pAttacker, PlayerTypes eAttacker, int iFortify, int iGeneral);
int FocusDamage(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, int iHP, int iFortify, const CvUnit* pIgnore, bool& bKilled);

bool GarrisonReaches(const Battlefield& kField, const CvCity* pCity, const CvPlot* pPlot)
{
	return Distance(pCity->plot(), pPlot) <= kField.iGarrisonRange;
}

int GarrisonHit(const Battlefield& kField, const CvCity* pCity, const CvUnit* pUnit, const CvPlot* pPlot, int iFortify)
{
	if(!pUnit->IsCanDefend())
		return GC.getNONCOMBAT_UNIT_RANGED_DAMAGE();
	return std::max(1, StrikeDamage(kField.iGarrisonStrength * 100, RangedDefense(pUnit, pPlot, NULL, pCity->getOwner(), iFortify, 0), GC.getMAX_HIT_POINTS()));
}

int GarrisonDamage(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, int iHP, int iFortify, bool bShared)
{
	int iDamage = 0;
	for(size_t i = 0; i < kField.aGarrison.size(); i++)
	{
		const CvCity* pCity = kField.aGarrison[i];
		if(!GarrisonReaches(kField, pCity, pPlot))
			continue;
		const int iHit = GarrisonHit(kField, pCity, pUnit, pPlot, iFortify);
		int iShare = 1;
		for(size_t iU = 0; iU < kField.aOurs.size() && bShared && iHit < iHP; iU++)
		{
			if(kField.aOurs[iU] != pUnit && !kField.aOurs[iU]->isDelayedDeath() && GarrisonReaches(kField, pCity, kField.aOurs[iU]->plot()))
				iShare++;
		}
		iDamage += iHit / iShare;
	}
	return iDamage;
}

int ReplyDamage(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, int iHP, const CvUnit* pIgnore, bool& bKilled);

int Threat(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, int iHP, const CvUnit* pIgnore)
{
	if(pPlot->isFriendlyCity(*pUnit, false))
		return 0;
	if(kField.bReply)
	{
		bool bKilled = false;
		const int iReply = ReplyDamage(kField, pUnit, pPlot, iHP, pIgnore, bKilled);
		return bKilled ? std::max(iReply, iHP) : std::min(iReply, iHP - 1);
	}
	if(kField.bFocus)
	{
		bool bKilled = false;
		const int iFocus = FocusDamage(kField, pUnit, pPlot, iHP, 0, pIgnore, bKilled);
		if(bKilled)
			return iFocus;
	}
	int iDamage = 0;
	for(size_t i = 0; i < kField.aEnemies.size(); i++)
	{
		const CvUnit* pEnemy = kField.aEnemies[i];
		if(pEnemy == pIgnore || pEnemy->isDelayedDeath() || !EnemyReaches(pEnemy, pPlot))
			continue;
		const int iHit = pEnemy->IsCanAttackRanged() ? pEnemy->GetRangeCombatDamage(pUnit, NULL, false) : MeleeThreatDamage(pEnemy, pUnit, pPlot);
		const int iShare = std::max(1, kField.aEnemyCount[i] + (EnemyReaches(pEnemy, pUnit->plot()) ? 0 : 1));
		iDamage += iHit >= iHP ? iHit : iHit / iShare;
	}
	for(size_t i = 0; i < kField.aEnemyCities.size(); i++)
	{
		const CvCity* pCity = kField.aEnemyCities[i];
		if(!CityShootsAt(pCity, pPlot))
			continue;
		const int iHit = pCity->rangeCombatDamage(pUnit, NULL, false);
		const int iShare = std::max(1, kField.aCityCount[i] + (CityShootsAt(pCity, pUnit->plot()) ? 0 : 1));
		iDamage += iHit >= iHP ? iHit : iHit / iShare;
	}
	iDamage += GarrisonDamage(kField, pUnit, pPlot, iHP, 0, true);
	return kField.bFocus ? std::min(iDamage, iHP - 1) : iDamage;
}

int CityHit(const CvCity* pCity, const CvUnit* pUnit, const CvPlot* pPlot, int iFortify, int iGeneral);
int EnemyHit(const CvUnit* pEnemy, const CvUnit* pUnit, const CvPlot* pPlot, int iFortify, int iGeneral);
int FortifyGain(const CvUnit* pUnit);

bool Strikes(const CvUnit* pEnemy, const CvPlot* pPlot)
{
	if(!pEnemy->IsCanAttackRanged() && (pEnemy->IsCityAttackOnly() || pEnemy->isOnlyDefensive()))
		return false;
	if(pEnemy->plot()->isCity() && (s_pEnemyReach == NULL || !s_pEnemyReach->SortieOn()))
		return Distance(pEnemy->plot(), pPlot) <= (pEnemy->IsCanAttackRanged() ? pEnemy->GetRange() : 1);
	return EnemyReaches(pEnemy, pPlot);
}

int MeleeStrike(int iAttack, int iDefense, int iRatio)
{
	int iDamage = GC.getATTACK_SAME_STRENGTH_MIN_DAMAGE() * iRatio / GC.getMAX_HIT_POINTS();
	iDamage += (GC.getATTACK_SAME_STRENGTH_POSSIBLE_EXTRA_DAMAGE() - 1) * iRatio / GC.getMAX_HIT_POINTS() / 2;
	double fRatio = iDefense > 0 ? double(iAttack) / iDefense : double(iAttack);
	if(iDefense > iAttack)
		fRatio = double(iDefense) / iAttack;
	fRatio = (fRatio + 3) / 4;
	fRatio = pow(fRatio, 4.0);
	fRatio = (fRatio + 1) / 2;
	if(iDefense > iAttack)
		fRatio = 1 / fRatio;
	return int(iDamage * fRatio) / 100;
}

int MemoHit(const HumanizedMemo& kMemo, const CvUnitEntry& kInfo, const CvUnit* pUnit, const CvPlot* pPlot, int iFortify)
{
	const int iRatio = std::max(0, GC.getMAX_HIT_POINTS() - kMemo.iDamage * GC.getWOUNDED_DAMAGE_MULTIPLIER() / 100);
	if(kInfo.GetRangedCombat() > 0)
	{
		if(!pUnit->IsCanDefend())
			return GC.getNONCOMBAT_UNIT_RANGED_DAMAGE();
		return std::max(1, StrikeDamage(kInfo.GetRangedCombat() * 100, RangedDefense(pUnit, pPlot, NULL, (PlayerTypes)kMemo.iOwner, iFortify, 0), iRatio));
	}
	return std::max(1, MeleeStrike(kInfo.GetCombat() * 100, pUnit->GetMaxDefenseStrength(pPlot, NULL) + pUnit->GetBaseCombatStrength() * iFortify, iRatio));
}

void ReplyRow(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, std::vector< std::pair<int, int> >& aRow)
{
	aRow.clear();
	if(pUnit->isDelayedDeath() || pPlot->isFriendlyCity(*pUnit, false))
		return;
	const int iFortify = pPlot == pUnit->plot() ? 0 : -pUnit->fortifyModifier();
	const int iUnits = (int)kField.aEnemies.size();
	const int iCities = (int)kField.aEnemyCities.size();
	for(int i = 0; i < iUnits; i++)
	{
		const CvUnit* pEnemy = kField.aEnemies[i];
		if(!pEnemy->isDelayedDeath() && Strikes(pEnemy, pPlot))
			aRow.push_back(std::make_pair(i, EnemyHit(pEnemy, pUnit, pPlot, iFortify, 0)));
	}
	for(int i = 0; i < iCities; i++)
	{
		if(CityShootsAt(kField.aEnemyCities[i], pPlot))
			aRow.push_back(std::make_pair(iUnits + i, CityHit(kField.aEnemyCities[i], pUnit, pPlot, iFortify, 0)));
	}
	const int iGarrisons = (int)kField.aGarrison.size();
	for(int i = 0; i < iGarrisons; i++)
	{
		if(GarrisonReaches(kField, kField.aGarrison[i], pPlot))
			aRow.push_back(std::make_pair(iUnits + iCities + i, GarrisonHit(kField, kField.aGarrison[i], pUnit, pPlot, iFortify)));
	}
	for(int i = 0; i < (int)kField.aRemembered.size(); i++)
	{
		const HumanizedMemo& kMemo = kField.aRemembered[i];
		const CvUnitEntry* pInfo = GC.getUnitInfo((UnitTypes)kMemo.iType);
		const CvPlot* pFrom = GC.getMap().plotByIndexUnchecked(kMemo.iPlot);
		const int iDistance = Distance(pFrom, pPlot);
		const int iMoves = pInfo->GetMoves();
		const bool bReach = pInfo->GetRangedCombat() > 0 ? iDistance <= pInfo->GetRange() + std::max(0, iMoves - 1) : (pInfo->GetDomainType() == DOMAIN_SEA ? pPlot->isWater() : !pPlot->isWater() && pFrom->getArea() == pPlot->getArea()) && iDistance <= iMoves + 1;
		if(bReach)
			aRow.push_back(std::make_pair(iUnits + iCities + iGarrisons + i, MemoHit(kMemo, *pInfo, pUnit, pPlot, iFortify)));
	}
}

void ReplyRows(Battlefield& kField)
{
	kField.aStrikes.clear();
	if(!kField.bReply)
		return;
	kField.aStrikes.resize(kField.aOurs.size());
	for(size_t iU = 0; iU < kField.aOurs.size(); iU++)
		ReplyRow(kField, kField.aOurs[iU], kField.aOurs[iU]->plot(), kField.aStrikes[iU]);
}

bool CertainShot(const Battlefield& kField, int iShot)
{
	const int iUnits = (int)kField.aEnemies.size();
	const int iFixed = iUnits + (int)kField.aEnemyCities.size() + (int)kField.aGarrison.size();
	if(iShot >= iFixed)
		return GC.getUnitInfo((UnitTypes)kField.aRemembered[iShot - iFixed].iType)->GetRangedCombat() > 0;
	return iShot >= iUnits || kField.aEnemies[iShot]->IsCanAttackRanged();
}

int ReplyDamage(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, int iHP, const CvUnit* pIgnore, bool& bKilled)
{
	bKilled = false;
	std::vector< std::pair<int, int> > aMine;
	ReplyRow(kField, pUnit, pPlot, aMine);
	if(aMine.empty())
		return 0;
	std::vector<const std::vector< std::pair<int, int> >*> apRows;
	std::vector<int> aiLeft;
	int iSelf = -1;
	for(size_t iU = 0; iU < kField.aOurs.size() && iU < kField.aStrikes.size(); iU++)
	{
		const CvUnit* pOther = kField.aOurs[iU];
		if(pOther == pUnit)
		{
			iSelf = (int)apRows.size();
			apRows.push_back(&aMine);
			aiLeft.push_back(iHP);
		}
		else if(!pOther->isDelayedDeath() && !kField.aStrikes[iU].empty())
		{
			apRows.push_back(&kField.aStrikes[iU]);
			aiLeft.push_back(pOther->GetCurrHitPoints());
		}
	}
	if(iSelf < 0)
	{
		iSelf = (int)apRows.size();
		apRows.push_back(&aMine);
		aiLeft.push_back(iHP);
	}
	const int iShots = (int)(kField.aEnemies.size() + kField.aEnemyCities.size() + kField.aGarrison.size() + kField.aRemembered.size());
	std::vector<bool> abUsed(iShots, false);
	for(int i = 0; i < (int)kField.aEnemies.size(); i++)
	{
		if(kField.aEnemies[i] == pIgnore)
			abUsed[i] = true;
	}
	const int iCount = (int)apRows.size();
	std::vector<bool> abDead(iCount, false);
	std::vector<int> aiDamage(iCount, 0);
	for(;;)
	{
		int iBest = -1;
		std::vector<int> aiBestNeed;
		for(int iU = 0; iU < iCount; iU++)
		{
			if(abDead[iU])
				continue;
			std::vector< std::pair<int, int> > aAvail;
			for(size_t k = 0; k < apRows[iU]->size(); k++)
			{
				const std::pair<int, int>& kShot = (*apRows[iU])[k];
				if(!abUsed[kShot.first])
					aAvail.push_back(std::make_pair(-kShot.second, kShot.first));
			}
			std::sort(aAvail.begin(), aAvail.end());
			std::vector<int> aiNeed;
			int iTotal = 0;
			for(size_t k = 0; k < aAvail.size() && iTotal < aiLeft[iU]; k++)
			{
				aiNeed.push_back(aAvail[k].second);
				iTotal -= aAvail[k].first;
			}
			if(iTotal < aiLeft[iU])
				continue;
			if(iBest < 0 || aiNeed.size() < aiBestNeed.size() || (aiNeed.size() == aiBestNeed.size() && aiLeft[iU] < aiLeft[iBest]))
			{
				iBest = iU;
				aiBestNeed = aiNeed;
			}
		}
		if(iBest < 0)
			break;
		for(size_t k = 0; k < aiBestNeed.size(); k++)
		{
			abUsed[aiBestNeed[k]] = true;
			for(size_t j = 0; j < apRows[iBest]->size(); j++)
			{
				if((*apRows[iBest])[j].first == aiBestNeed[k])
					aiDamage[iBest] += (*apRows[iBest])[j].second;
			}
		}
		abDead[iBest] = true;
		if(iBest == iSelf)
		{
			bKilled = true;
			return aiDamage[iSelf];
		}
	}
	std::vector< std::pair<int, int> > aOrder;
	for(int iShot = 0; iShot < iShots; iShot++)
	{
		if(abUsed[iShot] || !CertainShot(kField, iShot))
			continue;
		int iMax = 0;
		for(int iU = 0; iU < iCount; iU++)
		{
			for(size_t k = 0; k < apRows[iU]->size(); k++)
			{
				if((*apRows[iU])[k].first == iShot)
					iMax = std::max(iMax, (*apRows[iU])[k].second);
			}
		}
		if(iMax > 0)
			aOrder.push_back(std::make_pair(-iMax, iShot));
	}
	std::sort(aOrder.begin(), aOrder.end());
	for(size_t o = 0; o < aOrder.size(); o++)
	{
		const int iShot = aOrder[o].second;
		int iTarget = -1;
		int iTargetHit = 0;
		for(int iU = 0; iU < iCount; iU++)
		{
			if(abDead[iU])
				continue;
			for(size_t k = 0; k < apRows[iU]->size(); k++)
			{
				const std::pair<int, int>& kShot = (*apRows[iU])[k];
				if(kShot.first != iShot)
					continue;
				if(iTarget < 0 || aiLeft[iU] < aiLeft[iTarget] || (aiLeft[iU] == aiLeft[iTarget] && kShot.second > iTargetHit))
				{
					iTarget = iU;
					iTargetHit = kShot.second;
				}
			}
		}
		if(iTarget < 0)
			continue;
		aiDamage[iTarget] += iTargetHit;
		aiLeft[iTarget] -= iTargetHit;
		if(aiLeft[iTarget] <= 0)
		{
			abDead[iTarget] = true;
			if(iTarget == iSelf)
				bKilled = true;
		}
	}
	return aiDamage[iSelf];
}

struct FocusShot
{
	const CvUnit* pEnemy;
	const CvCity* pCity;
	bool bGarrison;
};

bool FocusReaches(const Battlefield& kField, const FocusShot& kShot, const CvPlot* pPlot)
{
	if(kShot.pEnemy)
		return Strikes(kShot.pEnemy, pPlot);
	return kShot.bGarrison ? GarrisonReaches(kField, kShot.pCity, pPlot) : CityShootsAt(kShot.pCity, pPlot);
}

int FocusHit(const Battlefield& kField, const FocusShot& kShot, const CvUnit* pUnit, const CvPlot* pPlot, int iFortify)
{
	if(kShot.pEnemy)
		return EnemyHit(kShot.pEnemy, pUnit, pPlot, iFortify, 0);
	return kShot.bGarrison ? GarrisonHit(kField, kShot.pCity, pUnit, pPlot, iFortify) : CityHit(kShot.pCity, pUnit, pPlot, iFortify, 0);
}

int FocusDamage(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, int iHP, int iFortify, const CvUnit* pIgnore, bool& bKilled)
{
	bKilled = false;
	if(iHP <= 0 || pPlot->isFriendlyCity(*pUnit, false))
		return 0;
	std::vector<FocusShot> aShots;
	for(size_t i = 0; i < kField.aEnemies.size(); i++)
	{
		if(kField.aEnemies[i] != pIgnore && !kField.aEnemies[i]->isDelayedDeath())
		{
			const FocusShot kShot = {kField.aEnemies[i], NULL, false};
			aShots.push_back(kShot);
		}
	}
	for(size_t i = 0; i < kField.aEnemyCities.size(); i++)
	{
		const FocusShot kShot = {NULL, kField.aEnemyCities[i], false};
		aShots.push_back(kShot);
	}
	for(size_t i = 0; i < kField.aGarrison.size(); i++)
	{
		const FocusShot kShot = {NULL, kField.aGarrison[i], true};
		aShots.push_back(kShot);
	}
	std::vector<int> aiMine(aShots.size(), -1);
	int iTotal = 0;
	for(size_t s = 0; s < aShots.size(); s++)
	{
		if(!FocusReaches(kField, aShots[s], pPlot))
			continue;
		aiMine[s] = FocusHit(kField, aShots[s], pUnit, pPlot, iFortify);
		iTotal += aiMine[s];
	}
	if(iTotal < iHP)
		return iTotal;
	std::vector< std::pair<int, int> > aWeaker;
	for(size_t iU = 0; iU < kField.aOurs.size(); iU++)
	{
		const CvUnit* pOther = kField.aOurs[iU];
		if(pOther == pUnit || pOther->isDelayedDeath() || pOther->plot()->isFriendlyCity(*pOther, false) || pOther->GetCurrHitPoints() >= iHP)
			continue;
		aWeaker.push_back(std::make_pair(pOther->GetCurrHitPoints(), (int)iU));
	}
	std::sort(aWeaker.begin(), aWeaker.end());
	std::vector<bool> abUsed(aShots.size(), false);
	for(size_t w = 0; w < aWeaker.size(); w++)
	{
		const CvUnit* pOther = kField.aOurs[aWeaker[w].second];
		std::vector< std::pair< std::pair<int, int>, int> > aAvail;
		int iSum = 0;
		for(size_t s = 0; s < aShots.size(); s++)
		{
			if(abUsed[s] || !FocusReaches(kField, aShots[s], pOther->plot()))
				continue;
			const int iHit = FocusHit(kField, aShots[s], pOther, pOther->plot(), 0);
			iSum += iHit;
			aAvail.push_back(std::make_pair(std::make_pair(aiMine[s] >= 0 ? 1 : 0, -iHit), (int)s));
		}
		if(iSum < aWeaker[w].first)
			continue;
		std::sort(aAvail.begin(), aAvail.end());
		int iSpent = 0;
		for(size_t k = 0; k < aAvail.size() && iSpent < aWeaker[w].first; k++)
		{
			abUsed[aAvail[k].second] = true;
			iSpent -= aAvail[k].first.second;
		}
	}
	int iLeft = 0;
	for(size_t s = 0; s < aShots.size(); s++)
	{
		if(aiMine[s] >= 0 && !abUsed[s])
			iLeft += aiMine[s];
	}
	bKilled = iLeft >= iHP;
	return iLeft;
}

int DeathPercent(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, int iHP, int iFortify)
{
	if(pPlot->isFriendlyCity(*pUnit, false))
		return 0;
	if(kField.bFocus)
	{
		bool bKilled = false;
		FocusDamage(kField, pUnit, pPlot, iHP, iFortify, NULL, bKilled);
		return bKilled ? 100 : 0;
	}
	int iDamage = GarrisonDamage(kField, pUnit, pPlot, iHP, iFortify, true);
	for(size_t i = 0; i < kField.aEnemies.size(); i++)
	{
		const CvUnit* pEnemy = kField.aEnemies[i];
		if(pEnemy->isDelayedDeath() || !Strikes(pEnemy, pPlot))
			continue;
		const int iHit = EnemyHit(pEnemy, pUnit, pPlot, iFortify, 0);
		const int iShare = std::max(1, kField.aEnemyCount[i] + (EnemyReaches(pEnemy, pUnit->plot()) ? 0 : 1));
		iDamage += iHit >= iHP ? iHit : iHit / iShare;
	}
	if(iDamage >= iHP)
		return 100;
	int iPercent = 0;
	for(size_t i = 0; i < kField.aEnemyCities.size(); i++)
	{
		const CvCity* pCity = kField.aEnemyCities[i];
		if(!CityShootsAt(pCity, pPlot) || iDamage + CityHit(pCity, pUnit, pPlot, iFortify, 0) < iHP)
			continue;
		int iVictims = 1;
		for(size_t iU = 0; iU < kField.aOurs.size(); iU++)
		{
			const CvUnit* pOther = kField.aOurs[iU];
			if(pOther != pUnit && !pOther->isDelayedDeath() && CityShootsAt(pCity, pOther->plot()) && !pOther->plot()->isFriendlyCity(*pOther, false) && CityHit(pCity, pOther, pOther->plot(), 0, 0) >= pOther->GetCurrHitPoints())
				iVictims++;
		}
		iPercent += 100 / iVictims;
	}
	return std::min(100, iPercent);
}

int StayDeath(const Battlefield& kField, const CvUnit* pUnit, const std::vector<Spot>& aSpots)
{
	const int iHP = pUnit->GetCurrHitPoints();
	int iDeath = 100;
	for(size_t i = 0; i < aSpots.size() && iDeath > 0; i++)
		iDeath = std::min(iDeath, DeathPercent(kField, pUnit, aSpots[i].pPlot, iHP, aSpots[i].pPlot == pUnit->plot() ? 0 : -pUnit->fortifyModifier()));
	const int iGain = FortifyGain(pUnit);
	if(iDeath > 0 && iGain > 0)
		iDeath = std::min(iDeath, DeathPercent(kField, pUnit, pUnit->plot(), iHP, iGain));
	return iDeath;
}

int Exposure(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, int iHP, const CvUnit* pIgnore)
{
	if(iHP <= 0)
		return 0;
	const int iDamage = Threat(kField, pUnit, pPlot, iHP, pIgnore);
	const int iValue = UnitValue(pUnit);
	int iCost = iValue * std::min(iDamage, iHP) / pUnit->GetMaxHitPoints();
	if(iDamage >= iHP)
		iCost += iValue * KILL_BONUS_PERCENT / 100;
	return iCost * kField.iRisk / 100;
}

void Reach(CvUnit* pUnit, std::vector<Spot>& aSpots, bool bAllowWater = false)
{
	aSpots.clear();
	Spot kHere = {pUnit->plot(), pUnit->getMoves()};
	aSpots.push_back(kHere);
	const int iRadius = std::min(4, pUnit->getMoves() / GC.getMOVE_DENOMINATOR());
	const PlayerTypes eOwner = pUnit->getOwner();
	const bool bSea = pUnit->getDomainType() == DOMAIN_SEA;
	for(int iDY = -iRadius; iDY <= iRadius; iDY++)
	{
		for(int iDX = -iRadius; iDX <= iRadius; iDX++)
		{
			CvPlot* pPlot = plotXYWithRangeCheck(pUnit->getX(), pUnit->getY(), iDX, iDY, iRadius);
			if(pPlot == NULL || pPlot == pUnit->plot() || pPlot->isImpassable() || (bSea ? !pPlot->isWater() && !(pPlot->isCity() && pPlot->getOwner() == eOwner) : pPlot->isWater() && !bAllowWater))
				continue;
			if(pPlot->isCity() && pPlot->getOwner() != eOwner)
				continue;
			if(pPlot->isVisibleEnemyUnit(eOwner) || (pUnit->IsCombatUnit() && HasOwnCombatUnit(pPlot, eOwner, pUnit)))
				continue;
			int iTurns = 0;
			if(!pUnit->GeneratePath(pPlot, 0, false, &iTurns))
				continue;
			const CvPathNodeArray& kPath = pUnit->GetPathNodeArray();
			if(kPath.size() == 0 || kPath[0].m_iX != pPlot->getX() || kPath[0].m_iY != pPlot->getY() || kPath[0].m_iData2 > 1)
				continue;
			Spot kSpot = {pPlot, kPath[0].m_iData1};
			aSpots.push_back(kSpot);
		}
	}
}

class ReachCache
{
public:
	ReachCache() : m_iClock(0)
	{
	}
	const std::vector<Spot>& Get(CvUnit* pUnit)
	{
		Entry& kEntry = m_kEntries[pUnit->GetID()];
		if(!kEntry.bValid || kEntry.pAt != pUnit->plot() || kEntry.iMoves != pUnit->getMoves() || Touched(kEntry))
		{
			Reach(pUnit, kEntry.aSpots);
			kEntry.bValid = true;
			kEntry.pAt = pUnit->plot();
			kEntry.iMoves = pUnit->getMoves();
			kEntry.iClock = m_iClock;
		}
		return kEntry.aSpots;
	}
	void Touch(const CvPlot* pPlot)
	{
		if(pPlot)
			m_aEvents.push_back(std::make_pair(++m_iClock, pPlot));
		if(s_pEnemyReach)
			s_pEnemyReach->Touch(pPlot);
	}
private:
	struct Entry
	{
		Entry() : bValid(false), pAt(NULL), iMoves(0), iClock(0)
		{
		}
		bool bValid;
		const CvPlot* pAt;
		int iMoves;
		int iClock;
		std::vector<Spot> aSpots;
	};
	bool Touched(const Entry& kEntry) const
	{
		for(size_t i = m_aEvents.size(); i-- > 0 && m_aEvents[i].first > kEntry.iClock;)
		{
			if(Distance(m_aEvents[i].second, kEntry.pAt) <= TOUCH_RANGE)
				return true;
		}
		return false;
	}
	int m_iClock;
	std::map<int, Entry> m_kEntries;
	std::vector< std::pair<int, const CvPlot*> > m_aEvents;
};

bool CanStrikeFrom(const CvUnit* pUnit, const CvPlot* pFrom, const CvPlot* pTarget, bool bNeedVisible = true)
{
	if(Distance(pFrom, pTarget) > pUnit->GetRange() || (pUnit->getUnitInfo().IsRangeAttackOnlyInDomain() && !pTarget->isWater()))
		return false;
	if(bNeedVisible && !pTarget->isVisible(pUnit->getTeam()))
		return false;
	if(pUnit->IsRangeAttackIgnoreLOS())
		return true;
	return pFrom->canSeePlot(pTarget, pUnit->getTeam(), pUnit->GetRange(), pUnit->getFacingDirection(true));
}

bool CanShootFrom(const CvUnit* pUnit, const Spot& kSpot)
{
	const bool bHere = kSpot.pPlot == pUnit->plot();
	if(pUnit->isMustSetUpToRangedAttack() && !(bHere && pUnit->isSetUpForRangedAttack()) && kSpot.iMoves <= GC.getMOVE_DENOMINATOR())
		return false;
	return bHere || kSpot.iMoves > 0;
}

bool StrikesFromRange(const CvUnit* pUnit, const std::vector<Spot>& aSpots, const CvPlot* pTarget, bool bNow)
{
	for(size_t i = 0; i < aSpots.size() && pUnit->GetRange() > 1; i++)
	{
		if(Distance(aSpots[i].pPlot, pTarget) > 1 && (!bNow || CanShootFrom(pUnit, aSpots[i])) && CanStrikeFrom(pUnit, aSpots[i].pPlot, pTarget))
			return true;
	}
	return false;
}

int TargetLeft(const Target& kTarget)
{
	return kTarget.pCity ? kTarget.pCity->GetMaxHitPoints() - kTarget.pCity->getDamage() : kTarget.pUnit->GetCurrHitPoints();
}

bool Killable(const Target& kTarget)
{
	return kTarget.iPotential >= TargetLeft(kTarget) && (kTarget.pCity == NULL || kTarget.bMeleeReach);
}

int DamageValue(const Target& kTarget, int iDealt, bool bMelee, bool& bKill, const CvUnit* pAttacker = NULL)
{
	bKill = false;
	const int iLeft = TargetLeft(kTarget);
	const int iHit = std::min(iDealt, iLeft);
	if(kTarget.pCity)
	{
		const int iBonus = CITY_CAPTURE_VALUE + 200 * kTarget.pCity->getPopulation();
		int iValue = CityValue(kTarget.pCity) * iHit / kTarget.pCity->GetMaxHitPoints() * (100 + SIEGE_PRESSURE_PERCENT * kTarget.pCity->getDamage() / kTarget.pCity->GetMaxHitPoints()) / 100;
		if(kTarget.bSiege)
			iValue = iValue * SIEGE_FOCUS_PERCENT / 100;
		const bool bWallBreaker = pAttacker && pAttacker->IsCityAttackOnly();
		if(bMelee && iDealt >= iLeft && !(pAttacker && pAttacker->isNoCapture()))
		{
			bKill = true;
			iValue += iBonus;
		}
		else if(bMelee && kTarget.bSiege && !bWallBreaker && iLeft * 3 > kTarget.pCity->GetMaxHitPoints())
			iValue = 0;
		else if(!bMelee && Killable(kTarget) && iLeft > 0)
			iValue += iBonus * iHit / iLeft * FOCUS_PERCENT / 100;
		else if(!kTarget.bSiege)
			iValue = 0;
		return iValue;
	}
	const int iValue = UnitValue(kTarget.pUnit);
	const int iBonus = iValue * KILL_BONUS_PERCENT / 100 + 10;
	int iResult = iValue * iHit / kTarget.pUnit->GetMaxHitPoints();
	if(iDealt >= iLeft)
	{
		bKill = true;
		iResult += iBonus;
	}
	else if(Killable(kTarget) && iLeft > 0)
		iResult += iBonus * iHit / iLeft * FOCUS_PERCENT / 100;
	return iResult;
}

int RangedDamage(const CvUnit* pUnit, const Target& kTarget)
{
	if(kTarget.pCity)
	{
		const int iDamage = pUnit->GetRangeCombatDamage(NULL, kTarget.pCity, false);
		return std::max(0, std::min(iDamage, kTarget.pCity->GetMaxHitPoints() - 1 - kTarget.pCity->getDamage()));
	}
	return pUnit->GetRangeCombatDamage(kTarget.pUnit, NULL, false);
}

void MeleeOutcome(const CvUnit* pUnit, const CvPlot* pFrom, const Target& kTarget, int& iDealt, int& iTaken)
{
	const int iMaxHP = pUnit->GetMaxHitPoints();
	if(kTarget.pCity)
	{
		const int iAttack = pUnit->GetMaxAttackStrength(pFrom, kTarget.pPlot, NULL);
		const int iDefense = kTarget.pCity->getStrengthValue();
		iDealt = pUnit->getCombatDamage(iAttack, iDefense, pUnit->getDamage(), false, false, true);
		iTaken = pUnit->getCombatDamage(iDefense, iAttack, kTarget.pCity->getDamage(), false, true, false);
		if(iDealt + kTarget.pCity->getDamage() >= kTarget.pCity->GetMaxHitPoints() && iTaken + pUnit->getDamage() >= iMaxHP)
			iTaken = iMaxHP - pUnit->getDamage() - 1;
		return;
	}
	const CvUnit* pDefender = kTarget.pUnit;
	const int iAttack = pUnit->GetMaxAttackStrength(pFrom, kTarget.pPlot, pDefender);
	const int iDefense = pDefender->GetMaxDefenseStrength(kTarget.pPlot, pUnit);
	iDealt = pUnit->getCombatDamage(iAttack, iDefense, pUnit->getDamage(), false, false, false);
	iTaken = pDefender->getCombatDamage(iDefense, iAttack, pDefender->getDamage(), false, false, false);
	const int iAttackerTotal = iDealt + pDefender->getDamage();
	const int iDefenderTotal = iTaken + pUnit->getDamage();
	if(iAttackerTotal >= iMaxHP && iDefenderTotal >= iMaxHP)
	{
		if(iAttackerTotal > iDefenderTotal)
			iTaken = iMaxHP - pUnit->getDamage() - 1;
		else
			iDealt = iMaxHP - pDefender->getDamage() - 1;
	}
}

bool OutOfReach(const CvUnit* pUnit, const Target& kTarget)
{
	return Distance(pUnit->plot(), kTarget.pPlot) > pUnit->getMoves() / GC.getMOVE_DENOMINATOR() + std::max(1, pUnit->GetRange()) + 1;
}

bool CanMelee(const CvUnit* pUnit, const Target& kTarget)
{
	if(pUnit->IsCanAttackRanged() || !pUnit->IsCanAttack() || pUnit->isOnlyDefensive())
		return false;
	if(pUnit->getDomainType() == DOMAIN_SEA)
		return kTarget.pCity ? kTarget.pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()) : kTarget.pPlot->isWater();
	if(kTarget.pPlot->isWater())
		return false;
	if(kTarget.pCity == NULL)
		return !pUnit->IsCityAttackOnly();
	return !pUnit->isNoCapture() || pUnit->IsCityAttackOnly();
}

void Potential(CvPlayerAI& kPlayer, Battlefield& kField, const std::vector<CvUnit*>& aUnits, const std::vector< std::vector<Spot> >& aUnitSpots)
{
	for(size_t iT = 0; iT < kField.aTargets.size(); iT++)
	{
		Target& kTarget = kField.aTargets[iT];
		kTarget.iPotential = 0;
		kTarget.iRangedPotential = 0;
		kTarget.bMeleeReach = false;
		if(kTarget.bCamp)
			continue;
		for(size_t iU = 0; iU < aUnits.size(); iU++)
		{
			const CvUnit* pUnit = aUnits[iU];
			if(pUnit->isOutOfAttacks() || OutOfReach(pUnit, kTarget))
				continue;
			const std::vector<Spot>& aSpots = aUnitSpots[iU];
			int iBest = 0;
			for(size_t iS = 0; iS < aSpots.size(); iS++)
			{
				const Spot& kSpot = aSpots[iS];
				if(pUnit->IsCanAttackRanged())
				{
					if(CanShootFrom(pUnit, kSpot) && CanStrikeFrom(pUnit, kSpot.pPlot, kTarget.pPlot))
						iBest = std::max(iBest, RangedDamage(pUnit, kTarget));
				}
				else if(CanMelee(pUnit, kTarget) && kSpot.iMoves > 0 && Distance(kSpot.pPlot, kTarget.pPlot) == 1)
				{
					int iDealt = 0;
					int iTaken = 0;
					MeleeOutcome(pUnit, kSpot.pPlot, kTarget, iDealt, iTaken);
					if(iTaken < pUnit->GetCurrHitPoints())
					{
						iBest = std::max(iBest, iDealt);
						kTarget.bMeleeReach = true;
					}
				}
			}
			kTarget.iPotential += iBest;
			if(pUnit->IsCanAttackRanged())
				kTarget.iRangedPotential += iBest;
		}
		if(kTarget.pUnit == NULL)
			continue;
		int iLoop = 0;
		for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			if(pCity->canRangeStrike() && pCity->canRangeStrikeAt(kTarget.pPlot->getX(), kTarget.pPlot->getY()))
				kTarget.iPotential += pCity->rangeCombatDamage(kTarget.pUnit, NULL, false);
		}
	}
}

const CvUnit* KilledBy(const Target& kTarget, bool bKill)
{
	return bKill ? kTarget.pUnit : NULL;
}

void Consider(Action& kBest, const Action& kCandidate)
{
	if(kCandidate.iValue > kBest.iValue)
		kBest = kCandidate;
}

bool ThreatensOurCity(const CvUnit* pEnemy, PlayerTypes ePlayer);

void CityStrikes(CvPlayerAI& kPlayer, const Battlefield& kField, Action& kBest)
{
	int iLoop = 0;
	for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		if(!pCity->canRangeStrike())
			continue;
		for(size_t i = 0; i < kField.aTargets.size(); i++)
		{
			const Target& kTarget = kField.aTargets[i];
			if(kTarget.pUnit == NULL || !pCity->canRangeStrikeAt(kTarget.pPlot->getX(), kTarget.pPlot->getY()))
				continue;
			const int iDealt = pCity->rangeCombatDamage(kTarget.pUnit, NULL, false);
			bool bKill = false;
			int iValue = DamageValue(kTarget, iDealt, false, bKill) + 1;
			if(kField.bCityTargets && ThreatensOurCity(kTarget.pUnit, kPlayer.GetID()))
				iValue = iValue * CAPTURER_TARGET_PERCENT / 100;
			Action kAction = {ACT_CITY_STRIKE, -1, pCity, pCity->plot(), kTarget.pPlot, iDealt, 0, iValue};
			Consider(kBest, kAction);
		}
	}
}

int BestExposure(const Battlefield& kField, const CvUnit* pUnit, const std::vector<Spot>& aSpots)
{
	int iBest = MAX_INT;
	for(size_t iS = 0; iS < aSpots.size(); iS++)
		iBest = std::min(iBest, Exposure(kField, pUnit, aSpots[iS].pPlot, pUnit->GetCurrHitPoints(), NULL));
	return iBest;
}

int DeathCost(const Battlefield& kField, const CvUnit* pUnit, const std::vector<Spot>& aSpots, const CvPlot* pEnd, int iHPLeft, int& iSafest, std::map<const CvPlot*, int>& aiDeathAt, int* piDeath = NULL)
{
	if(iSafest < 0)
		iSafest = StayDeath(kField, pUnit, aSpots);
	std::map<const CvPlot*, int>::const_iterator it = aiDeathAt.find(pEnd);
	int iDeath = 0;
	if(it != aiDeathAt.end())
		iDeath = it->second;
	else
	{
		iDeath = DeathPercent(kField, pUnit, pEnd, iHPLeft, pEnd == pUnit->plot() ? 0 : -pUnit->fortifyModifier());
		aiDeathAt[pEnd] = iDeath;
	}
	if(piDeath)
		*piDeath = iDeath;
	return UnitValue(pUnit) * std::max(0, iDeath - iSafest) / 100;
}

bool Survives(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, const CvUnit* pIgnore = NULL);
int WorstIncoming(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, int iFortify, const CvUnit* pIgnore = NULL);

bool RingBlocker(const Battlefield& kField, const Target& kTarget, const CapturePlan& kPlan)
{
	for(size_t i = 0; i < kField.aTargets.size(); i++)
	{
		const Target& kCity = kField.aTargets[i];
		if(kCity.pCity && kCity.bSiege && kCity.pPlot != kPlan.pCity && Distance(kCity.pPlot, kTarget.pPlot) <= 1)
			return true;
	}
	return false;
}

bool NearSiege(const Battlefield& kField, const CvPlot* pPlot, int iRange)
{
	for(size_t i = 0; i < kField.aTargets.size(); i++)
	{
		if(kField.aTargets[i].pCity && kField.aTargets[i].bSiege && Distance(kField.aTargets[i].pPlot, pPlot) <= iRange)
			return true;
	}
	return false;
}

bool ThreatensOurCity(const CvUnit* pEnemy, PlayerTypes ePlayer)
{
	if(pEnemy == NULL || pEnemy->IsCanAttackRanged() || !pEnemy->IsCombatUnit() || pEnemy->isNoCapture() || pEnemy->getDomainType() != DOMAIN_LAND)
		return false;
	for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
	{
		const CvPlot* pAdj = plotDirection(pEnemy->getX(), pEnemy->getY(), (DirectionTypes)iDir);
		if(pAdj && pAdj->isCity() && pAdj->getOwner() == ePlayer)
			return true;
	}
	return false;
}

bool StrikesCity(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pFrom, const Target& kTarget)
{
	const bool bFog = kField.bFogShot && kTarget.pCity && Distance(pFrom, kTarget.pPlot) <= pUnit->visibilityRange();
	return CanStrikeFrom(pUnit, pFrom, kTarget.pPlot, !bFog);
}

CvUnit* ShotBlocker(const CvUnit* pShooter, const Target& kTarget, const std::vector<CvUnit*>& aUnits, const CvUnit* pKeep, CvPlot** ppSpot)
{
	for(size_t i = 0; i < aUnits.size(); i++)
	{
		CvUnit* pBlock = aUnits[i];
		if(pBlock == pShooter || pBlock == pKeep || pBlock->IsCanAttackRanged() || !pBlock->canMove() || pBlock->getDomainType() != pShooter->getDomainType())
			continue;
		CvPlot* pSpot = pBlock->plot();
		if(pSpot->isCity() || !CanStrikeFrom(pShooter, pSpot, kTarget.pPlot))
			continue;
		int iTurns = 0;
		if(!pShooter->GeneratePath(pSpot, MOVE_IGNORE_STACKING, false, &iTurns) || iTurns > 1 || pShooter->GetPathNodeArray().size() == 0 || pShooter->GetPathNodeArray()[0].m_iData1 <= 0)
			continue;
		if(ppSpot)
			*ppSpot = pSpot;
		return pBlock;
	}
	return NULL;
}

bool MeleeBehind(const CvPlayer& kPlayer, const CvPlot* pWall, const CvUnit* pExcept);
bool Healing(const Battlefield& kField, const CvUnit* pUnit);

int MinorTargetPercent(const Battlefield& kField, const CvUnit* pUnit, const Target& kTarget)
{
	if(!kField.bAvoidCS || kTarget.pUnit == NULL || !GET_PLAYER(kTarget.pUnit->getOwner()).isMinorCiv())
		return 100;
	const CvPlayer& kPlayer = GET_PLAYER(pUnit->getOwner());
	if(MinorUnitMatters(kPlayer, kTarget.pUnit))
		return 100;
	const CvPlot* pGoal = HumanizedWar::CampaignGoal(kPlayer, pUnit);
	if(pGoal && kField.bAssault && HumanizedWar::IsCampaignTarget(kPlayer, pGoal) && pGoal->getPlotCity() && Distance(pUnit->plot(), pGoal) <= ZoneOf(kField, pGoal->getPlotCity(), pUnit->getTeam()) + 2)
		return 0;
	return 50;
}

void UnitAttacks(CvUnit* pUnit, const std::vector<Spot>& aSpots, const Battlefield& kField, Action& kBest, const CapturePlan& kPlan)
{
	if(pUnit->isOutOfAttacks())
		return;
	const int iHP = pUnit->GetCurrHitPoints();
	const bool bSole = SoleDefender(kField, pUnit);
	const int iFlee = BestExposure(kField, pUnit, aSpots);
	const int iBase = iHP * 100 < pUnit->GetMaxHitPoints() * FIGHT_PERCENT ? iFlee : Exposure(kField, pUnit, pUnit->plot(), iHP, NULL);
	const bool bLow = iHP * 100 < pUnit->GetMaxHitPoints() * FIGHT_PERCENT;
	const bool bHoldLow = kField.bWoundedHold && bLow;
	const bool bHealLow = kField.bWoundedHeal && bLow && Healing(kField, pUnit) && pUnit->healRate(pUnit->plot()) > GC.getENEMY_HEAL_RATE();
	int iSafest = -1;
	std::map<const CvPlot*, int> aiDeathAt;
	if(pUnit->IsCanAttackRanged())
	{
		const CvPlot* pRoomFor = NULL;
		for(size_t iT = 0; iT < kField.aTargets.size() && kField.bAssault && !bSole; iT++)
		{
			if(kField.aTargets[iT].bSiege && StrikesFromRange(pUnit, aSpots, kField.aTargets[iT].pPlot, true))
				pRoomFor = kField.aTargets[iT].pPlot;
		}
		bool bSafeShot = false;
		for(size_t iS = 0; iS < aSpots.size() && !bSafeShot && !pUnit->canMoveAfterAttacking(); iS++)
		{
			const Spot& kSpot = aSpots[iS];
			if(!CanShootFrom(pUnit, kSpot) || (bSole && kSpot.pPlot != pUnit->plot()) || IsFalling(kField, kSpot.pPlot) || !Survives(kField, pUnit, kSpot.pPlot))
				continue;
			for(size_t iT = 0; iT < kField.aTargets.size() && !bSafeShot; iT++)
			{
				const Target& kTarget = kField.aTargets[iT];
				bSafeShot = !kTarget.bCamp && !OutOfReach(pUnit, kTarget) && CanStrikeFrom(pUnit, kSpot.pPlot, kTarget.pPlot) && RangedDamage(pUnit, kTarget) > 0;
			}
		}
		for(size_t iS = 0; iS < aSpots.size(); iS++)
		{
			const Spot& kSpot = aSpots[iS];
			if(!CanShootFrom(pUnit, kSpot) || (bSole && kSpot.pPlot != pUnit->plot()))
				continue;
			for(size_t iT = 0; iT < kField.aTargets.size(); iT++)
			{
				const Target& kTarget = kField.aTargets[iT];
				if(kTarget.bCamp || OutOfReach(pUnit, kTarget) || !StrikesCity(kField, pUnit, kSpot.pPlot, kTarget))
					continue;
				if(kTarget.pPlot == pRoomFor && Distance(kSpot.pPlot, kTarget.pPlot) < 2 && !(kField.bHoldWallShoot && kField.bHoldWall && kSpot.pPlot == pUnit->plot() && MeleeBehind(GET_PLAYER(pUnit->getOwner()), kSpot.pPlot, pUnit)))
					continue;
				if(kPlan.pCity && kSpot.pPlot == kPlan.pHex)
					continue;
				if(kTarget.bSiege && !kField.bAssault && Distance(kSpot.pPlot, kTarget.pPlot) <= ZoneOf(kField, kTarget.pCity, pUnit->getTeam()))
					continue;
				if(!pUnit->canMoveAfterAttacking() && (ClosedZone(kField, kSpot.pPlot) || IsFalling(kField, kSpot.pPlot)))
					continue;
				const int iDealt = RangedDamage(pUnit, kTarget);
				if(iDealt <= 0)
					continue;
				bool bKill = false;
				int iValue = DamageValue(kTarget, iDealt, false, bKill);
				if(kField.bRingTargets && kField.bAssault && kTarget.pUnit && RingBlocker(kField, kTarget, kPlan))
					iValue = iValue * RING_TARGET_PERCENT / 100;
				if(kField.bCityTargets && ThreatensOurCity(kTarget.pUnit, pUnit->getOwner()))
					iValue = iValue * CAPTURER_TARGET_PERCENT / 100;
				if(kField.bMassAttack && kField.iRisk == 30 && kTarget.pUnit && NearSiege(kField, kTarget.pPlot, 2))
					iValue += MASS_ATTACK_VALUE;
				iValue = iValue * MinorTargetPercent(kField, pUnit, kTarget) / 100;
				if(bSafeShot && kTarget.pPlot != kPlan.pCity && !Survives(kField, pUnit, kSpot.pPlot, KilledBy(kTarget, bKill)))
					continue;
				if(kTarget.pCity && NoTrade(kField, kTarget.pCity) && kTarget.pPlot != kPlan.pCity && !pUnit->canMoveAfterAttacking() && !Survives(kField, pUnit, kSpot.pPlot, KilledBy(kTarget, bKill)))
					continue;
				const int iAfter = pUnit->canMoveAfterAttacking() ? iFlee : Exposure(kField, pUnit, kSpot.pPlot, iHP, KilledBy(kTarget, bKill));
				int iEndDeath = 0;
				const int iDoom = pUnit->canMoveAfterAttacking() ? 0 : DeathCost(kField, pUnit, aSpots, kSpot.pPlot, iHP, iSafest, aiDeathAt, &iEndDeath);
				if(!bKill && kTarget.pPlot != kPlan.pCity && (bHealLow || (bHoldLow && !pUnit->canMoveAfterAttacking() && iEndDeath > iSafest)))
					continue;
				Action kAction = {ACT_RANGED, pUnit->GetID(), NULL, kSpot.pPlot, kTarget.pPlot, iDealt, 0, iValue - (iAfter - iBase) - iDoom + (kTarget.pPlot == kPlan.pCity ? PLAN_SHOT_VALUE : 0), 0, iEndDeath};
				Consider(kBest, kAction);
			}
		}
		return;
	}
	if(bSole)
		return;
	const int iOurValue = UnitValue(pUnit);
	int iDeath = -1;
	for(size_t iS = 0; iS < aSpots.size(); iS++)
	{
		const Spot& kSpot = aSpots[iS];
		if(kSpot.iMoves <= 0)
			continue;
		for(size_t iT = 0; iT < kField.aTargets.size(); iT++)
		{
			const Target& kTarget = kField.aTargets[iT];
			if(OutOfReach(pUnit, kTarget))
				continue;
			if(kTarget.bCamp)
			{
				if(kSpot.pPlot == kTarget.pPlot && !pUnit->IsCanAttackRanged())
				{
					Action kAction = {ACT_MELEE, pUnit->GetID(), NULL, kSpot.pPlot, kTarget.pPlot, 0, 0, CAMP_VALUE - (Exposure(kField, pUnit, kSpot.pPlot, pUnit->GetCurrHitPoints(), NULL) - iBase)};
					Consider(kBest, kAction);
				}
				continue;
			}
			if(Distance(kSpot.pPlot, kTarget.pPlot) != 1 || !CanMelee(pUnit, kTarget))
				continue;
			if(kPlan.pCity && pUnit == kPlan.pUnit && kTarget.pPlot != kPlan.pCity)
				continue;
			int iDealt = 0;
			int iTaken = 0;
			MeleeOutcome(pUnit, kSpot.pPlot, kTarget, iDealt, iTaken);
			if(kPlan.pCity && pUnit == kPlan.pUnit && kTarget.pPlot == kPlan.pCity && iDealt < TargetLeft(kTarget))
				continue;
			const int iHPLeft = pUnit->GetCurrHitPoints() - iTaken;
			if(iHPLeft <= 0)
			{
				if(iDealt >= TargetLeft(kTarget) || (kTarget.bSiege && !kField.bAssault) || kTarget.pPlot == kPlan.pCity || (kTarget.pCity && NoTrade(kField, kTarget.pCity)))
					continue;
				if(iDeath < 0)
					iDeath = StayDeath(kField, pUnit, aSpots);
				bool bHit = false;
				const int iGain = DamageValue(kTarget, iDealt, true, bHit, pUnit);
				const int iLast = iGain - iOurValue * (100 - iDeath) / 100;
				const bool bStrong = iDealt * 100 >= LAST_STRIKE_PERCENT * TargetLeft(kTarget);
				if(iDeath > 0 && iGain > 0 && (iDeath >= 100 || (bStrong && iLast > 0)))
				{
					Action kAction = {ACT_LAST_STRIKE, pUnit->GetID(), NULL, kSpot.pPlot, kTarget.pPlot, iDealt, iTaken, iLast, 0, 100};
					Consider(kBest, kAction);
				}
				continue;
			}
			if(kTarget.bSiege && !kField.bAssault && iDealt < TargetLeft(kTarget))
				continue;
			if(kField.bAssaultTiming && kTarget.pCity && iDealt < TargetLeft(kTarget) && kTarget.pPlot != kPlan.pCity && !Killable(kTarget) && std::find(kField.aEnemyFallSoon.begin(), kField.aEnemyFallSoon.end(), kTarget.pPlot) == kField.aEnemyFallSoon.end())
				continue;
			bool bKill = false;
			int iValue = DamageValue(kTarget, iDealt, true, bKill, pUnit);
			iValue -= iOurValue * iTaken / pUnit->GetMaxHitPoints();
			const CvPlot* pEnd = (bKill && (kTarget.pCity || kTarget.pPlot->getNumUnits() <= 1)) ? kTarget.pPlot : kSpot.pPlot;
			if(ClosedZone(kField, pEnd) || IsFalling(kField, pEnd))
				continue;
			if(kTarget.pCity && NoTrade(kField, kTarget.pCity) && !bKill && kTarget.pPlot != kPlan.pCity && WorstIncoming(kField, pUnit, pEnd, pEnd == pUnit->plot() ? 0 : -pUnit->fortifyModifier()) >= iHPLeft)
				continue;
			iValue -= Exposure(kField, pUnit, pEnd, iHPLeft, KilledBy(kTarget, bKill)) - iBase;
			int iEndDeath = 0;
			if(!(bKill && kTarget.pCity))
				iValue -= DeathCost(kField, pUnit, aSpots, pEnd, iHPLeft, iSafest, aiDeathAt, &iEndDeath);
			if(!bKill && kTarget.pPlot != kPlan.pCity && (bHealLow || (bHoldLow && iEndDeath > iSafest)))
				continue;
			if(kTarget.pUnit && kTarget.pCity == NULL && kTarget.pPlot->getNumUnits() <= 1)
			{
				const int iLeft = TargetLeft(kTarget);
				const int iRisk = Exposure(kField, pUnit, kTarget.pPlot, iHPLeft, kTarget.pUnit) - Exposure(kField, pUnit, kSpot.pPlot, iHPLeft, kTarget.pUnit);
				if(iRisk > 0 && iDealt >= iLeft && kTarget.iRangedPotential >= iLeft)
					continue;
				if(iRisk > 0 && iDealt < iLeft && iLeft - iDealt <= kTarget.iRangedPotential)
					iValue += HIT_FIRST_VALUE;
			}
			if(kField.bMassAttack && kField.iRisk == 30 && kTarget.pUnit && NearSiege(kField, kTarget.pPlot, 2))
				iValue += MASS_ATTACK_VALUE;
			if(kField.bCityTargets && ThreatensOurCity(kTarget.pUnit, pUnit->getOwner()) && iValue > 0)
				iValue = iValue * CAPTURER_TARGET_PERCENT / 100;
			if(iValue > 0)
				iValue = iValue * MinorTargetPercent(kField, pUnit, kTarget) / 100;
			Action kAction = {ACT_MELEE, pUnit->GetID(), NULL, kSpot.pPlot, kTarget.pPlot, iDealt, iTaken, iValue, 0, iEndDeath};
			Consider(kBest, kAction);
		}
	}
}

int StepLeft(const CvUnit* pUnit, const Spot& kFrom, const CvPlot* pTo)
{
	if(kFrom.iMoves <= 0 || pTo->isImpassable() || pTo->isWater() != (pUnit->getDomainType() == DOMAIN_SEA))
		return 0;
	if(CvUnitMovement::ConsumesAllMoves(pUnit, kFrom.pPlot, pTo) || CvUnitMovement::IsSlowedByZOC(pUnit, kFrom.pPlot, pTo))
		return 0;
	return kFrom.iMoves - CvUnitMovement::MovementCostNoZOC(pUnit, kFrom.pPlot, pTo, pUnit->baseMoves(), pUnit->maxMoves(), kFrom.iMoves);
}

bool CapturesNow(const CvUnit* pUnit, const std::vector<Spot>& aSpots, const Target& kTarget)
{
	if(pUnit->isOutOfAttacks() || !CanMelee(pUnit, kTarget) || SoleDefender(pUnit))
		return false;
	for(size_t iS = 0; iS < aSpots.size(); iS++)
	{
		if(aSpots[iS].iMoves <= 0 || Distance(aSpots[iS].pPlot, kTarget.pPlot) != 1)
			continue;
		int iDealt = 0;
		int iTaken = 0;
		MeleeOutcome(pUnit, aSpots[iS].pPlot, kTarget, iDealt, iTaken);
		if(iDealt >= TargetLeft(kTarget) && iTaken < pUnit->GetCurrHitPoints())
			return true;
	}
	return false;
}

bool PlanCapture(const Battlefield& kField, const std::vector<CvUnit*>& aUnits, const std::vector< std::vector<Spot> >& aUnitSpots, CapturePlan& kPlan)
{
	kPlan.pCity = NULL;
	kPlan.pHex = NULL;
	kPlan.pUnit = NULL;
	kPlan.bAside = false;
	int iBestCost = MAX_INT;
	for(size_t iT = 0; iT < kField.aTargets.size(); iT++)
	{
		const Target& kTarget = kField.aTargets[iT];
		if(kTarget.pCity == NULL)
			continue;
		const int iLeft = TargetLeft(kTarget);
		int iVolley = 0;
		int iExtra = 0;
		for(size_t iU = 0; iU < aUnits.size(); iU++)
		{
			CvUnit* pUnit = aUnits[iU];
			if(!pUnit->IsCanAttackRanged() || pUnit->isOutOfAttacks() || SoleDefender(pUnit) || OutOfReach(pUnit, kTarget))
				continue;
			const std::vector<Spot>& aSpots = aUnitSpots[iU];
			bool bShoots = false;
			for(size_t iS = 0; iS < aSpots.size() && !bShoots; iS++)
				bShoots = CanShootFrom(pUnit, aSpots[iS]) && StrikesCity(kField, pUnit, aSpots[iS].pPlot, kTarget);
			if(bShoots)
				iVolley += pUnit->GetRangeCombatDamage(NULL, kTarget.pCity, false);
			else if(kField.bStepAside && ShotBlocker(pUnit, kTarget, aUnits, NULL, NULL))
				iExtra += pUnit->GetRangeCombatDamage(NULL, kTarget.pCity, false);
		}
		const bool bAside = iExtra > 0 && iLeft - iVolley > 1 && iLeft - iVolley - iExtra <= 1;
		if(bAside)
			iVolley += iExtra;
		const int iAfter = std::max(1, iLeft - iVolley);
		for(size_t iM = 0; iM < aUnits.size(); iM++)
		{
			CvUnit* pMelee = aUnits[iM];
			if(pMelee->isOutOfAttacks() || !CanMelee(pMelee, kTarget) || SoleDefender(pMelee) || OutOfReach(pMelee, kTarget))
				continue;
			const std::vector<Spot>& aSpots = aUnitSpots[iM];
			for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
			{
				const CvPlot* pHex = plotDirection(kTarget.pPlot->getX(), kTarget.pPlot->getY(), (DirectionTypes)iDir);
				if(pHex == NULL || pHex->isImpassable() || pHex->isWater() != (pMelee->getDomainType() == DOMAIN_SEA) || pHex->isVisibleEnemyUnit(pMelee->getOwner()))
					continue;
				const bool bOccupied = pHex != pMelee->plot() && HasOwnCombatUnit(pHex, pMelee->getOwner(), pMelee);
				bool bReach = false;
				for(size_t iS = 0; iS < aSpots.size() && !bReach; iS++)
				{
					if(!bOccupied && aSpots[iS].pPlot == pHex)
						bReach = aSpots[iS].iMoves > 0;
					else if(bOccupied && Distance(aSpots[iS].pPlot, pHex) == 1)
						bReach = StepLeft(pMelee, aSpots[iS], pHex) > 0;
				}
				if(!bReach)
					continue;
				int iHexAfter = iAfter;
				if(bOccupied)
				{
					const CvUnit* pOccupant = NULL;
					size_t iOcc = 0;
					for(size_t iO = 0; iO < aUnits.size() && pOccupant == NULL; iO++)
					{
						if(aUnits[iO] != pMelee && aUnits[iO]->plot() == pHex && !SoleDefender(aUnits[iO]))
						{
							pOccupant = aUnits[iO];
							iOcc = iO;
						}
					}
					if(pOccupant == NULL)
						continue;
					if(pOccupant->IsCanAttackRanged() && !pOccupant->isOutOfAttacks() && !OutOfReach(pOccupant, kTarget))
					{
						bool bKeepsShot = false;
						const std::vector<Spot>& aAway = aUnitSpots[iOcc];
						for(size_t iA = 1; iA < aAway.size() && !bKeepsShot; iA++)
							bKeepsShot = Distance(aAway[iA].pPlot, kTarget.pPlot) >= 2 && CanShootFrom(pOccupant, aAway[iA]) && CanStrikeFrom(pOccupant, aAway[iA].pPlot, kTarget.pPlot);
						if(!bKeepsShot)
							iHexAfter = std::max(1, iLeft - (iVolley - pOccupant->GetRangeCombatDamage(NULL, kTarget.pCity, false)));
					}
				}
				int iDealt = 0;
				int iTaken = 0;
				MeleeOutcome(pMelee, pHex, kTarget, iDealt, iTaken);
				if(iDealt < iHexAfter)
					continue;
				const int iCost = (bOccupied ? 1000 : 0) + (iLeft > iDealt ? 500 : 0) + iTaken * 10 + UnitValue(pMelee) / 10;
				if(iCost < iBestCost)
				{
					iBestCost = iCost;
					kPlan.pCity = kTarget.pPlot;
					kPlan.pHex = pHex;
					kPlan.pUnit = pMelee;
					kPlan.iVolley = iVolley;
					kPlan.iAfter = iHexAfter;
					kPlan.iDealt = iDealt;
					kPlan.bAside = bAside;
				}
			}
		}
	}
	return kPlan.pCity != NULL;
}

void RoomForCapture(const CvPlayer& kPlayer, const Battlefield& kField, const std::vector<CvUnit*>& aUnits, const std::vector< std::vector<Spot> >& aUnitSpots, Action& kBest, const CapturePlan& kPlan)
{
	for(size_t iT = 0; iT < kField.aTargets.size(); iT++)
	{
		const Target& kTarget = kField.aTargets[iT];
		if(kTarget.pCity == NULL)
			continue;
		const bool bPlanned = kPlan.pCity == kTarget.pPlot;
		bool bDirect = false;
		for(size_t iU = 0; iU < aUnits.size() && !bDirect; iU++)
			bDirect = !OutOfReach(aUnits[iU], kTarget) && CapturesNow(aUnits[iU], aUnitSpots[iU], kTarget);
		if(bDirect && !bPlanned)
			continue;
		for(size_t iM = 0; iM < aUnits.size(); iM++)
		{
			CvUnit* pMelee = aUnits[iM];
			if(pMelee->isOutOfAttacks() || !CanMelee(pMelee, kTarget) || SoleDefender(pMelee) || OutOfReach(pMelee, kTarget))
				continue;
			const std::vector<Spot>& aSpots = aUnitSpots[iM];
			for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
			{
				CvPlot* pRoom = plotDirection(kTarget.pPlot->getX(), kTarget.pPlot->getY(), (DirectionTypes)iDir);
				if(pRoom == NULL || pRoom == pMelee->plot() || !HasOwnCombatUnit(pRoom, kPlayer.GetID(), pMelee))
					continue;
				if(bPlanned && (pRoom != kPlan.pHex || pMelee != kPlan.pUnit))
					continue;
				bool bReach = false;
				for(size_t iS = 0; iS < aSpots.size() && !bReach; iS++)
					bReach = Distance(aSpots[iS].pPlot, pRoom) == 1 && StepLeft(pMelee, aSpots[iS], pRoom) > 0;
				if(!bReach)
					continue;
				int iDealt = 0;
				int iTaken = 0;
				MeleeOutcome(pMelee, pRoom, kTarget, iDealt, iTaken);
				if(bPlanned ? iDealt < kPlan.iAfter : (iDealt < TargetLeft(kTarget) || iTaken >= pMelee->GetCurrHitPoints()))
					continue;
				bool bKill = false;
				const int iGain = DamageValue(kTarget, bPlanned ? TargetLeft(kTarget) : iDealt, true, bKill, pMelee);
				for(size_t iO = 0; iO < aUnits.size(); iO++)
				{
					CvUnit* pOther = aUnits[iO];
					if(pOther == pMelee || pOther->plot() != pRoom || SoleDefender(pOther))
						continue;
					const int iHP = pOther->GetCurrHitPoints();
					const int iStay = Exposure(kField, pOther, pRoom, iHP, NULL);
					const Spot* pAway = NULL;
					int iAwayScore = MIN_INT;
					const std::vector<Spot>& aAway = aUnitSpots[iO];
					for(size_t iA = 1; iA < aAway.size(); iA++)
					{
						if(Distance(aAway[iA].pPlot, kTarget.pPlot) < 2)
							continue;
						if(kField.bRoomSafe && (ClosedZone(kField, aAway[iA].pPlot) || IsFalling(kField, aAway[iA].pPlot) || !Survives(kField, pOther, aAway[iA].pPlot)))
							continue;
						int iScore = -Exposure(kField, pOther, aAway[iA].pPlot, iHP, NULL);
						if(pOther->IsCanAttackRanged() && !pOther->isOutOfAttacks() && CanShootFrom(pOther, aAway[iA]) && CanStrikeFrom(pOther, aAway[iA].pPlot, kTarget.pPlot))
							iScore += bPlanned ? PLAN_SHOT_VALUE : IN_RANGE_VALUE;
						if(iScore > iAwayScore)
						{
							iAwayScore = iScore;
							pAway = &aAway[iA];
						}
					}
					if(pAway == NULL)
						continue;
					const int iValue = iGain - 1 - std::max(0, Exposure(kField, pOther, pAway->pPlot, iHP, NULL) - iStay);
					Action kAction = {ACT_ROOM, pOther->GetID(), NULL, pAway->pPlot, kTarget.pPlot, iDealt, iTaken, iValue, pMelee->GetID()};
					Consider(kBest, kAction);
				}
			}
		}
	}
}

void RoomForShot(const Battlefield& kField, const std::vector<CvUnit*>& aUnits, const std::vector< std::vector<Spot> >& aUnitSpots, Action& kBest, const CapturePlan& kPlan)
{
	if(!kField.bStepAside || kPlan.pCity == NULL || !kPlan.bAside)
		return;
	const Target* pTarget = NULL;
	for(size_t iT = 0; iT < kField.aTargets.size() && pTarget == NULL; iT++)
	{
		if(kField.aTargets[iT].pPlot == kPlan.pCity)
			pTarget = &kField.aTargets[iT];
	}
	if(pTarget == NULL)
		return;
	for(size_t iR = 0; iR < aUnits.size(); iR++)
	{
		CvUnit* pShooter = aUnits[iR];
		if(!pShooter->IsCanAttackRanged() || pShooter->isOutOfAttacks() || SoleDefender(kField, pShooter) || OutOfReach(pShooter, *pTarget))
			continue;
		bool bShoots = false;
		for(size_t iS = 0; iS < aUnitSpots[iR].size() && !bShoots; iS++)
			bShoots = CanShootFrom(pShooter, aUnitSpots[iR][iS]) && StrikesCity(kField, pShooter, aUnitSpots[iR][iS].pPlot, *pTarget);
		if(bShoots)
			continue;
		CvPlot* pSpot = NULL;
		const CvUnit* pBlock = ShotBlocker(pShooter, *pTarget, aUnits, kPlan.pUnit, &pSpot);
		size_t iB = aUnits.size();
		for(size_t i = 0; i < aUnits.size() && pBlock; i++)
		{
			if(aUnits[i] == pBlock)
				iB = i;
		}
		if(iB == aUnits.size())
			continue;
		const Spot* pAway = NULL;
		int iBest = MIN_INT;
		for(size_t iA = 1; iA < aUnitSpots[iB].size(); iA++)
		{
			const CvPlot* pPlot = aUnitSpots[iB][iA].pPlot;
			if(pPlot == pSpot || pPlot->isCity() || ClosedZone(kField, pPlot) || IsFalling(kField, pPlot) || !Survives(kField, pBlock, pPlot))
				continue;
			const int iScore = -Exposure(kField, pBlock, pPlot, pBlock->GetCurrHitPoints(), NULL) - (CanStrikeFrom(pShooter, pPlot, pTarget->pPlot) ? IN_RANGE_VALUE : 0);
			if(iScore > iBest)
			{
				iBest = iScore;
				pAway = &aUnitSpots[iB][iA];
			}
		}
		if(pAway == NULL)
			continue;
		Action kAction = {ACT_ROOM, pBlock->GetID(), NULL, pAway->pPlot, const_cast<CvPlot*>(kPlan.pCity), 0, 0, PLAN_SHOT_VALUE, pShooter->GetID()};
		Consider(kBest, kAction);
	}
}

CvString Describe(const CvPlayer& kPlayer, const Action& kAction)
{
	CvString strWhat;
	const CvUnit* pUnit = kAction.iUnitID >= 0 ? kPlayer.getUnit(kAction.iUnitID) : NULL;
	strWhat.Format("%s %d from %d:%d at %d:%d dealt %d taken %d", pUnit ? pUnit->getUnitInfo().GetType() : (kAction.pCity ? kAction.pCity->getNameKey() : "?"), kAction.iUnitID,
		kAction.pFrom->getX(), kAction.pFrom->getY(), kAction.pTarget->getX(), kAction.pTarget->getY(), kAction.iDealt, kAction.iTaken);
	return strWhat;
}

void Finish(CvUnit* pUnit)
{
	pUnit->SetTurnProcessed(true);
	if(pUnit->GetLengthMissionQueue() > 0)
		pUnit->ClearMissionQueue();
	if(pUnit->canMove())
	{
		if(pUnit->canFortify(pUnit->plot()))
			pUnit->PushMission(CvTypes::getMISSION_FORTIFY());
		else
			pUnit->PushMission(CvTypes::getMISSION_SKIP());
	}
}

void MoveTo(CvPlayerAI& kPlayer, ReachCache& kCache, CvUnit* pUnit, const CvPlot* pTo, const char* szKind, int iValue)
{
	if(pTo == pUnit->plot())
	{
		Log(kPlayer, "stay", CvString::format("%s %d at %d:%d after %s", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pUnit->getX(), pUnit->getY(), szKind), iValue);
		return;
	}
	kCache.Touch(pUnit->plot());
	kCache.Touch(pTo);
	CvString strWhat;
	strWhat.Format("%s %d from %d:%d to %d:%d", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pUnit->getX(), pUnit->getY(), pTo->getX(), pTo->getY());
	Log(kPlayer, szKind, strWhat, iValue);
	pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), pTo->getX(), pTo->getY());
}

bool Execute(CvPlayerAI& kPlayer, ReachCache& kCache, const Action& kAction)
{
	kCache.Touch(kAction.pFrom);
	kCache.Touch(kAction.pTarget);
	const char* aszNames[] = {"none", "city strike", "ranged", "melee", "make room", "last strike"};
	if(kAction.eType == ACT_ROOM)
	{
		CvUnit* pOther = kPlayer.getUnit(kAction.iUnitID);
		const CvUnit* pMelee = kPlayer.getUnit(kAction.iForID);
		if(pOther == NULL || pMelee == NULL)
			return false;
		kCache.Touch(pOther->plot());
		Log(kPlayer, aszNames[kAction.eType], CvString::format("%s %d from %d:%d to %d:%d for %s %d at %d:%d dealt %d taken %d", pOther->getUnitInfo().GetType(), pOther->GetID(), pOther->getX(), pOther->getY(), kAction.pFrom->getX(), kAction.pFrom->getY(), pMelee->getUnitInfo().GetType(), pMelee->GetID(), kAction.pTarget->getX(), kAction.pTarget->getY(), kAction.iDealt, kAction.iTaken), kAction.iValue);
		pOther->PushMission(CvTypes::getMISSION_MOVE_TO(), kAction.pFrom->getX(), kAction.pFrom->getY());
		if(!pOther->isDelayedDeath() && pOther->plot() != kAction.pFrom)
		{
			Log(kPlayer, "move failed", Describe(kPlayer, kAction), 0);
			Finish(pOther);
		}
		return true;
	}
	Log(kPlayer, aszNames[kAction.eType], Describe(kPlayer, kAction), kAction.iValue);
	if(kAction.iDeath >= RISK_LOG_PERCENT && kAction.iUnitID >= 0)
	{
		const CvUnit* pRisky = kPlayer.getUnit(kAction.iUnitID);
		if(pRisky)
			Log(kPlayer, "risk accepted", CvString::format("%s %d at %d:%d death %d after %s", pRisky->getUnitInfo().GetType(), pRisky->GetID(), kAction.pFrom->getX(), kAction.pFrom->getY(), kAction.iDeath, aszNames[kAction.eType]), kAction.iDeath);
	}
	if(kAction.eType == ACT_CITY_STRIKE)
	{
		kAction.pCity->doTask(TASK_RANGED_ATTACK, kAction.pTarget->getX(), kAction.pTarget->getY(), 0);
		return true;
	}
	CvUnit* pUnit = kPlayer.getUnit(kAction.iUnitID);
	if(pUnit == NULL)
		return false;
	kCache.Touch(pUnit->plot());
	const CvPlot* pBefore = pUnit->plot();
	const int iMovesBefore = pUnit->getMoves();
	const bool bOutBefore = pUnit->isOutOfAttacks();
	if(pUnit->plot() != kAction.pFrom)
	{
		pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), kAction.pFrom->getX(), kAction.pFrom->getY());
		if(pUnit->isDelayedDeath())
			return true;
		if(pUnit->plot() != kAction.pFrom || !pUnit->canMove())
		{
			Log(kPlayer, "move failed", Describe(kPlayer, kAction), 0);
			Finish(pUnit);
			return false;
		}
	}
	if(kAction.eType == ACT_RANGED)
	{
		if(pUnit->isMustSetUpToRangedAttack() && !pUnit->isSetUpForRangedAttack())
			pUnit->PushMission(CvTypes::getMISSION_SET_UP_FOR_RANGED_ATTACK());
		if(!pUnit->canRangeStrikeAt(kAction.pTarget->getX(), kAction.pTarget->getY()))
		{
			Log(kPlayer, "strike failed", Describe(kPlayer, kAction), 0);
			Finish(pUnit);
			return false;
		}
		pUnit->PushMission(CvTypes::getMISSION_RANGE_ATTACK(), kAction.pTarget->getX(), kAction.pTarget->getY());
	}
	else
	{
		pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), kAction.pTarget->getX(), kAction.pTarget->getY());
	}
	if(pUnit->isDelayedDeath())
		return true;
	if(!pUnit->canMove() || (pUnit->isOutOfAttacks() && !pUnit->canMoveAfterAttacking()))
		pUnit->SetTurnProcessed(true);
	else if(pUnit->plot() == pBefore && pUnit->getMoves() == iMovesBefore && pUnit->isOutOfAttacks() == bOutBefore)
	{
		Log(kPlayer, "no effect", Describe(kPlayer, kAction), 0);
		Finish(pUnit);
	}
	return true;
}

void Garrison(CvPlayerAI& kPlayer, ReachCache& kCache, Battlefield& kField)
{
	std::vector<Spot> aSpots;
	int iCityLoop = 0;
	for(CvCity* pCity = kPlayer.firstCity(&iCityLoop); pCity != NULL; pCity = kPlayer.nextCity(&iCityLoop))
	{
		if(HumanizedWar::LandDefenders(pCity->plot(), kPlayer.GetID()) > 0 || IsFalling(kField, pCity->plot()))
			continue;
		bool bThreat = false;
		for(size_t i = 0; i < kField.aEnemies.size() && !bThreat; i++)
			bThreat = kField.aEnemies[i]->IsCombatUnit() && Distance(kField.aEnemies[i]->plot(), pCity->plot()) <= 3;
		if(!bThreat)
			continue;
		CvUnit* pBest = NULL;
		int iBestScore = 0;
		int iLoop = 0;
		for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
		{
			if(!Steerable(pUnit) || pUnit->getDomainType() != DOMAIN_LAND || SoleDefender(kField, pUnit) || Distance(pUnit->plot(), pCity->plot()) > 4)
				continue;
			aSpots = kCache.Get(pUnit);
			bool bReach = false;
			for(size_t i = 0; i < aSpots.size() && !bReach; i++)
				bReach = aSpots[i].pPlot == pCity->plot();
			if(!bReach)
				continue;
			const int iScore = pUnit->GetCurrHitPoints() + (pUnit->IsCanAttackRanged() ? 0 : 50);
			if(iScore > iBestScore)
			{
				iBestScore = iScore;
				pBest = pUnit;
			}
		}
		if(pBest == NULL)
			continue;
		MoveTo(kPlayer, kCache, pBest, pCity->plot(), "garrison", iBestScore);
		if(!pBest->isDelayedDeath())
			Finish(pBest);
		Count(kField);
	}
}

int NearestTarget(const CvPlot* pPlot, const Battlefield& kField)
{
	int iBest = MAX_INT;
	for(size_t i = 0; i < kField.aTargets.size(); i++)
		iBest = std::min(iBest, Distance(pPlot, kField.aTargets[i].pPlot));
	return iBest;
}

const CvPlot* CampaignStep(const CvPlayer& kPlayer, CvUnit* pUnit)
{
	const CvPlot* pGoal = HumanizedWar::CampaignGoal(kPlayer, pUnit);
	const CvPlot* pStep = NULL;
	if(pGoal && Distance(pUnit->plot(), pGoal) > DETOUR_RANGE)
		StepTowards(kPlayer, pUnit, pGoal, &pStep);
	return pStep;
}

bool WallCapturer(const CvPlayer& kPlayer, const CvPlot* pCity, const CvUnit* pExcept)
{
	for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
	{
		const CvPlot* pWall = plotDirection(pCity->getX(), pCity->getY(), (DirectionTypes)iDir);
		for(int iU = 0; pWall && iU < pWall->getNumUnits(); iU++)
		{
			const CvUnit* pUnit = pWall->getUnitByIndex(iU);
			if(pUnit && pUnit != pExcept && pUnit->getOwner() == kPlayer.GetID() && pUnit->IsCombatUnit() && !pUnit->IsCanAttackRanged() && !pUnit->isNoCapture())
				return true;
		}
	}
	return false;
}

int ApproachCost(const CvPlayer& kPlayer, const CvUnit* pUnit, const CvPlot* pPlot, const Battlefield& kField, const CvPlot* pStep)
{
	const CvPlot* pGoal = HumanizedWar::CampaignGoal(kPlayer, pUnit);
	if(pGoal)
	{
		const int iDistance = pStep ? Distance(pPlot, pStep) + Distance(pStep, pGoal) : Distance(pPlot, pGoal);
		if(!HumanizedWar::IsCampaignTarget(kPlayer, pGoal))
			return GATHER_PULL * std::max(0, iDistance - GATHER_STAND);
		if(!kField.bAssault)
			return STAGE_PULL * abs(iDistance - (pGoal->getPlotCity() ? ZoneOf(kField, pGoal->getPlotCity(), pUnit->getTeam()) + 1 : STAGE_STAND));
		const CvCity* pCity = pGoal->getPlotCity();
		const bool bLow = pCity && pCity->getDamage() * 2 >= pCity->GetMaxHitPoints();
		const bool bRotate = kField.bRotate && pCity && !pUnit->isNoCapture() && !WallCapturer(kPlayer, pGoal, pUnit);
		const int iStand = pUnit->IsCanAttackRanged() ? std::max(1, pUnit->GetRange()) : ((bLow || bRotate || pUnit->IsCityAttackOnly()) ? 1 : 2);
		return CAMPAIGN_PULL * std::max(0, iDistance - iStand);
	}
	return APPROACH_COST * NearestTarget(pPlot, kField);
}

bool InRangeOfTarget(const CvUnit* pUnit, const CvPlot* pPlot, const Battlefield& kField)
{
	for(size_t i = 0; i < kField.aTargets.size(); i++)
	{
		const Target& kTarget = kField.aTargets[i];
		if(kTarget.bCamp || (kTarget.bSiege && !kField.bAssault && Distance(pPlot, kTarget.pPlot) <= ZoneOf(kField, kTarget.pCity, pUnit->getTeam())))
			continue;
		if(CanStrikeFrom(pUnit, pPlot, kTarget.pPlot))
			return true;
	}
	return false;
}

int RangedNear(const CvPlayer& kPlayer, const CvPlot* pPlot)
{
	int iCount = 0;
	for(int iDY = -2; iDY <= 2; iDY++)
	{
		for(int iDX = -2; iDX <= 2; iDX++)
		{
			const CvPlot* pLoop = plotXYWithRangeCheck(pPlot->getX(), pPlot->getY(), iDX, iDY, 2);
			if(pLoop == NULL || pLoop == pPlot)
				continue;
			for(int i = 0; i < pLoop->getNumUnits(); i++)
			{
				const CvUnit* pUnit = pLoop->getUnitByIndex(i);
				if(pUnit && pUnit->getOwner() == kPlayer.GetID() && pUnit->IsCanAttackRanged() && pUnit->getDomainType() == DOMAIN_LAND)
					iCount++;
			}
		}
	}
	return iCount;
}

CvString ForecastText(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot)
{
	const int iFortify = pPlot == pUnit->plot() ? 0 : -pUnit->fortifyModifier();
	CvString strStrikers;
	for(size_t i = 0; i < kField.aEnemies.size(); i++)
	{
		const CvUnit* pEnemy = kField.aEnemies[i];
		if(!pEnemy->isDelayedDeath() && Strikes(pEnemy, pPlot))
			strStrikers += CvString::format(" u%d:%d:%d", (int)pEnemy->getOwner(), pEnemy->GetID(), EnemyHit(pEnemy, pUnit, pPlot, iFortify, 0));
	}
	for(size_t i = 0; i < kField.aEnemyCities.size(); i++)
	{
		const CvCity* pCity = kField.aEnemyCities[i];
		if(CityShootsAt(pCity, pPlot))
			strStrikers += CvString::format(" c%d:%d:%d", (int)pCity->getOwner(), pCity->GetID(), CityHit(pCity, pUnit, pPlot, iFortify, 0));
	}
	for(size_t i = 0; i < kField.aGarrison.size(); i++)
	{
		const CvCity* pCity = kField.aGarrison[i];
		if(GarrisonReaches(kField, pCity, pPlot))
			strStrikers += CvString::format(" g%d:%d:%d", (int)pCity->getOwner(), pCity->GetID(), GarrisonHit(kField, pCity, pUnit, pPlot, iFortify));
	}
	const int iHP = pUnit->GetCurrHitPoints();
	bool bKilled = false;
	const int iFocus = FocusDamage(kField, pUnit, pPlot, iHP, iFortify, NULL, bKilled);
	return CvString::format("hp %d, worst %d, focus %d, killed %d, death %d, threat %d, strikers%s", iHP, WorstIncoming(kField, pUnit, pPlot, iFortify, NULL), iFocus, bKilled ? 1 : 0, DeathPercent(kField, pUnit, pPlot, iHP, iFortify), Threat(kField, pUnit, pPlot, iHP, NULL), strStrikers.c_str());
}

void LogDecision(const CvPlayer& kPlayer, const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, const char* szKind)
{
	FILogFile* pLog = GC.getLogging() && GC.getAILogging() ? LOGFILEMGR.GetLog("HumanizedForecastLog.csv", FILogFile::kDontTimeStamp) : NULL;
	if(!pLog || pUnit == NULL || pPlot == NULL || pUnit->isDelayedDeath() || pPlot->isFriendlyCity(*pUnit, false))
		return;
	CvString strLog;
	strLog.Format("%03d, %d, decide, %s, %d, %s, %d, %d, %s", GC.getGame().getGameTurn(), (int)kPlayer.GetID(), szKind, pUnit->GetID(), pUnit->getUnitInfo().GetType(), pPlot->getX(), pPlot->getY(), ForecastText(kField, pUnit, pPlot).c_str());
	pLog->Msg(strLog);
}

void LogRisk(const CvPlayer& kPlayer, const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pEnd, const char* szWhy)
{
	if(pEnd == NULL)
		return;
	LogDecision(kPlayer, kField, pUnit, pEnd, szWhy);
	const int iDeath = DeathPercent(kField, pUnit, pEnd, pUnit->GetCurrHitPoints(), pEnd == pUnit->plot() ? 0 : -pUnit->fortifyModifier());
	if(iDeath >= RISK_LOG_PERCENT)
		Log(kPlayer, "risk accepted", CvString::format("%s %d at %d:%d death %d after %s", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pEnd->getX(), pEnd->getY(), iDeath, szWhy), iDeath);
}

int WorstRoll(const Battlefield& kField, const CvUnit* pUnit, int iHit, bool bRanged)
{
	if(!kField.bWorstRoll || !pUnit->IsCanDefend())
		return iHit;
	const int iMin = bRanged ? GC.getRANGE_ATTACK_SAME_STRENGTH_MIN_DAMAGE() : GC.getATTACK_SAME_STRENGTH_MIN_DAMAGE();
	const int iExtra = (bRanged ? GC.getRANGE_ATTACK_SAME_STRENGTH_POSSIBLE_EXTRA_DAMAGE() : GC.getATTACK_SAME_STRENGTH_POSSIBLE_EXTRA_DAMAGE()) - 1;
	return iHit * 2 * (iMin + iExtra) / std::max(1, 2 * iMin + iExtra);
}

int WorstIncoming(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, int iFortify, const CvUnit* pIgnore)
{
	if(pPlot->isFriendlyCity(*pUnit, false))
		return 0;
	int iUnits = 0;
	for(size_t i = 0; i < kField.aEnemies.size(); i++)
	{
		const CvUnit* pEnemy = kField.aEnemies[i];
		if(pEnemy == pIgnore || pEnemy->isDelayedDeath() || !Strikes(pEnemy, pPlot))
			continue;
		iUnits += WorstRoll(kField, pUnit, EnemyHit(pEnemy, pUnit, pPlot, iFortify, 0), pEnemy->IsCanAttackRanged());
	}
	iUnits += WorstRoll(kField, pUnit, GarrisonDamage(kField, pUnit, pPlot, pUnit->GetCurrHitPoints(), iFortify, false), true);
	int iCity = 0;
	for(size_t i = 0; i < kField.aEnemyCities.size(); i++)
	{
		const CvCity* pCity = kField.aEnemyCities[i];
		if(!CityShootsAt(pCity, pPlot))
			continue;
		const int iHit = WorstRoll(kField, pUnit, CityHit(pCity, pUnit, pPlot, iFortify, 0), true);
		iCity = kField.bAllCityStrikes ? iCity + iHit : std::max(iCity, iHit);
	}
	return iUnits + iCity;
}

bool InCityFire(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot)
{
	if(pPlot->isFriendlyCity(*pUnit, false))
		return false;
	for(size_t i = 0; i < kField.aEnemyCities.size(); i++)
	{
		if(CityShootsAt(kField.aEnemyCities[i], pPlot))
			return true;
	}
	return false;
}

bool InEnemyReach(const Battlefield& kField, const CvPlot* pPlot)
{
	for(size_t i = 0; i < kField.aEnemies.size(); i++)
	{
		if(!kField.aEnemies[i]->isDelayedDeath() && Strikes(kField.aEnemies[i], pPlot))
			return true;
	}
	return false;
}

bool CanLeaveCityFire(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pFrom, bool bField = false)
{
	const int iBase = pUnit->baseMoves();
	const int iFull = iBase * GC.getMOVE_DENOMINATOR();
	const bool bSea = pUnit->getDomainType() == DOMAIN_SEA;
	std::map<int, int> aiLeft;
	std::vector<const CvPlot*> apOpen(1, pFrom);
	aiLeft[pFrom->GetPlotIndex()] = iFull;
	while(!apOpen.empty())
	{
		size_t iPick = 0;
		for(size_t i = 1; i < apOpen.size(); i++)
		{
			if(aiLeft[apOpen[i]->GetPlotIndex()] > aiLeft[apOpen[iPick]->GetPlotIndex()])
				iPick = i;
		}
		const CvPlot* pAt = apOpen[iPick];
		apOpen.erase(apOpen.begin() + iPick);
		const int iLeft = aiLeft[pAt->GetPlotIndex()];
		if(iLeft <= 0)
			continue;
		for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
		{
			const CvPlot* pTo = plotDirection(pAt->getX(), pAt->getY(), (DirectionTypes)iDir);
			if(pTo == NULL || pTo->isWater() != bSea || pTo->isImpassable() || !pUnit->canEnterTerrain(*pTo) || pTo->isVisibleEnemyUnit(pUnit->getOwner()) || (pTo->isCity() && !pTo->isFriendlyCity(*pUnit, false)))
				continue;
			if(!InCityFire(kField, pUnit, pTo) && !(bField && InEnemyReach(kField, pTo)) && !(kField.bPlaceExit && pUnit->IsCombatUnit() && HasOwnCombatUnit(pTo, pUnit->getOwner(), pUnit)))
				return true;
			const bool bStop = CvUnitMovement::ConsumesAllMoves(pUnit, pAt, pTo) || CvUnitMovement::IsSlowedByZOC(pUnit, pAt, pTo);
			const int iNext = bStop ? 0 : std::max(0, iLeft - CvUnitMovement::MovementCost(pUnit, pAt, pTo, iBase, iFull, iLeft));
			std::map<int, int>::iterator it = aiLeft.find(pTo->GetPlotIndex());
			if(it == aiLeft.end() || iNext > it->second)
			{
				aiLeft[pTo->GetPlotIndex()] = iNext;
				apOpen.push_back(pTo);
			}
		}
	}
	return false;
}

bool Survives(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, const CvUnit* pIgnore)
{
	const int iFortify = pPlot == pUnit->plot() ? 0 : -pUnit->fortifyModifier();
	int iIncoming = WorstIncoming(kField, pUnit, pPlot, iFortify, pIgnore);
	if(kField.bTwoTurnCity && !pPlot->isFriendlyCity(*pUnit, false))
	{
		int iSecond = 0;
		for(size_t i = 0; i < kField.aEnemyCities.size(); i++)
		{
			const CvCity* pCity = kField.aEnemyCities[i];
			if(CityShootsAt(pCity, pPlot) && std::find(kField.aEnemyFalling.begin(), kField.aEnemyFalling.end(), pCity->plot()) == kField.aEnemyFalling.end())
				iSecond = std::max(iSecond, CityHit(pCity, pUnit, pPlot, iFortify, 0));
		}
		iIncoming += iSecond;
	}
	if(kField.bExitBudget && iIncoming < pUnit->GetCurrHitPoints() && !pPlot->isFriendlyCity(*pUnit, false))
	{
		int iNext = 0;
		for(size_t i = 0; i < kField.aEnemyCities.size(); i++)
		{
			const CvCity* pCity = kField.aEnemyCities[i];
			if(CityShootsAt(pCity, pPlot) && std::find(kField.aEnemyFalling.begin(), kField.aEnemyFalling.end(), pCity->plot()) == kField.aEnemyFalling.end())
				iNext = std::max(iNext, CityHit(pCity, pUnit, pPlot, iFortify, 0));
		}
		if(iNext > 0 && iIncoming + iNext >= pUnit->GetCurrHitPoints() && !CanLeaveCityFire(kField, pUnit, pPlot))
			return false;
	}
	if(kField.bFieldExit && iIncoming > 0 && iIncoming < pUnit->GetCurrHitPoints() && iIncoming * 2 >= pUnit->GetCurrHitPoints() && !pPlot->isFriendlyCity(*pUnit, false) && !CanLeaveCityFire(kField, pUnit, pPlot, true))
		return false;
	return iIncoming < pUnit->GetCurrHitPoints();
}

int TrapCost(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot)
{
	if(!kField.bPlaceExit || pPlot->isFriendlyCity(*pUnit, false))
		return 0;
	const int iHP = pUnit->GetCurrHitPoints();
	const int iIncoming = Threat(kField, pUnit, pPlot, iHP, NULL);
	if(iIncoming >= iHP)
		return 0;
	const int iFortify = pPlot == pUnit->plot() ? 0 : -pUnit->fortifyModifier();
	int iNext = 0;
	for(size_t i = 0; i < kField.aEnemyCities.size(); i++)
	{
		const CvCity* pCity = kField.aEnemyCities[i];
		if(CityShootsAt(pCity, pPlot) && std::find(kField.aEnemyFalling.begin(), kField.aEnemyFalling.end(), pCity->plot()) == kField.aEnemyFalling.end())
			iNext = std::max(iNext, CityHit(pCity, pUnit, pPlot, iFortify, 0));
	}
	if(iNext == 0 || iIncoming + iNext < iHP || CanLeaveCityFire(kField, pUnit, pPlot))
		return 0;
	const int iValue = UnitValue(pUnit);
	return (iValue * (iHP - iIncoming) / pUnit->GetMaxHitPoints() + iValue * KILL_BONUS_PERCENT / 100) * kField.iRisk / 100;
}

bool RingRisk(const CvPlayer& kPlayer, const Battlefield& kField, const CvUnit* pUnit)
{
	if(!kField.bRingRisk || kField.iRisk != 30)
		return false;
	const CvPlot* pGoal = HumanizedWar::CampaignGoal(kPlayer, pUnit);
	if(pGoal == NULL || pGoal->getPlotCity() == NULL || !HumanizedWar::IsCampaignTarget(kPlayer, pGoal))
		return false;
	if(Distance(pUnit->plot(), pGoal) > ZoneOf(kField, pGoal->getPlotCity(), pUnit->getTeam()) + 3)
		return false;
	int iMelee = 0;
	for(size_t i = 0; i < kField.aOurs.size() && iMelee < 2; i++)
	{
		const CvUnit* pOur = kField.aOurs[i];
		if(!pOur->isDelayedDeath() && !pOur->IsCanAttackRanged() && !pOur->isNoCapture() && pOur->getDomainType() == DOMAIN_LAND && Distance(pOur->plot(), pGoal) <= 4)
			iMelee++;
	}
	return iMelee >= 2;
}

bool Holds(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, bool bRing)
{
	if(!bRing)
		return Survives(kField, pUnit, pPlot);
	return DeathPercent(kField, pUnit, pPlot, pUnit->GetCurrHitPoints(), pPlot == pUnit->plot() ? 0 : -pUnit->fortifyModifier()) < RISK_LOG_PERCENT;
}

bool AnyHolds(const Battlefield& kField, const CvUnit* pUnit, const std::vector<Spot>& aSpots, bool bRing)
{
	for(size_t i = 0; i < aSpots.size(); i++)
	{
		if(Holds(kField, pUnit, aSpots[i].pPlot, bRing))
			return true;
	}
	return false;
}

bool OpenSpot(const Battlefield& kField, const CvUnit* pUnit, const std::vector<Spot>& aSpots, bool bSurvivable, bool bRing)
{
	for(size_t i = 0; i < aSpots.size(); i++)
	{
		if(!ClosedZone(kField, aSpots[i].pPlot) && (!bSurvivable || Holds(kField, pUnit, aSpots[i].pPlot, bRing)))
			return true;
	}
	return false;
}

void Zones(const CvPlayer& kPlayer, ReachCache& kCache, Battlefield& kField, bool bLog)
{
	kField.aZone.assign(kField.aEnemyCities.size(), 0);
	kField.aZoneOpen.assign(kField.aEnemyCities.size(), true);
	kField.aFallSoon.assign(kField.aEnemyCities.size(), true);
	for(size_t iC = 0; iC < kField.aEnemyCities.size(); iC++)
	{
		const CvCity* pCity = kField.aEnemyCities[iC];
		const int iZone = HumanizedWar::CityZone(pCity, kPlayer.getTeam());
		kField.aZone[iC] = iZone;
		int iInside = 0;
		int iCome = 0;
		for(size_t iU = 0; iU < kField.aOurs.size() && iInside + iCome < 2; iU++)
		{
			CvUnit* pUnit = kField.aOurs[iU];
			if(pUnit->isDelayedDeath() || pUnit->plot()->isCity())
				continue;
			const int iDistance = Distance(pUnit->plot(), pCity->plot());
			if(iDistance <= iZone)
			{
				iInside++;
				continue;
			}
			if(!Steerable(pUnit) || iDistance > iZone + std::max(1, pUnit->baseMoves()))
				continue;
			const std::vector<Spot>& aSpots = kCache.Get(pUnit);
			for(size_t iS = 0; iS < aSpots.size(); iS++)
			{
				if(!aSpots[iS].pPlot->isCity() && Distance(aSpots[iS].pPlot, pCity->plot()) <= iZone && Holds(kField, pUnit, aSpots[iS].pPlot, RingRisk(kPlayer, kField, pUnit)))
				{
					iCome++;
					break;
				}
			}
		}
		kField.aZoneOpen[iC] = iInside + iCome >= 2 && (kField.bAssault || !HumanizedWar::IsCampaignTarget(kPlayer, pCity->plot()));
		if(kField.bNoTradeSoft)
			kField.aFallSoon[iC] = HumanizedWar::FallTurns(kPlayer, pCity, iZone + 2) <= SOON_FALL_TURNS;
		if(bLog && !kField.aZoneOpen[iC] && iInside + iCome > 0)
			Log(kPlayer, "zone closed", CvString::format("%d:%d zone %d inside %d can enter %d", pCity->getX(), pCity->getY(), iZone, iInside, iCome), iZone);
	}
}

bool Pillageable(const CvPlayer& kPlayer, const CvUnit* pUnit, const Spot& kSpot)
{
	const CvPlot* pPlot = kSpot.pPlot;
	if(pUnit->getDamage() < 25 || pUnit->getDomainType() != DOMAIN_LAND || pPlot->getImprovementType() == NO_IMPROVEMENT || pPlot->IsImprovementPillaged() || !pPlot->isOwned() || !GET_TEAM(kPlayer.getTeam()).isAtWar(pPlot->getTeam()) || !pUnit->canPillage(pPlot))
		return false;
	return pUnit->hasFreePillageMove() || kSpot.iMoves >= GC.getMOVE_DENOMINATOR();
}

bool MinorThreatens(const CvPlayer& kPlayer, const Battlefield& kField, const CvPlot* pPlot)
{
	for(size_t i = 0; i < kField.aEnemyCities.size(); i++)
	{
		const CvCity* pCity = kField.aEnemyCities[i];
		if(GET_PLAYER(pCity->getOwner()).isMinorCiv() && !HumanizedWar::IsCampaignTarget(kPlayer, pCity->plot()) && CityShootsAt(pCity, pPlot))
			return true;
	}
	return false;
}

bool MinorLuxury(const CvPlayer& kPlayer, const CvPlot* pPlot)
{
	const PlayerTypes eOwner = pPlot->getOwner();
	if(eOwner == NO_PLAYER || !GET_PLAYER(eOwner).isMinorCiv() || !IsEnemy(kPlayer, eOwner))
		return false;
	const ResourceTypes eResource = pPlot->getResourceType(kPlayer.getTeam());
	if(eResource == NO_RESOURCE || GC.getResourceInfo(eResource)->getResourceUsage() != RESOURCEUSAGE_LUXURY || pPlot->getImprovementType() == NO_IMPROVEMENT || pPlot->IsImprovementPillaged())
		return false;
	const PlayerTypes eAlly = GET_PLAYER(eOwner).GetMinorCivAI()->GetAlly();
	return eAlly != NO_PLAYER && IsEnemy(kPlayer, eAlly) && GET_PLAYER(eOwner).getNumResourceTotal(eResource, false) <= 1;
}

int RetreatTie(const CvPlayer& kPlayer, const Battlefield& kField, const CvUnit* pUnit, const Spot& kSpot)
{
	int iTie = kSpot.pPlot->getOwner() == kPlayer.GetID() ? 1 : 0;
	if(kField.bPillage && Pillageable(kPlayer, pUnit, kSpot))
		iTie += PILLAGE_TIE;
	if(kField.bFormation)
	{
		int iNear = 0;
		for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
		{
			const CvPlot* pAdj = plotDirection(kSpot.pPlot->getX(), kSpot.pPlot->getY(), (DirectionTypes)iDir);
			if(pAdj && HasOwnCombatUnit(pAdj, kPlayer.GetID(), pUnit))
				iNear++;
		}
		iTie += (HumanizedWar::CampaignGoal(kPlayer, pUnit) != NULL ? -iNear : iNear) * FORMATION_TIE;
	}
	return iTie;
}

char SpotBlock(const CvUnit* pUnit, const CvPlot* pPlot, const std::vector<Spot>& aSpots)
{
	for(size_t i = 1; i < aSpots.size(); i++)
	{
		if(aSpots[i].pPlot == pPlot)
			return 'r';
	}
	const PlayerTypes eOwner = pUnit->getOwner();
	if(pPlot->isImpassable())
		return 'i';
	if(pPlot->isWater())
		return 'w';
	if(pPlot->isCity())
		return pPlot->getOwner() == eOwner ? 'o' : 'c';
	if(pPlot->isVisibleEnemyUnit(eOwner))
		return 'e';
	if(HasOwnCombatUnit(pPlot, eOwner, pUnit))
		return 's';
	return 'p';
}

void LogRetreatOptions(const CvPlayer& kPlayer, const Battlefield& kField, const CvUnit* pUnit, const std::vector<Spot>& aSpots)
{
	FILogFile* pLog = GC.getLogging() && GC.getAILogging() ? LOGFILEMGR.GetLog("HumanizedForecastLog.csv", FILogFile::kDontTimeStamp) : NULL;
	if(!pLog)
		return;
	const int iRadius = std::max(1, std::min(4, pUnit->getMoves() / GC.getMOVE_DENOMINATOR()));
	CvString strSpots;
	for(int iDY = -iRadius; iDY <= iRadius; iDY++)
	{
		for(int iDX = -iRadius; iDX <= iRadius; iDX++)
		{
			const CvPlot* pPlot = plotXYWithRangeCheck(pUnit->getX(), pUnit->getY(), iDX, iDY, iRadius);
			if(pPlot == NULL || pPlot == pUnit->plot())
				continue;
			bool bCityRange = false;
			for(size_t i = 0; i < kField.aEnemyCities.size() && !bCityRange; i++)
				bCityRange = CityShootsAt(kField.aEnemyCities[i], pPlot);
			const char cBlock = SpotBlock(pUnit, pPlot, aSpots);
			const int iWorst = cBlock == 'r' ? WorstIncoming(kField, pUnit, pPlot, -pUnit->fortifyModifier()) : -1;
			strSpots += CvString::format(" %d:%d:%c:%d:%d", pPlot->getX(), pPlot->getY(), cBlock, iWorst, bCityRange ? 1 : 0);
		}
	}
	CvString strLog;
	strLog.Format("%03d, %d, options, %d, %s, %d, %d, hp %d, moves %d, here %d,%s", GC.getGame().getGameTurn(), (int)kPlayer.GetID(), pUnit->GetID(), pUnit->getUnitInfo().GetType(), pUnit->getX(), pUnit->getY(), pUnit->GetCurrHitPoints(), pUnit->getMoves(), WorstIncoming(kField, pUnit, pUnit->plot(), 0), strSpots.c_str());
	pLog->Msg(strLog);
}

void Retreat(CvPlayerAI& kPlayer, ReachCache& kCache, CvUnit* pUnit, const std::vector<Spot>& aSpots, const Battlefield& kField)
{
	const int iHP = pUnit->GetCurrHitPoints();
	const int iHere = Threat(kField, pUnit, pUnit->plot(), iHP, NULL);
	const bool bLeave = IsFalling(kField, pUnit->plot());
	const Spot* pBest = NULL;
	int iBestThreat = bLeave ? MAX_INT : iHere;
	int iBestTie = 0;
	bool bBestLives = !bLeave && Survives(kField, pUnit, pUnit->plot());
	bool bBestFree = !bLeave && (!kField.bAvoidMinor || !MinorThreatens(kPlayer, kField, pUnit->plot()));
	for(size_t i = 1; i < aSpots.size() && (iHere > 0 || bLeave); i++)
	{
		if(IsFalling(kField, aSpots[i].pPlot))
			continue;
		const int iThreat = Threat(kField, pUnit, aSpots[i].pPlot, iHP, NULL);
		const bool bLives = Survives(kField, pUnit, aSpots[i].pPlot);
		const bool bFree = !kField.bAvoidMinor || !MinorThreatens(kPlayer, kField, aSpots[i].pPlot);
		const int iTie = RetreatTie(kPlayer, kField, pUnit, aSpots[i]);
		if(bLives != bBestLives ? bLives : (bFree != bBestFree ? bFree : (iThreat < iBestThreat || (iThreat == iBestThreat && pBest && iTie > iBestTie))))
		{
			iBestThreat = iThreat;
			bBestLives = bLives;
			bBestFree = bFree;
			iBestTie = iTie;
			pBest = &aSpots[i];
		}
	}
	LogRisk(kPlayer, kField, pUnit, pBest ? pBest->pPlot : pUnit->plot(), "retreat");
	if(!bBestLives)
		LogRetreatOptions(kPlayer, kField, pUnit, aSpots);
	if(pBest)
	{
		MoveTo(kPlayer, kCache, pUnit, pBest->pPlot, "retreat", iHere - iBestThreat);
		if(kField.bPillage && !pUnit->isDelayedDeath() && pUnit->plot() == pBest->pPlot && Pillageable(kPlayer, pUnit, *pBest))
		{
			Log(kPlayer, "pillage", CvString::format("%s %d at %d:%d hp %d after retreat", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pUnit->getX(), pUnit->getY(), pUnit->GetCurrHitPoints()), pUnit->getDamage());
			pUnit->PushMission(CvTypes::getMISSION_PILLAGE());
		}
	}
	if(!pUnit->isDelayedDeath())
		Finish(pUnit);
}

int TerrainValue(const CvUnit* pUnit, const CvPlot* pPlot)
{
	return pPlot->defenseModifier(pUnit->getTeam(), false) * TERRAIN_PERCENT / 100;
}

bool Healing(const Battlefield& kField, const CvUnit* pUnit)
{
	return pUnit->GetCurrHitPoints() * 100 < pUnit->GetMaxHitPoints() * HEAL_PERCENT && !IsFalling(kField, pUnit->plot()) && Exposure(kField, pUnit, pUnit->plot(), pUnit->GetCurrHitPoints(), NULL) == 0;
}

bool HealingMayGo(const CvPlayer& kPlayer, const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pTo)
{
	if(pTo == pUnit->plot())
		return true;
	if(kField.bHealFirst)
		return false;
	const CvPlot* pGoal = HumanizedWar::CampaignGoal(kPlayer, pUnit);
	if(pGoal == NULL || !kField.bAssault || !HumanizedWar::IsCampaignTarget(kPlayer, pGoal) || pGoal->getPlotCity() == NULL || Distance(pTo, pGoal) != 1)
		return false;
	return DeathPercent(kField, pUnit, pTo, pUnit->GetCurrHitPoints(), -pUnit->fortifyModifier()) == 0;
}

int MeleeSpotScore(const CvPlayer& kPlayer, const CvUnit* pUnit, const CvPlot* pPlot, const Battlefield& kField, const CvPlot* pStep)
{
	return -Exposure(kField, pUnit, pPlot, pUnit->GetCurrHitPoints(), NULL) - ApproachCost(kPlayer, pUnit, pPlot, kField, pStep) + SCREEN_VALUE * RangedNear(kPlayer, pPlot) + TerrainValue(pUnit, pPlot);
}

void LogLowCity(const CvPlayer& kPlayer, const CvUnit* pUnit, const std::vector<Spot>& aSpots, const Battlefield& kField, const CvPlot* pStep, const Spot* pBest, int iBestScore)
{
	const CvPlot* pGoal = HumanizedWar::CampaignGoal(kPlayer, pUnit);
	const CvCity* pCity = pGoal ? pGoal->getPlotCity() : NULL;
	if(pCity == NULL || !kField.bAssault || !HumanizedWar::IsCampaignTarget(kPlayer, pGoal) || pCity->getDamage() * 2 < pCity->GetMaxHitPoints())
		return;
	int iFree = 0;
	int iOwn = 0;
	int iEnemy = 0;
	int iClosed = 0;
	for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
	{
		const CvPlot* pAdj = plotDirection(pGoal->getX(), pGoal->getY(), (DirectionTypes)iDir);
		if(pAdj == NULL || pAdj->isImpassable() || pAdj->isWater())
			iClosed++;
		else if(HasOwnCombatUnit(pAdj, kPlayer.GetID(), pUnit))
			iOwn++;
		else if(pAdj->isVisibleEnemyUnit(kPlayer.GetID()))
			iEnemy++;
		else
			iFree++;
	}
	int iReach = 0;
	int iReachMoves = 0;
	int iAdjScore = 0;
	int iAdjExposure = 0;
	for(size_t i = 0; i < aSpots.size(); i++)
	{
		if(Distance(aSpots[i].pPlot, pGoal) != 1)
			continue;
		if(aSpots[i].iMoves > 0)
			iReachMoves++;
		const int iScore = MeleeSpotScore(kPlayer, pUnit, aSpots[i].pPlot, kField, pStep);
		if(iReach++ == 0 || iScore > iAdjScore)
		{
			iAdjScore = iScore;
			iAdjExposure = Exposure(kField, pUnit, aSpots[i].pPlot, pUnit->GetCurrHitPoints(), NULL);
		}
	}
	Log(kPlayer, "melee at low city", CvString::format("%s %d hp %d moves %d attacks %d dist %d city hp %d, adjacent free %d own %d enemy %d closed %d, reach %d with moves %d, best adjacent score %d exposure %d, here exposure %d, chosen dist %d", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pUnit->GetCurrHitPoints(), pUnit->getMoves(), pUnit->isOutOfAttacks() ? 0 : 1, Distance(pUnit->plot(), pGoal), pCity->GetMaxHitPoints() - pCity->getDamage(), iFree, iOwn, iEnemy, iClosed, iReach, iReachMoves, iAdjScore, iAdjExposure, Exposure(kField, pUnit, pUnit->plot(), pUnit->GetCurrHitPoints(), NULL), pBest ? Distance(pBest->pPlot, pGoal) : -1), iBestScore);
}

int MeleeCityHit(const CvUnit* pUnit, const CvCity* pCity)
{
	return pUnit->getCombatDamage(pUnit->GetMaxAttackStrength(pUnit->plot(), pCity->plot(), NULL), pCity->getStrengthValue(), pUnit->getDamage(), false, false, true);
}

int ReservedZone(const CvPlayer& kPlayer, const Battlefield& kField, const CvUnit* pUnit)
{
	if(!kField.bReserveWall || !kField.bAssault || pUnit->IsCanAttackRanged() || pUnit->IsCityAttackOnly())
		return -1;
	const CvPlot* pGoal = HumanizedWar::CampaignGoal(kPlayer, pUnit);
	const CvCity* pCity = pGoal ? pGoal->getPlotCity() : NULL;
	if(pCity == NULL || !HumanizedWar::IsCampaignTarget(kPlayer, pGoal))
		return -1;
	int iBest = 0;
	for(size_t i = 0; i < kField.aOurs.size(); i++)
	{
		const CvUnit* pOther = kField.aOurs[i];
		if(pOther != pUnit && !pOther->isDelayedDeath() && !pOther->IsCanAttackRanged() && pOther->getDomainType() == DOMAIN_LAND && Distance(pOther->plot(), pGoal) <= 3)
			iBest = std::max(iBest, MeleeCityHit(pOther, pCity));
	}
	return iBest > 0 && MeleeCityHit(pUnit, pCity) * 2 < iBest ? ZoneOf(kField, pCity, pUnit->getTeam()) : -1;
}

void PlaceMelee(CvPlayerAI& kPlayer, ReachCache& kCache, CvUnit* pUnit, const std::vector<Spot>& aSpots, const Battlefield& kField)
{
	const CvPlot* pStep = CampaignStep(kPlayer, pUnit);
	const bool bHealing = Healing(kField, pUnit);
	const bool bRing = RingRisk(kPlayer, kField, pUnit);
	const bool bSurvivable = AnyHolds(kField, pUnit, aSpots, bRing);
	const bool bOpen = !bHealing && OpenSpot(kField, pUnit, aSpots, bSurvivable, bRing);
	const bool bAway = IsFalling(kField, pUnit->plot()) && aSpots.size() > 1;
	const int iReserve = ReservedZone(kPlayer, kField, pUnit);
	const CvPlot* pReserveGoal = iReserve >= 0 ? HumanizedWar::CampaignGoal(kPlayer, pUnit) : NULL;
	bool bOutside = false;
	for(size_t i = 0; i < aSpots.size() && pReserveGoal && !bOutside; i++)
		bOutside = Distance(aSpots[i].pPlot, pReserveGoal) > iReserve;
	const Spot* pBest = NULL;
	int iBestScore = MIN_INT;
	const Spot* pFree = NULL;
	int iFreeScore = MIN_INT;
	for(size_t i = 0; i < aSpots.size(); i++)
	{
		const Spot& kSpot = aSpots[i];
		if(bHealing && !HealingMayGo(kPlayer, kField, pUnit, kSpot.pPlot))
			continue;
		if(bSurvivable && !Holds(kField, pUnit, kSpot.pPlot, bRing))
			continue;
		if(bOpen && ClosedZone(kField, kSpot.pPlot))
			continue;
		if(bAway && IsFalling(kField, kSpot.pPlot))
			continue;
		if(bOutside && Distance(kSpot.pPlot, pReserveGoal) <= iReserve)
			continue;
		const int iScore = MeleeSpotScore(kPlayer, pUnit, kSpot.pPlot, kField, pStep) - (kField.bCsLand && HumanizedExplore::Trespass(kPlayer, kSpot.pPlot) ? CS_LAND_COST : 0) - TrapCost(kField, pUnit, kSpot.pPlot);
		if(iScore > iBestScore)
		{
			iBestScore = iScore;
			pBest = &kSpot;
		}
		if(kField.bAvoidMinor && iScore > iFreeScore && !MinorThreatens(kPlayer, kField, kSpot.pPlot))
		{
			iFreeScore = iScore;
			pFree = &kSpot;
		}
	}
	if(pFree && pBest != pFree && MinorThreatens(kPlayer, kField, pBest->pPlot))
	{
		Log(kPlayer, "avoid minor", CvString::format("%s %d %d:%d instead of %d:%d", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pFree->pPlot->getX(), pFree->pPlot->getY(), pBest->pPlot->getX(), pBest->pPlot->getY()), iBestScore - iFreeScore);
		pBest = pFree;
		iBestScore = iFreeScore;
	}
	LogLowCity(kPlayer, pUnit, aSpots, kField, pStep, pBest, iBestScore);
	LogRisk(kPlayer, kField, pUnit, pBest ? pBest->pPlot : pUnit->plot(), "place melee");
	if(pBest)
		MoveTo(kPlayer, kCache, pUnit, pBest->pPlot, "place melee", iBestScore);
	if(!pUnit->isDelayedDeath())
		Finish(pUnit);
}

bool WallHeld(const CvPlayer& kPlayer, const CvPlot* pCity, const CvUnit* pExcept)
{
	for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
	{
		const CvPlot* pWall = plotDirection(pCity->getX(), pCity->getY(), (DirectionTypes)iDir);
		if(pWall && HasOwnCombatUnit(pWall, kPlayer.GetID(), pExcept))
			return true;
	}
	return false;
}

bool MeleeBehind(const CvPlayer& kPlayer, const CvPlot* pWall, const CvUnit* pExcept)
{
	int iLoop = 0;
	for(const CvUnit* pMelee = kPlayer.firstUnit(&iLoop); pMelee != NULL; pMelee = kPlayer.nextUnit(&iLoop))
	{
		if(pMelee != pExcept && !pMelee->isDelayedDeath() && pMelee->IsCombatUnit() && !pMelee->IsCanAttackRanged() && !pMelee->isNoCapture() && pMelee->getDomainType() == DOMAIN_LAND && Distance(pMelee->plot(), pWall) <= 2 && Distance(pMelee->plot(), pWall) >= 1)
			return true;
	}
	return false;
}

void PlaceRanged(CvPlayerAI& kPlayer, ReachCache& kCache, CvUnit* pUnit, const std::vector<Spot>& aSpots, const Battlefield& kField)
{
	const bool bSiege = pUnit->isMustSetUpToRangedAttack();
	const int iDenominator = GC.getMOVE_DENOMINATOR();
	const CvPlot* pGoal = HumanizedWar::CampaignGoal(kPlayer, pUnit);
	const bool bAssault = pGoal && kField.bAssault && HumanizedWar::IsCampaignTarget(kPlayer, pGoal);
	const bool bRoom = bAssault && StrikesFromRange(pUnit, aSpots, pGoal, false);
	const bool bHoldWall = kField.bHoldWall && bAssault && pGoal->getPlotCity() && !WallHeld(kPlayer, pGoal, pUnit);
	const CvPlot* pStep = CampaignStep(kPlayer, pUnit);
	const bool bHealing = Healing(kField, pUnit);
	const bool bRing = RingRisk(kPlayer, kField, pUnit);
	const bool bSurvivable = AnyHolds(kField, pUnit, aSpots, bRing);
	const bool bOpen = !bHealing && OpenSpot(kField, pUnit, aSpots, bSurvivable, bRing);
	const bool bAway = IsFalling(kField, pUnit->plot()) && aSpots.size() > 1;
	const Spot* pBest = NULL;
	int iBestScore = MIN_INT;
	const Spot* pFree = NULL;
	int iFreeScore = MIN_INT;
	for(size_t i = 0; i < aSpots.size(); i++)
	{
		const Spot& kSpot = aSpots[i];
		if(bHealing && !HealingMayGo(kPlayer, kField, pUnit, kSpot.pPlot))
			continue;
		if(bSurvivable && !Holds(kField, pUnit, kSpot.pPlot, bRing))
			continue;
		if(bOpen && ClosedZone(kField, kSpot.pPlot))
			continue;
		if(bAway && IsFalling(kField, kSpot.pPlot))
			continue;
		int iScore = -Exposure(kField, pUnit, kSpot.pPlot, pUnit->GetCurrHitPoints(), NULL) - TrapCost(kField, pUnit, kSpot.pPlot) + TerrainValue(pUnit, kSpot.pPlot);
		const bool bFloor = kField.bHoldWall && bAssault && kSpot.pPlot == pUnit->plot() && Distance(kSpot.pPlot, pGoal) == 1 && pGoal->getPlotCity() && pGoal->getPlotCity()->GetMaxHitPoints() - pGoal->getPlotCity()->getDamage() <= 1;
		const bool bHold = bFloor || (bHoldWall && Distance(kSpot.pPlot, pGoal) == 1 && MeleeBehind(kPlayer, kSpot.pPlot, pUnit));
		if(bHold)
			iScore += HOLD_WALL_VALUE;
		if(bAssault ? CanStrikeFrom(pUnit, kSpot.pPlot, pGoal) && !(bRoom && !bHold && Distance(kSpot.pPlot, pGoal) < 2) : InRangeOfTarget(pUnit, kSpot.pPlot, kField))
			iScore += (bAssault ? ASSAULT_VALUE : 0) + ((bSiege && kSpot.iMoves >= iDenominator) ? SIEGE_READY_VALUE : IN_RANGE_VALUE);
		else
			iScore -= ApproachCost(kPlayer, pUnit, kSpot.pPlot, kField, pStep);
		if(kField.bCsLand && HumanizedExplore::Trespass(kPlayer, kSpot.pPlot))
			iScore -= CS_LAND_COST;
		if(iScore > iBestScore)
		{
			iBestScore = iScore;
			pBest = &kSpot;
		}
		if(kField.bAvoidMinor && iScore > iFreeScore && !MinorThreatens(kPlayer, kField, kSpot.pPlot))
		{
			iFreeScore = iScore;
			pFree = &kSpot;
		}
	}
	if(pFree && pBest != pFree && MinorThreatens(kPlayer, kField, pBest->pPlot))
	{
		Log(kPlayer, "avoid minor", CvString::format("%s %d %d:%d instead of %d:%d", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pFree->pPlot->getX(), pFree->pPlot->getY(), pBest->pPlot->getX(), pBest->pPlot->getY()), iBestScore - iFreeScore);
		pBest = pFree;
		iBestScore = iFreeScore;
	}
	LogRisk(kPlayer, kField, pUnit, pBest ? pBest->pPlot : pUnit->plot(), "place ranged");
	if(pBest)
		MoveTo(kPlayer, kCache, pUnit, pBest->pPlot, "place ranged", iBestScore);
	if(pUnit->isDelayedDeath())
		return;
	if(bSiege && !pUnit->isSetUpForRangedAttack() && pUnit->getMoves() >= iDenominator && InRangeOfTarget(pUnit, pUnit->plot(), kField))
		pUnit->PushMission(CvTypes::getMISSION_SET_UP_FOR_RANGED_ATTACK());
	Finish(pUnit);
}

int ChainCost(const CvPlot* pPlot, TeamTypes eTeam)
{
	int iHidden = 0;
	for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
	{
		const CvPlot* pAdj = plotDirection(pPlot->getX(), pPlot->getY(), (DirectionTypes)iDir);
		if(pAdj && !pAdj->isWater() && !pAdj->isImpassable() && !pAdj->isVisible(eTeam))
			iHidden++;
	}
	return CHAIN_HIDDEN_COST * iHidden + (pPlot->isVisible(eTeam) ? 0 : CHAIN_FOG_COST);
}

const CvPlot* FrontPlot(const CvPlayer& kPlayer)
{
	const HumanizedPlanMode eMode = HumanizedPlan::Mode(kPlayer);
	if(eMode == PLAN_MODE_CONSOLIDATE)
	{
		const int iCaptured = const_cast<CvPlayer&>(kPlayer).GetHumanizedPlan().m_iCapturedPlot;
		return iCaptured >= 0 ? GC.getMap().plotByIndex(iCaptured) : NULL;
	}
	const CvPlot* pTarget = eMode == PLAN_MODE_PREPARE ? HumanizedPlan::Target(kPlayer) : NULL;
	if(pTarget == NULL)
		return NULL;
	const CvPlot* pBest = NULL;
	int iBest = MAX_INT;
	int iLoop = 0;
	for(const CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		const int iDistance = Distance(pCity->plot(), pTarget);
		if(pCity->getArea() == pTarget->getArea() && iDistance < iBest)
		{
			iBest = iDistance;
			pBest = pCity->plot();
		}
	}
	return pBest;
}

int FogAround(const CvPlot* pPlot, TeamTypes eTeam)
{
	int iCount = 0;
	for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
	{
		const CvPlot* pAdj = plotDirection(pPlot->getX(), pPlot->getY(), (DirectionTypes)iDir);
		if(pAdj && !pAdj->isWater() && !pAdj->isImpassable() && !pAdj->isVisible(eTeam))
			iCount++;
	}
	return iCount;
}

void RallySpot(CvPlayerAI& kPlayer, ReachCache& kCache, CvUnit* pUnit, const CvPlot* pGoal)
{
	if(pUnit->getDomainType() != DOMAIN_LAND || !pUnit->canMove())
		return;
	const TeamTypes eTeam = kPlayer.getTeam();
	const std::vector<Spot>& aSpots = kCache.Get(pUnit);
	const CvPlot* pBest = pUnit->plot();
	int iBestFog = FogAround(pBest, eTeam);
	int iBestDefense = pBest->defenseModifier(eTeam, false);
	const int iHere = iBestFog;
	for(size_t i = 1; i < aSpots.size() && iHere > 0; i++)
	{
		const CvPlot* pPlot = aSpots[i].pPlot;
		if(pPlot->isCity() || Distance(pPlot, pGoal) > MARCH_STOP)
			continue;
		const int iFog = FogAround(pPlot, eTeam);
		const int iDefense = pPlot->defenseModifier(eTeam, false);
		if(iFog < iBestFog || (iFog == iBestFog && iDefense > iBestDefense))
		{
			pBest = pPlot;
			iBestFog = iFog;
			iBestDefense = iDefense;
		}
	}
	if(pBest != pUnit->plot())
		MoveTo(kPlayer, kCache, pUnit, pBest, "rally spot", iHere - iBestFog);
}

void LeaveMinorSpot(CvPlayerAI& kPlayer, ReachCache& kCache, CvUnit* pUnit, const CvPlot* pGoal)
{
	if(pUnit->getDomainType() != DOMAIN_LAND || !pUnit->canMove() || !HumanizedExplore::Trespass(kPlayer, pUnit->plot()))
		return;
	const std::vector<Spot>& aSpots = kCache.Get(pUnit);
	const CvPlot* pBest = NULL;
	int iBest = MAX_INT;
	for(size_t i = 1; i < aSpots.size(); i++)
	{
		const CvPlot* pPlot = aSpots[i].pPlot;
		if(pPlot->isCity() || HumanizedExplore::Trespass(kPlayer, pPlot))
			continue;
		const int iDistance = Distance(pPlot, pGoal);
		if(iDistance < iBest)
		{
			iBest = iDistance;
			pBest = pPlot;
		}
	}
	if(pBest)
		MoveTo(kPlayer, kCache, pUnit, pBest, "leave minor", iBest);
}

void March(CvPlayerAI& kPlayer, ReachCache& kCache)
{
	const bool bChain = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_CHAIN", kPlayer.GetID());
	const bool bRallySafe = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_RALLY_SAFE", kPlayer.GetID());
	const bool bLeave = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_CS_LEAVE", kPlayer.GetID());
	const CvPlot* pFront = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_REGROUP_PULL", kPlayer.GetID()) ? FrontPlot(kPlayer) : NULL;
	const TeamTypes eTeam = kPlayer.getTeam();
	std::vector<Spot> aSpots;
	int iLoop = 0;
	for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(!Steerable(pUnit))
			continue;
		const CvPlot* pGoal = HumanizedWar::CampaignGoal(kPlayer, pUnit);
		const bool bPull = pGoal == NULL && pFront && pUnit->getDomainType() == DOMAIN_LAND && pUnit->getArea() == pFront->getArea() && HumanizedWar::FreeArmyUnit(kPlayer, pUnit);
		if(bPull)
			pGoal = pFront;
		if(pGoal == NULL)
			continue;
		if(SoleDefender(pUnit) || Distance(pUnit->plot(), pGoal) <= MARCH_STOP)
		{
			if(bRallySafe && !SoleDefender(pUnit) && !HumanizedWar::IsCampaignTarget(kPlayer, pGoal))
				RallySpot(kPlayer, kCache, pUnit, pGoal);
			if(bLeave && !SoleDefender(pUnit) && !pUnit->isDelayedDeath())
				LeaveMinorSpot(kPlayer, kCache, pUnit, pGoal);
			if(!pUnit->isDelayedDeath())
				Finish(pUnit);
			continue;
		}
		const CvPlot* pStep = NULL;
		StepTowards(kPlayer, pUnit, pGoal, &pStep);
		aSpots = kCache.Get(pUnit);
		const Spot* pBest = NULL;
		int iBest = (pStep ? Distance(pUnit->plot(), pStep) * 10 + Distance(pUnit->plot(), pGoal) : Distance(pUnit->plot(), pGoal) * 10) + (bChain ? ChainCost(pUnit->plot(), eTeam) : 0);
		if(bLeave && pUnit->getDomainType() == DOMAIN_LAND && HumanizedExplore::Trespass(kPlayer, pUnit->plot()))
			iBest = MAX_INT;
		for(size_t i = 1; i < aSpots.size(); i++)
		{
			if(aSpots[i].pPlot->isCity() && aSpots[i].pPlot != pGoal && aSpots[i].pPlot->getOwner() != kPlayer.GetID())
				continue;
			if(bLeave && pUnit->getDomainType() == DOMAIN_LAND && HumanizedExplore::Trespass(kPlayer, aSpots[i].pPlot))
				continue;
			const int iScore = (pStep ? Distance(aSpots[i].pPlot, pStep) * 10 + Distance(aSpots[i].pPlot, pGoal) : Distance(aSpots[i].pPlot, pGoal) * 10) + (bChain ? ChainCost(aSpots[i].pPlot, eTeam) : 0);
			if(iScore < iBest && Distance(aSpots[i].pPlot, pGoal) >= (HumanizedWar::IsCampaignTarget(kPlayer, pGoal) ? MARCH_STOP : 0))
			{
				iBest = iScore;
				pBest = &aSpots[i];
			}
		}
		if(pBest)
			MoveTo(kPlayer, kCache, pUnit, pBest->pPlot, bPull ? "front pull" : "march", Distance(pBest->pPlot, pGoal));
		else
			Log(kPlayer, "march stay", CvString::format("%s %d at %d:%d goal %d:%d step %d:%d spots %d", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pUnit->getX(), pUnit->getY(), pGoal->getX(), pGoal->getY(), pStep ? pStep->getX() : -1, pStep ? pStep->getY() : -1, (int)aSpots.size()), Distance(pUnit->plot(), pGoal));
		if(!pUnit->isDelayedDeath())
			Finish(pUnit);
	}
}

void CampHunt(CvPlayerAI& kPlayer, ReachCache& kCache)
{
	const ImprovementTypes eCamp = (ImprovementTypes)GC.getBARBARIAN_CAMP_IMPROVEMENT();
	if(eCamp == NO_IMPROVEMENT || kPlayer.getNumCities() == 0)
		return;
	const TeamTypes eTeam = kPlayer.getTeam();
	for(int iPlot = 0; iPlot < GC.getMap().numPlots(); iPlot++)
	{
		CvPlot* pCamp = GC.getMap().plotByIndexUnchecked(iPlot);
		if(pCamp->getRevealedImprovementType(eTeam) != eCamp)
			continue;
		int iCityDistance = MAX_INT;
		int iCityLoop = 0;
		for(const CvCity* pCity = kPlayer.firstCity(&iCityLoop); pCity != NULL; pCity = kPlayer.nextCity(&iCityLoop))
			iCityDistance = std::min(iCityDistance, Distance(pCity->plot(), pCamp));
		if(iCityDistance > CAMP_HUNT_RANGE)
			continue;
		for(int iHunter = 0; iHunter < CAMP_HUNTERS; iHunter++)
		{
			CvUnit* pBest = NULL;
			const CvPlot* pBestStep = NULL;
			int iBestTurns = CAMP_HUNT_TURNS + 1;
			int iLoop = 0;
			for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
			{
				if(!Steerable(pUnit) || pUnit->getDomainType() != DOMAIN_LAND || pUnit->IsCanAttackRanged() || !pUnit->IsCanAttack() || SoleDefender(pUnit))
					continue;
				if(pUnit->GetCurrHitPoints() * 100 < pUnit->GetMaxHitPoints() * CAMP_HUNT_HP_PERCENT)
					continue;
				if(HumanizedWar::CampaignGoal(kPlayer, pUnit) != NULL || Distance(pUnit->plot(), pCamp) > CAMP_HUNT_UNIT_RANGE || pUnit->getArea() != pCamp->getArea())
					continue;
				const CvPlot* pStep = NULL;
				const int iTurns = HumanizedWar::PathTurns(pUnit, pCamp, &pStep);
				if(iTurns < iBestTurns && pStep && pStep != pUnit->plot())
				{
					iBestTurns = iTurns;
					pBest = pUnit;
					pBestStep = pStep;
				}
			}
			if(pBest == NULL)
				break;
			const std::vector<Spot>& aSpots = kCache.Get(pBest);
			const Spot* pSpot = NULL;
			int iSpotScore = Distance(pBest->plot(), pBestStep) * 10 + Distance(pBest->plot(), pCamp);
			for(size_t i = 1; i < aSpots.size(); i++)
			{
				if(aSpots[i].pPlot == pCamp || aSpots[i].pPlot->isCity())
					continue;
				const int iScore = Distance(aSpots[i].pPlot, pBestStep) * 10 + Distance(aSpots[i].pPlot, pCamp);
				if(iScore < iSpotScore)
				{
					iSpotScore = iScore;
					pSpot = &aSpots[i];
				}
			}
			if(pSpot)
				MoveTo(kPlayer, kCache, pBest, pSpot->pPlot, "camp hunt", iBestTurns);
			if(!pBest->isDelayedDeath())
				Finish(pBest);
		}
	}
}

CvString JsonText(const char* szText)
{
	CvString strOut;
	for(const char* pc = szText; pc && *pc; pc++)
	{
		if(*pc == '"' || *pc == '\\')
			strOut += '\\';
		strOut += *pc;
	}
	return strOut;
}

int ColorByte(float fValue)
{
	return std::max(0, std::min(255, (int)(fValue * 255.0f + 0.5f)));
}

CvString PlayerJson(PlayerTypes ePlayer)
{
	const CvPlayer& kOwner = GET_PLAYER(ePlayer);
	CvPlayerColorInfo* pkColors = GC.GetPlayerColorInfo(kOwner.getPlayerColor());
	CvColorInfo* pkPrimary = pkColors ? GC.GetColorInfo((ColorTypes)pkColors->GetColorTypePrimary()) : NULL;
	CvColorInfo* pkSecondary = pkColors ? GC.GetColorInfo((ColorTypes)pkColors->GetColorTypeSecondary()) : NULL;
	const CvColorA kA = pkPrimary ? pkPrimary->GetColor() : CvColorA();
	const CvColorA kB = pkSecondary ? pkSecondary->GetColor() : CvColorA();
	const CvCivilizationInfo* pkCiv = GC.getCivilizationInfo(kOwner.getCivilizationType());
	return CvString::format("{\"id\":%d,\"civ\":\"%s\",\"barbarian\":%d,\"minor\":%d,\"c1\":[%d,%d,%d],\"c2\":[%d,%d,%d]", (int)ePlayer, pkCiv ? pkCiv->GetType() : "", kOwner.isBarbarian() ? 1 : 0, kOwner.isMinorCiv() ? 1 : 0, ColorByte(kA.r), ColorByte(kA.g), ColorByte(kA.b), ColorByte(kB.r), ColorByte(kB.g), ColorByte(kB.b));
}

int WoundedMultiplier(const CvUnit* pUnit)
{
	int iMultiplier = GC.getWOUNDED_DAMAGE_MULTIPLIER() + GET_PLAYER(pUnit->getOwner()).GetWoundedUnitDamageMod();
#ifdef UNIT_FIGHT_WELL_DAMAGE
	if(pUnit->getUnitInfo().IsFightWellDamaged())
		iMultiplier = std::max(0, iMultiplier - GC.getWOUNDED_DAMAGE_MULTIPLIER());
#endif
	return iMultiplier;
}

int EdgeCode(const CvUnit* pUnit, const CvPlot* pFrom, const CvPlot* pTo)
{
	const bool bPort = pUnit->getDomainType() == DOMAIN_SEA && pTo->isCity() && pTo->getOwner() == pUnit->getOwner();
	const bool bWade = pUnit->getDomainType() == DOMAIN_LAND && pTo->isWater() && (pUnit->isEmbarked() || pUnit->canEmbarkOnto(*pFrom, *pTo, true));
	if(pTo->isImpassable() || (pTo->isWater() != (pUnit->getDomainType() == DOMAIN_SEA) && !bPort && !bWade))
		return -1;
	if(CvUnitMovement::ConsumesAllMoves(pUnit, pFrom, pTo))
		return 9999;
	const int iCost = CvUnitMovement::MovementCostNoZOC(pUnit, pFrom, pTo, pUnit->baseMoves(), pUnit->maxMoves(), 0);
	return iCost >= pUnit->maxMoves() * 4 ? 9999 : iCost;
}

int StrikeDamage(int iAttack, int iDefense, int iRatio)
{
	int iDamage = GC.getRANGE_ATTACK_SAME_STRENGTH_MIN_DAMAGE() * iRatio / GC.getMAX_HIT_POINTS();
	iDamage += (GC.getRANGE_ATTACK_SAME_STRENGTH_POSSIBLE_EXTRA_DAMAGE() - 1) * iRatio / GC.getMAX_HIT_POINTS() / 2;
	double fRatio = iDefense > 0 ? double(iAttack) / iDefense : double(iAttack);
	if(iDefense > iAttack)
		fRatio = double(iDefense) / iAttack;
	fRatio = (fRatio + 3) / 4;
	fRatio = pow(fRatio, 4.0);
	fRatio = (fRatio + 1) / 2;
	if(iDefense > iAttack)
		fRatio = 1 / fRatio;
	return int(iDamage * fRatio) / 100;
}

int GeneralBonus(const CvUnit* pUnit)
{
	if(pUnit->IsIgnoreGreatGeneralBenefit())
		return 0;
	const CvPlayer& kOwner = GET_PLAYER(pUnit->getOwner());
	return kOwner.GetGreatGeneralCombatBonus() + kOwner.GetPlayerTraits()->GetGreatGeneralExtraBonus();
}

int GeneralNow(const CvUnit* pUnit)
{
	if(!pUnit->IsNearGreatGeneral() || pUnit->IsIgnoreGreatGeneralBenefit())
		return 0;
	return GeneralBonus(pUnit) + (pUnit->IsStackedGreatGeneral() ? pUnit->GetGreatGeneralCombatModifier() : 0);
}

int RangedBase(const CvUnit* pUnit)
{
	return pUnit->isRangedSupportFire() ? pUnit->GetBaseCombatStrength() / 2 : pUnit->GetBaseRangedCombatStrength();
}

int RangedDefense(const CvUnit* pUnit, const CvPlot* pPlot, const CvUnit* pAttacker, PlayerTypes eAttacker, int iFortify, int iGeneral)
{
	if(pUnit->isEmbarked())
		return pUnit->GetEmbarkedUnitDefense();
	const int iRanged = pUnit->GetMaxRangedCombatStrength(pAttacker, NULL, false, false, eAttacker);
	if(!pUnit->isRangedSupportFire() && pUnit->getDomainType() != DOMAIN_SEA && iRanged > 0)
		return (iRanged + RangedBase(pUnit) * iGeneral) * GC.getRANGE_ATTACK_RANGED_DEFENDER_MOD() / 100;
	return pUnit->GetMaxDefenseStrength(pPlot, pAttacker, true, eAttacker) + pUnit->GetBaseCombatStrength() * (iFortify + iGeneral);
}

int CityHit(const CvCity* pCity, const CvUnit* pUnit, const CvPlot* pPlot, int iFortify, int iGeneral)
{
	if(!pUnit->IsCanDefend())
		return GC.getNONCOMBAT_UNIT_RANGED_DAMAGE();
	return std::max(GC.getMIN_CITY_STRIKE_DAMAGE(), StrikeDamage(pCity->getStrengthValue(true), RangedDefense(pUnit, pPlot, NULL, pCity->getOwner(), iFortify, iGeneral), GC.getMAX_HIT_POINTS()));
}

int EnemyHit(const CvUnit* pEnemy, const CvUnit* pUnit, const CvPlot* pPlot, int iFortify, int iGeneral)
{
	if(pEnemy->IsCanAttackRanged())
	{
		if(!pUnit->IsCanDefend())
			return GC.getNONCOMBAT_UNIT_RANGED_DAMAGE();
		const int iRatio = std::max(0, GC.getMAX_HIT_POINTS() - pEnemy->getDamage() * WoundedMultiplier(pEnemy) / 100);
		return std::max(1, StrikeDamage(pEnemy->GetMaxRangedCombatStrength(pUnit, NULL, true, true), RangedDefense(pUnit, pPlot, pEnemy, NO_PLAYER, iFortify, iGeneral), iRatio));
	}
	const int iAttack = pEnemy->GetMaxAttackStrength(NULL, pPlot, pUnit);
	const int iDefense = pUnit->GetMaxDefenseStrength(pPlot, pEnemy) + pUnit->GetBaseCombatStrength() * (iFortify + iGeneral);
	return pEnemy->getCombatDamage(iAttack, iDefense, pEnemy->getDamage(), false, false, false);
}

int FortifyGain(const CvUnit* pUnit)
{
	if(pUnit->getFortifyTurns() > 0 || pUnit->isRangedSupportFire() || !pUnit->isFortifyable())
		return 0;
	const int iMod = GET_PLAYER(pUnit->getOwner()).getUnitFortificationModifier() + pUnit->getUnitInfo().GetFortificationModifier();
	return std::max(0, GC.getFORTIFY_MODIFIER_PER_TURN() * (100 + iMod) / 100);
}

CvString DangerJson(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, int iFortify, int* piOk, int* piAll, const std::vector<const CvUnit*>& aHidden, EnemyReach* pHiddenReach)
{
	CvString strOut;
	if(pPlot->isFriendlyCity(*pUnit, false))
		return strOut;
	const bool bHere = pPlot == pUnit->plot() && iFortify == 0;
	const int iNow = GeneralNow(pUnit);
	const int iOn = GeneralBonus(pUnit) - iNow;
	for(size_t i = 0; i < kField.aEnemyCities.size(); i++)
	{
		const CvCity* pCity = kField.aEnemyCities[i];
		if(!CityShootsAt(pCity, pPlot))
			continue;
		if(bHere && piAll)
		{
			(*piAll)++;
			if(CityHit(pCity, pUnit, pPlot, iFortify, 0) == pCity->rangeCombatDamage(pUnit, NULL, false))
				(*piOk)++;
		}
		strOut += CvString::format("%s[0,%d,%d,%d,%d]", strOut.empty() ? "" : ",", pCity->getX(), pCity->getY(), CityHit(pCity, pUnit, pPlot, iFortify, -iNow), CityHit(pCity, pUnit, pPlot, iFortify, iOn));
	}
	for(size_t i = 0; i < kField.aEnemies.size(); i++)
	{
		const CvUnit* pEnemy = kField.aEnemies[i];
		if(pEnemy->isDelayedDeath() || !Strikes(pEnemy, pPlot))
			continue;
		if(bHere && piAll)
		{
			(*piAll)++;
			if(EnemyHit(pEnemy, pUnit, pPlot, iFortify, 0) == (pEnemy->IsCanAttackRanged() ? pEnemy->GetRangeCombatDamage(pUnit, NULL, false) : MeleeThreatDamage(pEnemy, pUnit, pPlot)))
				(*piOk)++;
		}
		strOut += CvString::format("%s[1,%d,%d,%d,%d]", strOut.empty() ? "" : ",", (int)pEnemy->getOwner(), pEnemy->GetID(), EnemyHit(pEnemy, pUnit, pPlot, iFortify, -iNow), EnemyHit(pEnemy, pUnit, pPlot, iFortify, iOn));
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
}

int OurAdjacent(const CvPlayer& kPlayer, const CvPlot* pTarget, const CvUnit* pExclude)
{
	int iCount = 0;
	for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
	{
		const CvPlot* pAdj = plotDirection(pTarget->getX(), pTarget->getY(), (DirectionTypes)iDir);
		for(int i = 0; pAdj && i < pAdj->getNumUnits(); i++)
		{
			const CvUnit* pLoop = pAdj->getUnitByIndex(i);
			if(pLoop && pLoop != pExclude && pLoop->getOwner() == kPlayer.GetID() && pLoop->IsCombatUnit() && !pLoop->isDelayedDeath())
				iCount++;
		}
	}
	return iCount;
}

CvString FightJson(const CvPlayer& kPlayer, const CvUnit* pUnit, const Target& kTarget, const std::vector<const CvPlot*>& apRegion)
{
	CvString strOut;
	const bool bRanged = pUnit->IsCanAttackRanged();
	if(!bRanged && !CanMelee(pUnit, kTarget))
		return strOut;
	const CvUnit* pDefender = kTarget.pUnit;
	const CvCity* pCity = kTarget.pCity;
	int iRangedAttack = 0;
	int iRangedDefense = 0;
	if(bRanged)
	{
		iRangedAttack = pUnit->GetMaxRangedCombatStrength(pDefender, pCity, true, true);
		if(pCity)
			iRangedDefense = pCity->getStrengthValue();
		else if(!pDefender->IsCanDefend())
			iRangedDefense = -1;
		else if(pDefender->isEmbarked())
			iRangedDefense = pDefender->GetEmbarkedUnitDefense();
		else if(!pDefender->isRangedSupportFire() && pDefender->getDomainType() != DOMAIN_SEA && pDefender->GetMaxRangedCombatStrength(pUnit, NULL, false, false) > 0)
			iRangedDefense = pDefender->GetMaxRangedCombatStrength(pUnit, NULL, false, false) * GC.getRANGE_ATTACK_RANGED_DEFENDER_MOD() / 100;
		else
			iRangedDefense = pDefender->GetMaxDefenseStrength(pDefender->plot(), pUnit, true);
	}
	const int iFlank = pDefender ? OurAdjacent(kPlayer, kTarget.pPlot, pUnit) : 0;
	const int iNow = GeneralNow(pUnit);
	iRangedAttack -= RangedBase(pUnit) * iNow;
	for(size_t i = 0; i < apRegion.size(); i++)
	{
		const CvPlot* pFrom = apRegion[i];
		const int iDistance = Distance(pFrom, kTarget.pPlot);
		int iAttack = 0;
		int iDefense = 0;
		if(bRanged)
		{
			if(iDistance < 1 || (pUnit->getDomainType() != DOMAIN_SEA && pFrom->isWater()) || !CanStrikeFrom(pUnit, pFrom, kTarget.pPlot, false))
				continue;
			iAttack = iRangedAttack;
			iDefense = iRangedDefense;
		}
		else
		{
			if(iDistance != 1 || pFrom->isWater() != (pUnit->getDomainType() == DOMAIN_SEA))
				continue;
			iAttack = pUnit->GetMaxAttackStrength(pFrom, kTarget.pPlot, pDefender) - pUnit->GetBaseCombatStrength() * iNow;
			iDefense = pCity ? pCity->getStrengthValue() : pDefender->GetMaxDefenseStrength(kTarget.pPlot, pUnit, false);
		}
		strOut += CvString::format("%s[%d,%d,%d,%d,%d,%d,%d]", strOut.empty() ? "" : ",", pFrom->getX(), pFrom->getY(), kTarget.pPlot->getX(), kTarget.pPlot->getY(), iAttack, iDefense, iFlank);
	}
	return strOut;
}

int SightLevel(const std::map<int, int>& aiScratch, const CvPlot* pCenter, const CvPlot* pInward, int iRing, bool& bHalf)
{
	bHalf = false;
	if(pInward == NULL || plotDistance(pCenter->getX(), pCenter->getY(), pInward->getX(), pInward->getY()) != iRing - 1)
		return -1;
	std::map<int, int>::const_iterator it = aiScratch.find(pInward->GetPlotIndex());
	int iLevel = it != aiScratch.end() ? it->second : 0;
	if(iLevel >= 0x01000000)
	{
		iLevel -= 0x01000000;
		bHalf = true;
	}
	return iLevel;
}

void SightSet(const CvPlot* pCenter, TeamTypes eTeam, int iRange, std::set<int>& aiOut)
{
	const int iOuter = iRange + 1;
	const int HALF_BLOCKED = 0x01000000;
	std::map<int, int> aiScratch;
	int iRing = 0;
	DirectionTypes eNext = DIRECTION_NORTHWEST;
	const CvPlot* pCheck = pCenter;
	int iDX = 0;
	int iDY = 0;
	const int iCenterLevel = pCenter->seeFromLevel(eTeam);
	int iCounter = 0;
	int iMaxOnRing = 0;
	while(iRing <= iOuter)
	{
		if(pCheck && iRing == 0)
		{
			aiOut.insert(pCheck->GetPlotIndex());
			aiScratch[pCheck->GetPlotIndex()] = 0;
		}
		else if(pCheck)
		{
			DirectionTypes eFirst = NO_DIRECTION;
			DirectionTypes eSecond = NO_DIRECTION;
			switch(eNext)
			{
			case DIRECTION_NORTHEAST: eFirst = DIRECTION_EAST; eSecond = DIRECTION_SOUTHEAST; break;
			case DIRECTION_EAST: eFirst = DIRECTION_SOUTHWEST; eSecond = DIRECTION_SOUTHEAST; break;
			case DIRECTION_SOUTHEAST: eFirst = DIRECTION_SOUTHWEST; eSecond = DIRECTION_WEST; break;
			case DIRECTION_SOUTHWEST: eFirst = DIRECTION_WEST; eSecond = DIRECTION_NORTHWEST; break;
			case DIRECTION_WEST: eFirst = DIRECTION_NORTHWEST; eSecond = DIRECTION_NORTHEAST; break;
			case DIRECTION_NORTHWEST: eFirst = DIRECTION_EAST; eSecond = DIRECTION_NORTHEAST; break;
			default: break;
			}
			const CvPlot* pFirst = eFirst != NO_DIRECTION ? plotDirection(pCheck->getX(), pCheck->getY(), eFirst) : NULL;
			const CvPlot* pSecond = eSecond != NO_DIRECTION ? plotDirection(pCheck->getX(), pCheck->getY(), eSecond) : NULL;
			bool bFirstHalf = false;
			bool bSecondHalf = false;
			const int iFirst = SightLevel(aiScratch, pCenter, pFirst, iRing, bFirstHalf);
			const int iSecond = SightLevel(aiScratch, pCenter, pSecond, iRing, bSecondHalf);
			const int iThis = pCheck->seeThroughLevel(iRing != iOuter);
			const int iIndex = pCheck->GetPlotIndex();
			int iUsed = -2;
			if(iFirst != -1 && iSecond != -1 && iFirst != iSecond && !bFirstHalf && !bSecondHalf)
			{
				double fP0X = (double)pCenter->getX();
				double fP0Y = (double)pCenter->getY();
				double fP1X = (double)pCheck->getX();
				double fP1Y = (double)pCheck->getY();
				if(pCenter->getY() & 1)
					fP0X += 0.5;
				if(pCheck->getY() & 1)
					fP1X += 0.5;
				const double a = fP1Y - fP0Y;
				const double b = fP0X - fP1X;
				const double c = fP0Y * fP1X - fP1Y * fP0X;
				double fFirstX = (double)pFirst->getX();
				if(pFirst->getY() & 1)
					fFirstX += 0.5;
				const double fFirstDist = abs(a * fFirstX + b * (double)pFirst->getY() + c);
				double fSecondX = (double)pSecond->getX();
				if(pSecond->getY() & 1)
					fSecondX += 0.5;
				const double fSecondDist = abs(a * fSecondX + b * (double)pSecond->getY() + c);
				if(fFirstDist - fSecondDist > 0.05)
				{
					aiScratch[iIndex] = std::max(iSecond, iThis);
					iUsed = iSecond;
				}
				else if(fSecondDist - fFirstDist > 0.05)
				{
					aiScratch[iIndex] = std::max(iFirst, iThis);
					iUsed = iFirst;
				}
				else
				{
					const int iHighInward = std::max(iFirst, iSecond);
					const int iLowInward = std::min(iFirst, iSecond);
					aiScratch[iIndex] = iHighInward > iThis ? std::max(iLowInward, iThis) + HALF_BLOCKED : std::max(iHighInward, iThis);
					iUsed = iLowInward;
				}
			}
			else if(iFirst != -1 && !bFirstHalf)
			{
				aiScratch[iIndex] = std::max(iFirst, iThis);
				iUsed = iFirst;
			}
			else if(iSecond != -1 && !bSecondHalf)
			{
				aiScratch[iIndex] = std::max(iSecond, iThis);
				iUsed = iSecond;
			}
			else if(iFirst != -1)
			{
				aiScratch[iIndex] = std::max(iFirst, iThis);
				iUsed = iFirst;
			}
			else if(iSecond != -1)
			{
				aiScratch[iIndex] = std::max(iSecond, iThis);
				iUsed = iSecond;
			}
			else
				aiScratch[iIndex] = iThis;
			if(iUsed != -2 && (iUsed < iThis || (iCenterLevel >= iUsed && iRing < iOuter)))
				aiOut.insert(iIndex);
		}
		int iNextDX = 0;
		int iNextDY = 0;
		if(iCounter >= iMaxOnRing)
		{
			iNextDX = iDX + GC.getPlotDirectionX()[DIRECTION_NORTHEAST];
			iNextDY = iDY + GC.getPlotDirectionY()[DIRECTION_NORTHEAST];
			iRing++;
			iMaxOnRing += iRing * 6;
			eNext = DIRECTION_EAST;
		}
		else
		{
			iNextDX = iDX + GC.getPlotDirectionX()[eNext];
			iNextDY = iDY + GC.getPlotDirectionY()[eNext];
			if(hexDistance(iNextDX, iNextDY) > iRing)
			{
				eNext = GC.getTurnRightDirection(eNext);
				iNextDX = iDX + GC.getPlotDirectionX()[eNext];
				iNextDY = iDY + GC.getPlotDirectionY()[eNext];
			}
		}
		iCounter++;
		iDX = iNextDX;
		iDY = iNextDY;
		pCheck = plotXYWithRangeCheck(pCenter->getX(), pCenter->getY(), iDX, iDY, iOuter);
	}
}

CvString SightMask(const CvPlot* pFrom, const CvUnit* pUnit, const std::vector<const CvPlot*>& apRegion)
{
	std::set<int> aiSeen;
	SightSet(pFrom, pUnit->getTeam(), pUnit->visibilityRange(), aiSeen);
	std::vector<int> aiBytes((apRegion.size() + 7) / 8, 0);
	for(size_t i = 0; i < apRegion.size(); i++)
	{
		if(aiSeen.count(apRegion[i]->GetPlotIndex()))
			aiBytes[i / 8] |= 1 << (i % 8);
	}
	CvString strOut;
	for(size_t i = 0; i < aiBytes.size(); i++)
		strOut += CvString::format("%02x", aiBytes[i]);
	return strOut;
}

int HasBuildingClass(const CvCity* pCity, const char* szClass)
{
	const BuildingClassTypes eClass = (BuildingClassTypes)GC.getInfoTypeForString(szClass, true);
	if(eClass == NO_BUILDINGCLASS)
		return 0;
	const BuildingTypes eBuilding = (BuildingTypes)GET_PLAYER(pCity->getOwner()).getCivilizationInfo().getCivilizationBuildings(eClass);
	return eBuilding != NO_BUILDING && pCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0 ? 1 : 0;
}

CvString PromoJson(const CvUnit* pUnit, bool bKnown)
{
	CvString strOut;
	for(int iP = 0; iP < GC.getNumPromotionInfos() && bKnown; iP++)
	{
		const CvPromotionEntry* pkPromo = GC.getPromotionInfo((PromotionTypes)iP);
		if(pkPromo && pUnit->isHasPromotion((PromotionTypes)iP))
			strOut += CvString::format("%s\"%s\"", strOut.empty() ? "" : ",", pkPromo->GetType());
	}
	return strOut;
}

void Snapshot(CvPlayerAI& kPlayer, const Battlefield& kField, const std::vector<CvUnit*>& aUnits, const std::vector< std::vector<Spot> >& aUnitSpots)
{
	static int s_aiTurn[MAX_PLAYERS];
	if(!HumanizedJournal::IsEnabled())
		return;
	const int iTurn = GC.getGame().getGameTurn();
	if(s_aiTurn[kPlayer.GetID()] == iTurn + 1)
		return;
	const char* szKind = "siege";
	const CvPlot* pGoal = NULL;
	for(size_t i = 0; i < kField.aTargets.size() && pGoal == NULL && kPlayer.GetHumanizedWar().m_iStage >= 2; i++)
	{
		if(kField.aTargets[i].bSiege)
			pGoal = kField.aTargets[i].pPlot;
	}
	int iClosest = MAX_INT;
	int iCityLoop = 0;
	for(const CvCity* pCity = kPlayer.firstCity(&iCityLoop); pCity != NULL && pGoal == NULL; pCity = kPlayer.nextCity(&iCityLoop))
	{
		for(size_t i = 0; i < kField.aEnemies.size(); i++)
		{
			const CvUnit* pEnemy = kField.aEnemies[i];
			const int iDistance = Distance(pEnemy->plot(), pCity->plot());
			if(pEnemy->IsCombatUnit() && !pEnemy->isDelayedDeath() && iDistance <= 3 && iDistance < iClosest)
			{
				iClosest = iDistance;
				pGoal = pCity->plot();
				szKind = "defense";
			}
		}
	}
	for(size_t i = 0; i < kField.aEnemies.size() && (pGoal == NULL || strcmp(szKind, "battle") == 0); i++)
	{
		const CvUnit* pEnemy = kField.aEnemies[i];
		if(!pEnemy->IsCombatUnit() || pEnemy->isDelayedDeath())
			continue;
		for(size_t iU = 0; iU < aUnits.size(); iU++)
		{
			const int iDistance = Distance(pEnemy->plot(), aUnits[iU]->plot());
			if(aUnits[iU]->IsCombatUnit() && iDistance <= 2 && iDistance < iClosest)
			{
				iClosest = iDistance;
				pGoal = pEnemy->plot();
				szKind = "battle";
			}
		}
	}
	if(pGoal == NULL)
		return;
	s_aiTurn[kPlayer.GetID()] = iTurn + 1;
	const int iRadius = 7;
	const TeamTypes eTeam = kPlayer.getTeam();
	std::vector<int> aiPlayers;
	aiPlayers.push_back(kPlayer.GetID());
	CvString strPlots;
	const CvUnit* pPillager = NULL;
	for(size_t iU = 0; iU < aUnits.size() && pPillager == NULL; iU++)
	{
		if(aUnits[iU]->getDomainType() == DOMAIN_LAND && !aUnits[iU]->isEmbarked() && aUnits[iU]->getUnitInfo().IsPillage())
			pPillager = aUnits[iU];
	}
	std::vector<const CvPlot*> apRegion;
	std::set<int> aiRegion;
	std::vector<const CvPlot*> apCenters;
	std::vector<int> aiReach;
	apCenters.push_back(pGoal);
	aiReach.push_back(iRadius);
	for(size_t iU = 0; iU < aUnits.size(); iU++)
	{
		apCenters.push_back(aUnits[iU]->plot());
		aiReach.push_back(std::min(4, aUnits[iU]->getMoves() / GC.getMOVE_DENOMINATOR()) + 1 + GC.getCITY_ATTACK_RANGE());
	}
	for(int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
	{
		CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kEnemy.isAlive() || !IsEnemy(kPlayer, kEnemy.GetID()))
			continue;
		int iEnemyLoop = 0;
		for(const CvUnit* pEnemy = kEnemy.firstUnit(&iEnemyLoop); pEnemy != NULL; pEnemy = kEnemy.nextUnit(&iEnemyLoop))
		{
			if(pEnemy->isDelayedDeath() || !pEnemy->IsCanAttack() || pEnemy->getDomainType() == DOMAIN_AIR)
				continue;
			const int iStrike = pEnemy->baseMoves() + (pEnemy->IsCanAttackRanged() ? pEnemy->GetRange() : 1);
			for(size_t iU = 0; iU < aUnits.size(); iU++)
			{
				if(Distance(pEnemy->plot(), aUnits[iU]->plot()) <= std::min(4, aUnits[iU]->getMoves() / GC.getMOVE_DENOMINATOR()) + iStrike)
				{
					apCenters.push_back(pEnemy->plot());
					aiReach.push_back(1);
					break;
				}
			}
		}
	}
	for(size_t iC = 0; iC < apCenters.size(); iC++)
	{
		for(int iDX = -aiReach[iC]; iDX <= aiReach[iC]; iDX++)
		{
			for(int iDY = -aiReach[iC]; iDY <= aiReach[iC]; iDY++)
			{
				const CvPlot* pPlot = plotXYWithRangeCheck(apCenters[iC]->getX(), apCenters[iC]->getY(), iDX, iDY, aiReach[iC]);
				if(pPlot == NULL || aiRegion.count(pPlot->GetPlotIndex()))
					continue;
				apRegion.push_back(pPlot);
				aiRegion.insert(pPlot->GetPlotIndex());
				const PlayerTypes eOwner = pPlot->getOwner();
				if(eOwner != NO_PLAYER && std::find(aiPlayers.begin(), aiPlayers.end(), (int)eOwner) == aiPlayers.end())
					aiPlayers.push_back(eOwner);
			}
		}
	}
	CvString strUnits;
	CvString strCities;
	std::vector<const CvUnit*> aHidden;
	std::vector<Target> aHiddenTargets;
	EnemyReach kHiddenReach(kPlayer.GetID());
	for(int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
	{
		CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive())
			continue;
		int iLoop = 0;
		for(const CvUnit* pUnit = kOther.firstUnit(&iLoop); pUnit != NULL; pUnit = kOther.nextUnit(&iLoop))
		{
			if(pUnit->isDelayedDeath() || !aiRegion.count(pUnit->plot()->GetPlotIndex()) || pUnit->getDomainType() == DOMAIN_AIR)
				continue;
			if(std::find(aiPlayers.begin(), aiPlayers.end(), iPlayer) == aiPlayers.end())
				aiPlayers.push_back(iPlayer);
			strUnits += CvString::format("%s{\"id\":%d,\"owner\":%d,\"type\":\"%s\",\"x\":%d,\"y\":%d,\"hp\":%d,\"maxhp\":%d,\"moves\":%d,\"maxmoves\":%d,\"str\":%d,\"rstr\":%d,\"range\":%d,\"fort\":%d,\"setup\":%d,\"embarked\":%d,\"civilian\":%d,\"dmg\":%d,\"wm\":%d,\"flank\":%d,\"aw\":%d,\"mal\":%d,\"izoc\":%d,\"flat\":%d,\"ranged\":%d,\"cao\":%d,\"nocap\":%d,\"canatk\":%d,\"defonly\":%d,\"sea\":%d,\"mustsetup\":%d,\"seen\":%d,\"pil\":%d,\"fpm\":%d,\"hop\":%d,\"heal\":%d,\"ah\":%d}", strUnits.empty() ? "" : ",", pUnit->GetID(), iPlayer, pUnit->getUnitInfo().GetType(), pUnit->getX(), pUnit->getY(), pUnit->GetCurrHitPoints(), pUnit->GetMaxHitPoints(), pUnit->getMoves(), pUnit->maxMoves(), pUnit->GetBaseCombatStrength(), pUnit->GetBaseRangedCombatStrength(), pUnit->GetRange(), pUnit->getFortifyTurns() > 0 ? 1 : 0, pUnit->isSetUpForRangedAttack() ? 1 : 0, pUnit->isEmbarked() ? 1 : 0, pUnit->IsCombatUnit() || pUnit->IsCanAttackRanged() ? 0 : 1, pUnit->getDamage(), WoundedMultiplier(pUnit), pUnit->GetFlankAttackModifier(), pUnit->attackWoundedModifier(), pUnit->canMoveAfterAttacking() ? 1 : 0, pUnit->IsIgnoreZOC() ? 1 : 0, pUnit->flatMovementCost() ? 1 : 0, pUnit->IsCanAttackRanged() ? 1 : 0, pUnit->IsCityAttackOnly() ? 1 : 0, pUnit->isNoCapture() ? 1 : 0, pUnit->IsCanAttack() ? 1 : 0, pUnit->isOnlyDefensive() ? 1 : 0, pUnit->getDomainType() == DOMAIN_SEA ? 1 : 0, pUnit->isMustSetUpToRangedAttack() ? 1 : 0, iPlayer == kPlayer.GetID() || Sees(kPlayer, pUnit) ? 1 : 0, pUnit->getUnitInfo().IsPillage() && !pUnit->isEmbarked() ? 1 : 0, pUnit->hasFreePillageMove() ? 1 : 0, pUnit->hasHealOnPillage() ? 1 : 0, iPlayer == kPlayer.GetID() ? TurnEndHeal(pUnit) : 0, pUnit->isAlwaysHeal() ? 1 : 0);
			if(pUnit->IsCanAttack() && IsEnemy(kPlayer, (PlayerTypes)iPlayer) && !Sees(kPlayer, pUnit))
				aHidden.push_back(pUnit);
			strUnits.resize(strUnits.size() - 1);
			strUnits += CvString(",\"promos\":[") + PromoJson(pUnit, iPlayer == kPlayer.GetID() || Sees(kPlayer, pUnit)) + "]}";
			if(IsEnemy(kPlayer, (PlayerTypes)iPlayer) && !Sees(kPlayer, pUnit) && pUnit->IsCombatUnit() && pUnit->getDomainType() != DOMAIN_AIR && !pUnit->plot()->isCity() && pUnit->plot()->getBestDefender((PlayerTypes)iPlayer).pointer() == pUnit)
			{
				Target kHiddenTarget = {const_cast<CvPlot*>(pUnit->plot()), const_cast<CvUnit*>(pUnit), NULL, 0, 0, false, false, false};
				aHiddenTargets.push_back(kHiddenTarget);
			}
		}
		for(const CvCity* pCity = kOther.firstCity(&iLoop); pCity != NULL; pCity = kOther.nextCity(&iLoop))
		{
			if(!aiRegion.count(pCity->plot()->GetPlotIndex()))
				continue;
			if(std::find(aiPlayers.begin(), aiPlayers.end(), iPlayer) == aiPlayers.end())
				aiPlayers.push_back(iPlayer);
			CvString strCityStrikes;
			if(iPlayer == kPlayer.GetID() && pCity->canRangeStrike())
			{
				for(size_t iT = 0; iT < kField.aTargets.size(); iT++)
				{
					const Target& kTarget = kField.aTargets[iT];
					if(kTarget.pUnit == NULL || !pCity->canRangeStrikeAt(kTarget.pPlot->getX(), kTarget.pPlot->getY()))
						continue;
					strCityStrikes += CvString::format("%s[%d,%d,%d]", strCityStrikes.empty() ? "" : ",", kTarget.pPlot->getX(), kTarget.pPlot->getY(), pCity->rangeCombatDamage(kTarget.pUnit, NULL, false));
				}
			}
			strCities += CvString::format("%s{\"id\":%d,\"owner\":%d,\"name\":\"%s\",\"x\":%d,\"y\":%d,\"hp\":%d,\"maxhp\":%d,\"str\":%d,\"strraw\":%d,\"range\":%d,\"capital\":%d,\"pop\":%d,\"walls\":%d,\"castle\":%d,\"strikes\":[", strCities.empty() ? "" : ",", pCity->GetID(), iPlayer, JsonText(pCity->getName().c_str()).c_str(), pCity->getX(), pCity->getY(), pCity->GetMaxHitPoints() - pCity->getDamage(), pCity->GetMaxHitPoints(), pCity->getStrengthValue() / 100, pCity->getStrengthValue(), CityRange(pCity), pCity->isCapital() ? 1 : 0, pCity->getPopulation(), HasBuildingClass(pCity, "BUILDINGCLASS_WALLS"), HasBuildingClass(pCity, "BUILDINGCLASS_CASTLE"));
			strCities += strCityStrikes + "]}";
		}
	}
	CvString strOptions;
	int iDangerOk = 0;
	int iDangerAll = 0;
	std::vector<int> aiMoving(apRegion.size(), 0);
	std::vector<CvUnit*> apOpt(aUnits);
	std::vector< std::vector<Spot> > aOptSpots(aUnitSpots);
	int iGeneralLoop = 0;
	for(CvUnit* pGeneral = kPlayer.firstUnit(&iGeneralLoop); pGeneral != NULL; pGeneral = kPlayer.nextUnit(&iGeneralLoop))
	{
		if(pGeneral->isDelayedDeath() || !(pGeneral->IsGreatGeneral() || pGeneral->IsGreatAdmiral()) || Distance(pGeneral->plot(), pGoal) > iRadius || std::find(apOpt.begin(), apOpt.end(), pGeneral) != apOpt.end())
			continue;
		apOpt.push_back(pGeneral);
		aOptSpots.push_back(std::vector<Spot>());
		Reach(pGeneral, aOptSpots.back(), pGeneral->getDomainType() == DOMAIN_LAND && pGeneral->CanEverEmbark() && GET_TEAM(pGeneral->getTeam()).canEmbark());
	}
	for(size_t iU = 0; iU < apOpt.size(); iU++)
	{
		const CvUnit* pUnit = apOpt[iU];
		const bool bGeneral = pUnit->IsGreatGeneral() || pUnit->IsGreatAdmiral();
		if(Distance(pUnit->plot(), pGoal) > iRadius)
			continue;
		std::set<int> aiNow;
		SightSet(pUnit->plot(), eTeam, pUnit->visibilityRange(), aiNow);
		for(size_t iP = 0; iP < apRegion.size(); iP++)
		{
			if(aiNow.count(apRegion[iP]->GetPlotIndex()))
				aiMoving[iP]++;
		}
		CvString strSight;
		const int iReachRadius = std::max(1, pUnit->maxMoves() / GC.getMOVE_DENOMINATOR());
		std::set<const CvPlot*> apReach;
		for(size_t iS = 0; iS < aOptSpots[iU].size(); iS++)
			apReach.insert(aOptSpots[iU][iS].pPlot);
		for(size_t iP = 0; iP < apRegion.size(); iP++)
		{
			if(Distance(pUnit->plot(), apRegion[iP]) > iReachRadius && !apReach.count(apRegion[iP]))
				continue;
			strSight += CvString::format("%s[%d,\"", strSight.empty() ? "" : ",", (int)iP) + SightMask(apRegion[iP], pUnit, apRegion) + "\"]";
		}
		const std::vector<Spot>& aSpots = aOptSpots[iU];
		CvString strSpots;
		CvString strStrikes;
		for(size_t iS = 0; iS < aSpots.size(); iS++)
		{
			const Spot& kSpot = aSpots[iS];
			strSpots += CvString::format("%s[%d,%d,%d]", strSpots.empty() ? "" : ",", kSpot.pPlot->getX(), kSpot.pPlot->getY(), kSpot.iMoves);
			for(size_t iT = 0; iT < kField.aTargets.size(); iT++)
			{
				const Target& kTarget = kField.aTargets[iT];
				if(kTarget.bCamp || OutOfReach(pUnit, kTarget))
					continue;
				int iDealt = 0;
				int iTaken = 0;
				if(pUnit->IsCanAttackRanged())
				{
					if(!CanShootFrom(pUnit, kSpot) || !CanStrikeFrom(pUnit, kSpot.pPlot, kTarget.pPlot))
						continue;
					iDealt = RangedDamage(pUnit, kTarget);
				}
				else
				{
					if(kSpot.iMoves <= 0 || Distance(kSpot.pPlot, kTarget.pPlot) != 1 || !CanMelee(pUnit, kTarget))
						continue;
					MeleeOutcome(pUnit, kSpot.pPlot, kTarget, iDealt, iTaken);
				}
				strStrikes += CvString::format("%s[%d,%d,%d,%d,%d,%d]", strStrikes.empty() ? "" : ",", kSpot.pPlot->getX(), kSpot.pPlot->getY(), kTarget.pPlot->getX(), kTarget.pPlot->getY(), iDealt, iTaken);
			}
		}
		for(size_t iP = 0; iP < apRegion.size() && pUnit->IsCanAttackRanged() && !pUnit->isEmbarked(); iP++)
		{
			const CvPlot* pAt = apRegion[iP];
			if(pAt == pUnit->plot() || pAt->isWater() != (pUnit->getDomainType() == DOMAIN_SEA) || Distance(pUnit->plot(), pAt) > pUnit->baseMoves() || !HasOwnCombatUnit(pAt, kPlayer.GetID(), pUnit))
				continue;
			bool bSpot = false;
			for(size_t iS = 0; iS < aSpots.size() && !bSpot; iS++)
				bSpot = aSpots[iS].pPlot == pAt;
			for(size_t iT = 0; iT < kField.aTargets.size() && !bSpot; iT++)
			{
				const Target& kTarget = kField.aTargets[iT];
				if(kTarget.bCamp || OutOfReach(pUnit, kTarget) || !CanStrikeFrom(pUnit, pAt, kTarget.pPlot))
					continue;
				strStrikes += CvString::format("%s[%d,%d,%d,%d,%d,%d]", strStrikes.empty() ? "" : ",", pAt->getX(), pAt->getY(), kTarget.pPlot->getX(), kTarget.pPlot->getY(), RangedDamage(pUnit, kTarget), 0);
			}
		}
		CvString strMove;
		for(size_t iP = 0; iP < apRegion.size(); iP++)
		{
			const CvPlot* pFrom = apRegion[iP];
			strMove += iP ? ",[" : "[";
			for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
			{
				const CvPlot* pTo = plotDirection(pFrom->getX(), pFrom->getY(), (DirectionTypes)iDir);
				const int iCode = pTo && aiRegion.count(pTo->GetPlotIndex()) ? EdgeCode(pUnit, pFrom, pTo) : -1;
				strMove += CvString::format("%s%d", iDir ? "," : "", iCode);
			}
			strMove += "]";
		}
		CvString strTerritory;
		for(size_t iP = 0; iP < apRegion.size(); iP++)
			strTerritory += pUnit->canEnterTerritory(apRegion[iP]->getTeam(), false, apRegion[iP]->isCity(), false) ? "1" : "0";
		CvString strFight;
		for(size_t iT = 0; iT < kField.aTargets.size(); iT++)
		{
			const Target& kTarget = kField.aTargets[iT];
			if(kTarget.bCamp || !aiRegion.count(kTarget.pPlot->GetPlotIndex()))
				continue;
			const CvString strOne = pUnit->isEmbarked() ? CvString() : FightJson(kPlayer, pUnit, kTarget, apRegion);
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
		CvString strDanger;
		for(size_t iP = 0; iP < apRegion.size(); iP++)
		{
			const CvPlot* pAt = apRegion[iP];
			if(bGeneral || Distance(pUnit->plot(), pAt) > iReachRadius || pAt->isImpassable() || pAt->isWater() != (pUnit->getDomainType() == DOMAIN_SEA))
				continue;
			const CvString strOne = DangerJson(kField, pUnit, pAt, pAt == pUnit->plot() ? 0 : -pUnit->fortifyModifier(), &iDangerOk, &iDangerAll, aHidden, &kHiddenReach);
			if(!strOne.empty())
				strDanger += CvString::format("%s[%d,%d,[", strDanger.empty() ? "" : ",", pAt->getX(), pAt->getY()) + strOne + "]]";
		}
		const int iGain = bGeneral ? 0 : FortifyGain(pUnit);
		const CvString strFort = iGain > 0 ? DangerJson(kField, pUnit, pUnit->plot(), iGain, NULL, NULL, aHidden, &kHiddenReach) : CvString();
		strOptions += CvString::format("%s{\"id\":%d,\"fortgain\":%d,\"gg\":%d,\"ggnow\":%d,\"general\":%d,\"spots\":[", strOptions.empty() ? "" : ",", pUnit->GetID(), iGain, GeneralBonus(pUnit), GeneralNow(pUnit), bGeneral ? 1 : 0);
		strOptions += strSpots + "],\"strikes\":[" + strStrikes + "],\"move\":[" + strMove + "],\"terr\":\"" + strTerritory + "\",\"sight\":[" + strSight + "],\"fight\":[" + strFight + "],\"fighth\":[" + strFightHidden + "],\"danger\":[" + strDanger + "],\"dangerfort\":[" + strFort + "]}";
	}
	for(size_t iP = 0; iP < apRegion.size(); iP++)
	{
		const CvPlot* pPlot = apRegion[iP];
		int iRivers = 0;
		for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
		{
			if(pPlot->isRiverCrossing((DirectionTypes)iDir))
				iRivers |= 1 << iDir;
		}
		const FeatureTypes eFeature = pPlot->getFeatureType();
		const ImprovementTypes eImprovement = pPlot->getImprovementType();
		const bool bStatic = pPlot->getVisibilityCount(eTeam) - aiMoving[iP] > 0;
		const bool bPeaceOwner = pPlot->isOwned() && pPlot->getTeam() != eTeam && !GET_TEAM(eTeam).isAtWar(pPlot->getTeam());
		const int iPillage = pPillager && !bPeaceOwner && pPillager->canPillage(pPlot) ? ((pPlot->getImprovementType() != NO_IMPROVEMENT && !pPlot->IsImprovementPillaged()) ? 2 : 1) : 0;
		const ResourceTypes eResource = pPlot->isRevealed(eTeam) ? pPlot->getResourceType(eTeam) : NO_RESOURCE;
		const int iPillaged = pPlot->isRevealed(eTeam) ? (pPlot->IsImprovementPillaged() ? 1 : 0) | (pPlot->IsRoutePillaged() ? 2 : 0) : 0;
		strPlots += CvString::format("%s[%d,%d,\"%s\",\"%s\",%d,%d,%d,%d,\"%s\",%d,%d,%d,%d,%d,%d,\"%s\",%d]", strPlots.empty() ? "" : ",", pPlot->getX(), pPlot->getY(), GC.getTerrainInfo(pPlot->getTerrainType())->GetType(), eFeature != NO_FEATURE ? GC.getFeatureInfo(eFeature)->GetType() : "", pPlot->isHills() ? 1 : 0, pPlot->isMountain() ? 1 : 0, iRivers, pPlot->getRouteType() != NO_ROUTE ? 1 : 0, eImprovement != NO_IMPROVEMENT ? GC.getImprovementInfo(eImprovement)->GetType() : "", (int)pPlot->getOwner(), pPlot->isVisible(eTeam) ? 1 : 0, pPlot->isRevealed(eTeam) ? 1 : 0, bStatic ? 1 : 0, iPillage, (int)pPlot->GetContinentType(), eResource != NO_RESOURCE ? GC.getResourceInfo(eResource)->GetType() : "", iPillaged);
	}
	CvString strMemory;
	const CvHumanizedWarState& kWar = kPlayer.GetHumanizedWar();
	if(kWar.m_iSeenPlot == pGoal->GetPlotIndex() && kWar.m_iSeenOwner >= 0)
	{
		const CvPlayer& kSeenOwner = GET_PLAYER((PlayerTypes)kWar.m_iSeenOwner);
		for(size_t i = 0; i < kWar.m_aiSeenUnits.size(); i++)
		{
			const CvUnit* pSeen = kSeenOwner.getUnit(kWar.m_aiSeenUnits[i]);
			const CvPlot* pAt = GC.getMap().plotByIndex(kWar.m_aiSeenAt[i]);
			if(pSeen == NULL || pAt == NULL || Sees(kPlayer, pSeen))
				continue;
			strMemory += CvString::format("%s{\"id\":%d,\"owner\":%d,\"type\":\"%s\",\"x\":%d,\"y\":%d}", strMemory.empty() ? "" : ",", pSeen->GetID(), kWar.m_iSeenOwner, pSeen->getUnitInfo().GetType(), pAt->getX(), pAt->getY());
		}
	}
	CvString strPlayers;
	for(size_t i = 0; i < aiPlayers.size(); i++)
	{
		const CvPlayer& kOther = GET_PLAYER((PlayerTypes)aiPlayers[i]);
		const bool bWar = kOther.GetID() != kPlayer.GetID() && (kOther.isBarbarian() || GET_TEAM(eTeam).isAtWar(kOther.getTeam()));
		CvString strMinor;
		if(kOther.isMinorCiv())
		{
			CvMinorCivAI* pMinor = GET_PLAYER((PlayerTypes)aiPlayers[i]).GetMinorCivAI();
			strMinor = CvString::format(",\"inf\":%d,\"friendAt\":%d,\"allyAt\":%d,\"friend\":%d,\"ally\":%d", pMinor->GetEffectiveFriendshipWithMajor(kPlayer.GetID()), pMinor->GetFriendsThreshold(), pMinor->GetAlliesThreshold(), pMinor->IsFriends(kPlayer.GetID()) ? 1 : 0, (int)pMinor->GetAlly());
		}
		strPlayers += (i ? "," : "") + PlayerJson((PlayerTypes)aiPlayers[i]) + CvString::format(",\"war\":%d,\"era\":%d", bWar ? 1 : 0, (int)GET_PLAYER((PlayerTypes)aiPlayers[i]).GetCurrentEra()) + strMinor + "}";
	}
	const CvHumanizedWarState& kState = kPlayer.GetHumanizedWar();
	const CvString strRules = CvString::format("{\"minDmg\":%d,\"extraDmg\":%d,\"rMinDmg\":%d,\"rExtraDmg\":%d,\"cityAttackMod\":%d,\"cityMeleeMod\":%d,\"flankBonus\":%d,\"maxHP\":%d,\"nonCombatRanged\":%d,\"moveDenom\":%d}", GC.getATTACK_SAME_STRENGTH_MIN_DAMAGE(), GC.getATTACK_SAME_STRENGTH_POSSIBLE_EXTRA_DAMAGE(), GC.getRANGE_ATTACK_SAME_STRENGTH_MIN_DAMAGE(), GC.getRANGE_ATTACK_SAME_STRENGTH_POSSIBLE_EXTRA_DAMAGE(), GC.getCITY_ATTACKING_DAMAGE_MOD(), GC.getATTACKING_CITY_MELEE_DAMAGE_MOD(), GC.getBONUS_PER_ADJACENT_FRIEND(), GC.getMAX_HIT_POINTS(), GC.getNONCOMBAT_UNIT_RANGED_DAMAGE(), GC.getMOVE_DENOMINATOR());
	CvString strEntry = CvString::format("tactics, puzzle, {\"kind\":\"%s\",\"turn\":%d,\"player\":%d,\"target\":[%d,%d],\"stage\":%d,\"width\":%d,\"wrapx\":%d,\"dangercheck\":[%d,%d],\"rules\":", szKind, iTurn, (int)kPlayer.GetID(), pGoal->getX(), pGoal->getY(), kState.m_iStage, GC.getMap().getGridWidth(), GC.getMap().isWrapX() ? 1 : 0, iDangerOk, iDangerAll);
	strEntry += strRules + ",\"players\":[" + strPlayers + "],\"plots\":[" + strPlots + "],\"units\":[" + strUnits + "],\"cities\":[" + strCities + "],\"options\":[" + strOptions + "],\"memory\":[" + strMemory + "]}";
	strEntry += CvString::format(", %d", (int)kState.m_aiUnits.size());
	HumanizedJournal::AiLog(kPlayer.GetID(), strEntry.c_str());
}

bool HasOwnRangedUnit(const CvPlot* pPlot, PlayerTypes ePlayer)
{
	for(int i = 0; i < pPlot->getNumUnits(); i++)
	{
		const CvUnit* pUnit = pPlot->getUnitByIndex(i);
		if(pUnit && pUnit->getOwner() == ePlayer && !pUnit->isDelayedDeath() && pUnit->IsCanAttackRanged() && pUnit->IsCombatUnit())
			return true;
	}
	return false;
}

bool GeneralSafe(const CvPlayer& kPlayer, const Battlefield& kField, const CvUnit* pGeneral, const CvPlot* pPlot, bool bStack)
{
	if(IsFalling(kField, pPlot))
		return false;
	if((bStack && HasOwnCombatUnit(pPlot, kPlayer.GetID(), pGeneral)) || (pPlot->isCity() && pPlot->getOwner() == kPlayer.GetID()))
		return true;
	for(size_t i = 0; i < kField.aEnemies.size(); i++)
	{
		const CvUnit* pEnemy = kField.aEnemies[i];
		if(pEnemy->isDelayedDeath() || !pEnemy->IsCombatUnit() || pEnemy->getDomainType() != pGeneral->getDomainType())
			continue;
		if(Distance(pEnemy->plot(), pPlot) <= std::max(1, pEnemy->baseMoves()) || (!pEnemy->IsCanAttackRanged() && Strikes(pEnemy, pPlot)))
			return false;
	}
	return true;
}

int GeneralCover(const Battlefield& kField, const CvUnit* pGeneral, const CvPlot* pPlot)
{
	int iCount = 0;
	for(size_t i = 0; i < kField.aOurs.size(); i++)
	{
		const CvUnit* pUnit = kField.aOurs[i];
		if(!pUnit->isDelayedDeath() && pUnit->getDomainType() == pGeneral->getDomainType() && !pUnit->IsIgnoreGreatGeneralBenefit() && Distance(pUnit->plot(), pPlot) <= GC.getGREAT_GENERAL_RANGE())
			iCount++;
	}
	return iCount;
}

void PlaceGenerals(CvPlayerAI& kPlayer, ReachCache& kCache, const Battlefield& kField, bool bFinal)
{
	int iLoop = 0;
	for(CvUnit* pGeneral = kPlayer.firstUnit(&iLoop); pGeneral != NULL; pGeneral = kPlayer.nextUnit(&iLoop))
	{
		if(!(pGeneral->IsGreatGeneral() || pGeneral->IsGreatAdmiral()) || pGeneral->isDelayedDeath() || pGeneral->TurnProcessed() || !pGeneral->canMove() || pGeneral->getArmyID() != FFreeList::INVALID_INDEX || !Engaged(pGeneral, kField))
			continue;
		const std::vector<Spot>& aSpots = kCache.Get(pGeneral);
		const Spot* pBest = NULL;
		int iBestScore = MIN_INT;
		for(size_t i = 0; i < aSpots.size(); i++)
		{
			const CvPlot* pPlot = aSpots[i].pPlot;
			if(!GeneralSafe(kPlayer, kField, pGeneral, pPlot, bFinal) && !(kField.bGeneralFirst && !bFinal && !IsFalling(kField, pPlot) && HasOwnRangedUnit(pPlot, kPlayer.GetID())))
				continue;
			const int iScore = GENERAL_COVER_VALUE * GeneralCover(kField, pGeneral, pPlot) + (HasOwnCombatUnit(pPlot, kPlayer.GetID(), pGeneral) ? GENERAL_STACK_VALUE : 0) + (pPlot == pGeneral->plot() ? 1 : 0);
			if(iScore > iBestScore)
			{
				iBestScore = iScore;
				pBest = &aSpots[i];
			}
		}
		if(pBest == NULL)
			continue;
		MoveTo(kPlayer, kCache, pGeneral, pBest->pPlot, "place general", iBestScore);
		if(bFinal && !pGeneral->isDelayedDeath())
			Finish(pGeneral);
	}
}

int HoldScore(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, const CvPlot* pCity, int iMovesLeft)
{
	const int iHit = WorstIncoming(kField, pUnit, pPlot, pPlot == pUnit->plot() ? 0 : -pUnit->fortifyModifier());
	int iScore = TerrainValue(pUnit, pPlot) - iHit;
	if(iHit < pUnit->GetCurrHitPoints())
		iScore += CLEAR_LIVE_VALUE;
	if(pUnit->IsCanAttackRanged() && CanStrikeFrom(pUnit, pPlot, pCity))
		iScore += IN_RANGE_VALUE + (iMovesLeft > 0 && !pUnit->isOutOfAttacks() ? IN_RANGE_VALUE / 2 : 0);
	return iScore;
}

bool PillageTraps(const Battlefield& kField, ReachCache& kCache, CvUnit* pUnit)
{
	const std::vector<Spot>& aSpots = kCache.Get(pUnit);
	const int iHP = pUnit->GetCurrHitPoints();
	const int iHeal = pUnit->hasHealOnPillage() ? pUnit->getDamage() : std::min(pUnit->getDamage(), GC.getPILLAGE_HEAL_AMOUNT());
	const int iCost = pUnit->hasFreePillageMove() ? 0 : GC.getMOVE_DENOMINATOR();
	int iBestNow = MAX_INT;
	int iBestAfter = MAX_INT;
	for(size_t i = 0; i < aSpots.size(); i++)
	{
		const CvPlot* pPlot = aSpots[i].pPlot;
		const int iWorst = WorstIncoming(kField, pUnit, pPlot, pPlot == pUnit->plot() ? 0 : -pUnit->fortifyModifier(), NULL);
		iBestNow = std::min(iBestNow, iWorst - iHP);
		if(aSpots[i].iMoves >= iCost)
			iBestAfter = std::min(iBestAfter, iWorst - iHP - iHeal);
	}
	return iBestAfter >= 0 && iBestNow < iBestAfter;
}

bool PillageFirst(CvPlayerAI& kPlayer, ReachCache& kCache, const Battlefield& kField, const std::vector<CvUnit*>& aUnits)
{
	if(!kField.bPillage)
		return false;
	bool bDone = false;
	for(size_t i = 0; i < aUnits.size(); i++)
	{
		CvUnit* pUnit = aUnits[i];
		CvPlot* pPlot = pUnit->plot();
		const bool bLux = kField.bPillageLux && !pUnit->isDelayedDeath() && MinorLuxury(kPlayer, pPlot);
		if(pUnit->isDelayedDeath() || pUnit->getDomainType() != DOMAIN_LAND || (pUnit->getDamage() < 25 && !bLux) || pPlot->getImprovementType() == NO_IMPROVEMENT || pPlot->IsImprovementPillaged())
			continue;
		if(!pPlot->isOwned() || !GET_TEAM(kPlayer.getTeam()).isAtWar(pPlot->getTeam()) || !pUnit->canPillage(pPlot))
			continue;
		if(!pUnit->hasFreePillageMove() && pUnit->getMoves() <= GC.getMOVE_DENOMINATOR())
			continue;
		if(kField.bPillageSafe && PillageTraps(kField, kCache, pUnit))
		{
			Log(kPlayer, "pillage skip", CvString::format("%s %d at %d:%d hp %d no safe spot after pillage", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pPlot->getX(), pPlot->getY(), pUnit->GetCurrHitPoints()), pUnit->getDamage());
			continue;
		}
		Log(kPlayer, bLux ? "pillage minor luxury" : "pillage", CvString::format("%s %d at %d:%d hp %d", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pPlot->getX(), pPlot->getY(), pUnit->GetCurrHitPoints()), pUnit->getDamage());
		kCache.Touch(pPlot);
		pUnit->PushMission(CvTypes::getMISSION_PILLAGE());
		bDone = true;
	}
	return bDone;
}

bool RotateWounded(CvPlayerAI& kPlayer, ReachCache& kCache, const Battlefield& kField)
{
	if(!kField.bRotateWounded)
		return false;
	bool bDone = false;
	int iLoop = 0;
	for(CvUnit* pWounded = kPlayer.firstUnit(&iLoop); pWounded != NULL; pWounded = kPlayer.nextUnit(&iLoop))
	{
		if(!Steerable(pWounded) || pWounded->getDomainType() != DOMAIN_LAND || pWounded->getDamage() == 0 || pWounded->plot()->isCity() || SoleDefender(kField, pWounded) || Survives(kField, pWounded, pWounded->plot()))
			continue;
		CvUnit* pBest = NULL;
		int iBestHP = 0;
		for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
		{
			CvPlot* pBehind = plotDirection(pWounded->getX(), pWounded->getY(), (DirectionTypes)iDir);
			for(int iU = 0; pBehind && iU < pBehind->getNumUnits(); iU++)
			{
				CvUnit* pFresh = pBehind->getUnitByIndex(iU);
				if(pFresh == NULL || pFresh->getOwner() != kPlayer.GetID() || !Steerable(pFresh) || pFresh->getDomainType() != DOMAIN_LAND || pBehind->isCity() || SoleDefender(kField, pFresh))
					continue;
				if(pFresh->GetCurrHitPoints() <= pWounded->GetCurrHitPoints() + 25 || pFresh->GetCurrHitPoints() <= iBestHP)
					continue;
				if(!pWounded->CanSwapWithUnitHere(*pBehind) || !Survives(kField, pFresh, pWounded->plot()) || !Survives(kField, pWounded, pBehind))
					continue;
				iBestHP = pFresh->GetCurrHitPoints();
				pBest = pFresh;
			}
		}
		if(pBest == NULL)
			continue;
		CvPlot* pFrom = pWounded->plot();
		CvPlot* pTo = pBest->plot();
		Log(kPlayer, "rotate", CvString::format("swap %s %d hp %d at %d:%d with %s %d hp %d at %d:%d", pWounded->getUnitInfo().GetType(), pWounded->GetID(), pWounded->GetCurrHitPoints(), pFrom->getX(), pFrom->getY(), pBest->getUnitInfo().GetType(), pBest->GetID(), pBest->GetCurrHitPoints(), pTo->getX(), pTo->getY()), pBest->GetCurrHitPoints() - pWounded->GetCurrHitPoints());
		kCache.Touch(pFrom);
		kCache.Touch(pTo);
		pWounded->PushMission(CvTypes::getMISSION_SWAP_UNITS(), pTo->getX(), pTo->getY());
		if(!pWounded->isDelayedDeath() && pWounded->plot() != pTo)
			Log(kPlayer, "move failed", CvString::format("rotate %s %d to %d:%d", pWounded->getUnitInfo().GetType(), pWounded->GetID(), pTo->getX(), pTo->getY()), 0);
		bDone = true;
	}
	return bDone;
}

bool ClearWay(CvPlayerAI& kPlayer, ReachCache& kCache, const Battlefield& kField)
{
	if(!kField.bAssault)
		return false;
	bool bDone = false;
	for(size_t iT = 0; iT < kField.aTargets.size(); iT++)
	{
		const Target& kTarget = kField.aTargets[iT];
		if(kTarget.pCity == NULL || !kTarget.bSiege)
			continue;
		const CvPlot* pCity = kTarget.pPlot;
		int iLoop = 0;
		for(CvUnit* pMelee = kPlayer.firstUnit(&iLoop); pMelee != NULL; pMelee = kPlayer.nextUnit(&iLoop))
		{
			if(!Steerable(pMelee) || pMelee->IsCanAttackRanged() || pMelee->isNoCapture() || !CanMelee(pMelee, kTarget) || SoleDefender(kField, pMelee) || HumanizedWar::CampaignGoal(kPlayer, pMelee) != pCity)
				continue;
			const int iDistance = Distance(pMelee->plot(), pCity);
			if(iDistance <= 1 || iDistance > CLEAR_RANGE)
				continue;
			const std::vector<Spot>& aSpots = kCache.Get(pMelee);
			bool bWall = false;
			for(size_t i = 0; i < aSpots.size() && !bWall; i++)
				bWall = Distance(aSpots[i].pPlot, pCity) == 1;
			if(bWall)
				continue;
			CvPlot* pStop = NULL;
			int iBestTurns = MAX_INT;
			for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
			{
				const CvPlot* pWall = plotDirection(pCity->getX(), pCity->getY(), (DirectionTypes)iDir);
				if(pWall == NULL || pWall->isImpassable() || pWall->isWater() || pWall->isVisibleEnemyUnit(kPlayer.GetID()))
					continue;
				int iTurns = 0;
				if(!pMelee->GeneratePath(pWall, MOVE_IGNORE_STACKING, false, &iTurns) || iTurns > 2 || iTurns >= iBestTurns)
					continue;
				CvPlot* pEnd = pMelee->GetPathEndTurnPlot();
				if(pEnd == NULL || pEnd == pMelee->plot())
					continue;
				iBestTurns = iTurns;
				pStop = pEnd;
			}
			if(pStop == NULL || pStop->isCity() || !HasOwnCombatUnit(pStop, kPlayer.GetID(), pMelee) || ClosedZone(kField, pStop) || IsFalling(kField, pStop) || !Survives(kField, pMelee, pStop))
				continue;
			CvUnit* pBlock = NULL;
			for(int iU = 0; iU < pStop->getNumUnits() && pBlock == NULL; iU++)
			{
				CvUnit* pHere = pStop->getUnitByIndex(iU);
				if(pHere && pHere != pMelee && pHere->getOwner() == kPlayer.GetID() && pHere->IsCombatUnit())
					pBlock = pHere;
			}
			if(pBlock == NULL || !Steerable(pBlock) || !(pBlock->IsCanAttackRanged() || pBlock->isNoCapture()) || SoleDefender(kField, pBlock))
				continue;
			const std::vector<Spot>& aAway = kCache.Get(pBlock);
			const Spot* pAway = NULL;
			int iAwayScore = MIN_INT;
			for(size_t i = 1; i < aAway.size(); i++)
			{
				const CvPlot* pPlot = aAway[i].pPlot;
				if(pPlot->isCity() || IsFalling(kField, pPlot) || ClosedZone(kField, pPlot))
					continue;
				const int iScore = HoldScore(kField, pBlock, pPlot, pCity, aAway[i].iMoves);
				if(iScore > iAwayScore)
				{
					iAwayScore = iScore;
					pAway = &aAway[i];
				}
			}
			bool bSwap = false;
			int iSwapScore = MIN_INT;
			if(!pMelee->plot()->isCity() && pMelee->CanSwapWithUnitHere(*pStop))
			{
				int iTurns = 0;
				int iLeft = 0;
				if(pBlock->GeneratePath(pMelee->plot(), MOVE_IGNORE_STACKING, false, &iTurns) && iTurns <= 1 && pBlock->GetPathNodeArray().size() > 0)
					iLeft = pBlock->GetPathNodeArray()[0].m_iData1;
				iSwapScore = HoldScore(kField, pBlock, pMelee->plot(), pCity, iLeft);
				bSwap = iSwapScore >= iAwayScore;
			}
			const CvPlot* pFrom = pMelee->plot();
			if(bSwap)
			{
				Log(kPlayer, "clear way", CvString::format("swap %s %d at %d:%d with %s %d at %d:%d for %d:%d turns %d score %d free %d", pMelee->getUnitInfo().GetType(), pMelee->GetID(), pFrom->getX(), pFrom->getY(), pBlock->getUnitInfo().GetType(), pBlock->GetID(), pStop->getX(), pStop->getY(), pCity->getX(), pCity->getY(), iBestTurns, iSwapScore, iAwayScore), iSwapScore);
				kCache.Touch(pFrom);
				kCache.Touch(pStop);
				pMelee->PushMission(CvTypes::getMISSION_SWAP_UNITS(), pStop->getX(), pStop->getY());
				if(!pMelee->isDelayedDeath() && pMelee->plot() != pStop)
					Log(kPlayer, "move failed", CvString::format("swap %s %d to %d:%d", pMelee->getUnitInfo().GetType(), pMelee->GetID(), pStop->getX(), pStop->getY()), 0);
				bDone = true;
			}
			else if(pAway)
			{
				Log(kPlayer, "clear way", CvString::format("free %s %d at %d:%d to %d:%d for %s %d from %d:%d to %d:%d turns %d score %d swap %d", pBlock->getUnitInfo().GetType(), pBlock->GetID(), pStop->getX(), pStop->getY(), pAway->pPlot->getX(), pAway->pPlot->getY(), pMelee->getUnitInfo().GetType(), pMelee->GetID(), pFrom->getX(), pFrom->getY(), pCity->getX(), pCity->getY(), iBestTurns, iAwayScore, iSwapScore), iAwayScore);
				MoveTo(kPlayer, kCache, pBlock, pAway->pPlot, "clear way", iAwayScore);
				if(!pBlock->isDelayedDeath() && pBlock->plot() != pStop && !pMelee->isDelayedDeath())
					MoveTo(kPlayer, kCache, pMelee, pStop, "clear way", iBestTurns);
				bDone = true;
			}
		}
	}
	return bDone;
}

int EnemiesReaching(const Battlefield& kField, const CvPlot* pPlot)
{
	int iCount = 0;
	for(size_t i = 0; i < kField.aEnemies.size(); i++)
	{
		const CvUnit* pEnemy = kField.aEnemies[i];
		if(!pEnemy->isDelayedDeath() && !pEnemy->IsCanAttackRanged() && Strikes(pEnemy, pPlot))
			iCount++;
	}
	return iCount;
}

void Evacuate(CvPlayerAI& kPlayer, ReachCache& kCache, Battlefield& kField)
{
	for(size_t iC = 0; iC < kField.aFalling.size(); iC++)
	{
		const CvPlot* pCity = kField.aFalling[iC];
		std::vector<CvUnit*> apHere;
		for(int iU = 0; iU < pCity->getNumUnits(); iU++)
		{
			CvUnit* pUnit = pCity->getUnitByIndex(iU);
			if(pUnit && pUnit->getOwner() == kPlayer.GetID() && !pUnit->isDelayedDeath() && !pUnit->TurnProcessed() && pUnit->canMove() && !Steerable(pUnit) && !pUnit->IsGreatGeneral() && !pUnit->IsGreatAdmiral() && pUnit->getDomainType() != DOMAIN_AIR)
				apHere.push_back(pUnit);
		}
		for(size_t iU = 0; iU < apHere.size(); iU++)
		{
			CvUnit* pUnit = apHere[iU];
			const std::vector<Spot>& aSpots = kCache.Get(pUnit);
			const Spot* pBest = NULL;
			bool bBestLives = false;
			int iBestHit = MAX_INT;
			for(size_t i = 0; i < aSpots.size(); i++)
			{
				if(IsFalling(kField, aSpots[i].pPlot) || aSpots[i].pPlot->isCity())
					continue;
				const int iHit = pUnit->IsCombatUnit() ? WorstIncoming(kField, pUnit, aSpots[i].pPlot, -pUnit->fortifyModifier()) : EnemiesReaching(kField, aSpots[i].pPlot);
				const bool bLives = pUnit->IsCombatUnit() ? iHit < pUnit->GetCurrHitPoints() : iHit == 0;
				if(bLives != bBestLives ? bLives : iHit < iBestHit)
				{
					pBest = &aSpots[i];
					bBestLives = bLives;
					iBestHit = iHit;
				}
			}
			if(pBest == NULL)
				continue;
			MoveTo(kPlayer, kCache, pUnit, pBest->pPlot, "evacuate", iBestHit);
			if(!pUnit->isDelayedDeath())
				Finish(pUnit);
		}
	}
}

bool HealSpot(CvPlayerAI& kPlayer, ReachCache& kCache, const Battlefield& kField, CvUnit* pUnit)
{
	const int iDamage = pUnit->getDamage();
	if(iDamage <= 0)
		return false;
	const int iHere = pUnit->healRate(pUnit->plot());
	const int iStay = iHere > 0 ? (iDamage + iHere - 1) / iHere : MAX_INT;
	const std::vector<Spot>& aSpots = kCache.Get(pUnit);
	const Spot* pBest = NULL;
	int iBest = iStay;
	for(size_t i = 1; i < aSpots.size(); i++)
	{
		const CvPlot* pPlot = aSpots[i].pPlot;
		if(IsFalling(kField, pPlot) || !Survives(kField, pUnit, pPlot, NULL) || Exposure(kField, pUnit, pPlot, pUnit->GetCurrHitPoints(), NULL) > 0)
			continue;
		if(kField.bAvoidMinor && MinorThreatens(kPlayer, kField, pPlot))
			continue;
		const int iRate = pUnit->healRate(pPlot);
		if(iRate <= 0)
			continue;
		const int iFirst = pUnit->isAlwaysHeal() ? iRate : 0;
		const int iTurns = 1 + (std::max(0, iDamage - iFirst) + iRate - 1) / iRate;
		if(iTurns < iBest)
		{
			iBest = iTurns;
			pBest = &aSpots[i];
		}
	}
	if(pBest == NULL)
		return false;
	Log(kPlayer, "heal spot", CvString::format("%s %d from %d:%d to %d:%d turns %d -> %d", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pUnit->getX(), pUnit->getY(), pBest->pPlot->getX(), pBest->pPlot->getY(), iStay == MAX_INT ? -1 : iStay, iBest), iStay == MAX_INT ? iBest : iStay - iBest);
	MoveTo(kPlayer, kCache, pUnit, pBest->pPlot, "heal spot", iBest);
	if(!pUnit->isDelayedDeath())
		Finish(pUnit);
	return true;
}

bool LoneCapturerHeals(const CvPlayer& kPlayer, const Battlefield& kField, const CvUnit* pUnit)
{
	if(!kField.bHealCapturer || !kField.bAssault || pUnit->isNoCapture() || pUnit->IsCanAttackRanged() || pUnit->getDamage() == 0)
		return false;
	const CvPlot* pGoal = HumanizedWar::CampaignGoal(kPlayer, pUnit);
	if(pGoal == NULL || pGoal->getPlotCity() == NULL || !HumanizedWar::IsCampaignTarget(kPlayer, pGoal))
		return false;
	for(size_t i = 0; i < kField.aOurs.size(); i++)
	{
		const CvUnit* pOther = kField.aOurs[i];
		if(pOther != pUnit && !pOther->isDelayedDeath() && !pOther->IsCanAttackRanged() && !pOther->isNoCapture() && pOther->getDomainType() == DOMAIN_LAND && Distance(pOther->plot(), pGoal) <= 4)
			return false;
	}
	int iLeast = MAX_INT;
	for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
	{
		const CvPlot* pWall = plotDirection(pGoal->getX(), pGoal->getY(), (DirectionTypes)iDir);
		if(pWall && !pWall->isWater() && !pWall->isImpassable())
			iLeast = std::min(iLeast, WorstIncoming(kField, pUnit, pWall, -pUnit->fortifyModifier()));
	}
	return iLeast >= pUnit->GetCurrHitPoints();
}

bool AllSeenAround(const CvPlayer& kPlayer, const CvPlot* pPlot)
{
	const int iRange = GC.getCITY_ATTACK_RANGE();
	for(int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for(int iDY = -iRange; iDY <= iRange; iDY++)
		{
			const CvPlot* pLoop = plotXYWithRangeCheck(pPlot->getX(), pPlot->getY(), iDX, iDY, iRange);
			if(pLoop && !pLoop->isVisible(kPlayer.getTeam()))
				return false;
		}
	}
	return true;
}

bool ScreenedFromCity(const CvCity* pCity, const CvPlot* pPlot)
{
	return Distance(pCity->plot(), pPlot) > 1 && !pCity->plot()->canSeePlot(pPlot, pCity->getTeam(), CityRange(pCity), NO_DIRECTION);
}

bool StepSafe(const CvPlayer& kPlayer, const CvUnit* pUnit, const CvPlot* pPlot)
{
	if(pPlot->isFriendlyCity(*pUnit, false))
		return true;
	const int iFortify = pPlot == pUnit->plot() ? 0 : -pUnit->fortifyModifier();
	int iUnits = 0;
	int iCity = 0;
	for(int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
	{
		CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || !IsEnemy(kPlayer, kOther.GetID()))
			continue;
		int iLoop = 0;
		for(CvCity* pCity = kOther.firstCity(&iLoop); pCity != NULL; pCity = kOther.nextCity(&iLoop))
		{
			if(!pCity->plot()->isRevealed(kPlayer.getTeam()) || !CityReaches(pCity, pPlot))
				continue;
			if(!ScreenedFromCity(pCity, pPlot))
				return false;
			if(CityShootsAt(pCity, pPlot))
				iCity = std::max(iCity, CityHit(pCity, pUnit, pPlot, iFortify, 0));
		}
		for(CvUnit* pEnemy = kOther.firstUnit(&iLoop); pEnemy != NULL; pEnemy = kOther.nextUnit(&iLoop))
		{
			if(!pEnemy->isDelayedDeath() && pEnemy->IsCanAttack() && Sees(kPlayer, pEnemy) && Strikes(pEnemy, pPlot))
				iUnits += EnemyHit(pEnemy, pUnit, pPlot, iFortify, 0);
		}
	}
	return (iUnits + iCity) * 2 < pUnit->GetCurrHitPoints();
}

bool CanLeaveSafely(const CvPlayer& kPlayer, const CvUnit* pUnit, const CvPlot* pFrom)
{
	for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
	{
		const CvPlot* pExit = plotDirection(pFrom->getX(), pFrom->getY(), (DirectionTypes)iDir);
		if(pExit == NULL || pExit->isWater() || pExit->isImpassable() || !pUnit->canEnterTerrain(*pExit) || pExit->isVisibleEnemyUnit(pUnit->getOwner()))
			continue;
		if((pExit->isCity() && pExit->getOwner() != pUnit->getOwner()) || HasOwnCombatUnit(pExit, pUnit->getOwner(), pUnit))
			continue;
		if(StepSafe(kPlayer, pUnit, pExit))
			return true;
	}
	return false;
}

void StepCapture(CvPlayerAI& kPlayer, ReachCache& kCache, CvUnit* pUnit, CvPlot* pPlot, int iValue)
{
	if(Distance(pUnit->plot(), pPlot) > 1)
	{
		CvPlot* pStep = NULL;
		int iStepMoves = 0;
		const std::vector<Spot>& aSpots = kCache.Get(pUnit);
		for(size_t i = 0; i < aSpots.size(); i++)
		{
			if(Distance(aSpots[i].pPlot, pPlot) == 1 && aSpots[i].iMoves > iStepMoves && StepSafe(kPlayer, pUnit, aSpots[i].pPlot))
			{
				pStep = aSpots[i].pPlot;
				iStepMoves = aSpots[i].iMoves;
			}
		}
		if(pStep == NULL)
		{
			Log(kPlayer, "capture skip", CvString::format("%s %d to %d:%d no safe step", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pPlot->getX(), pPlot->getY()), iValue);
			return;
		}
		MoveTo(kPlayer, kCache, pUnit, pStep, "capture approach", iValue);
		if(pUnit->isDelayedDeath() || pUnit->plot() != pStep || !pUnit->canMove())
			return;
	}
	int iTurns = 0;
	if(!pUnit->GeneratePath(pPlot, 0, false, &iTurns) || iTurns > 1 || pUnit->GetPathNodeArray().size() == 0)
		return;
	const int iLeft = pUnit->GetPathNodeArray()[0].m_iData1;
	const bool bStay = StepSafe(kPlayer, pUnit, pPlot);
	const bool bLeave = !bStay && iLeft > 0 && CanLeaveSafely(kPlayer, pUnit, pPlot);
	if(!bStay && !bLeave)
	{
		Log(kPlayer, "capture skip", CvString::format("%s %d to %d:%d unsafe after step", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pPlot->getX(), pPlot->getY()), iValue);
		return;
	}
	MoveTo(kPlayer, kCache, pUnit, pPlot, "capture civilian", iValue);
	if(bLeave && !pUnit->isDelayedDeath() && pUnit->plot() == pPlot && pUnit->canMove())
	{
		CvPlot* pExit = NULL;
		int iExitMoves = -1;
		const std::vector<Spot>& aExits = kCache.Get(pUnit);
		for(size_t i = 0; i < aExits.size(); i++)
		{
			if(aExits[i].pPlot != pPlot && aExits[i].iMoves > iExitMoves && StepSafe(kPlayer, pUnit, aExits[i].pPlot))
			{
				pExit = aExits[i].pPlot;
				iExitMoves = aExits[i].iMoves;
			}
		}
		if(pExit)
			MoveTo(kPlayer, kCache, pUnit, pExit, "capture leave", iValue);
	}
	if(!pUnit->isDelayedDeath())
		Finish(pUnit);
}

void CaptureCivilians(CvPlayerAI& kPlayer, ReachCache& kCache, const Battlefield& kField)
{
	if(!kField.bCaptureCivilians)
		return;
	for(int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
	{
		CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || !IsEnemy(kPlayer, kOther.GetID()))
			continue;
		int iLoop = 0;
		for(CvUnit* pCivilian = kOther.firstUnit(&iLoop); pCivilian != NULL; pCivilian = kOther.nextUnit(&iLoop))
		{
			if(pCivilian->isDelayedDeath() || pCivilian->IsCombatUnit() || pCivilian->getDomainType() != DOMAIN_LAND || !Sees(kPlayer, pCivilian))
				continue;
			CvPlot* pPlot = pCivilian->plot();
			if(pPlot->isCity() || pPlot->getBestDefender(kOther.GetID()).pointer() != NULL)
				continue;
			const bool bStep = kField.bCaptureStep && !AllSeenAround(kPlayer, pPlot);
			CvUnit* pBest = NULL;
			int iBest = MAX_INT;
			int iOur = 0;
			for(CvUnit* pUnit = kPlayer.firstUnit(&iOur); pUnit != NULL; pUnit = kPlayer.nextUnit(&iOur))
			{
				if(!Steerable(pUnit) || !pUnit->IsCombatUnit() || pUnit->getDomainType() != DOMAIN_LAND || SoleDefender(kField, pUnit) || Distance(pUnit->plot(), pPlot) > std::max(1, pUnit->baseMoves()))
					continue;
				int iTurns = 0;
				if(!pUnit->GeneratePath(pPlot, 0, false, &iTurns) || iTurns > 1 || (!bStep && !Survives(kField, pUnit, pPlot)))
					continue;
				if(UnitValue(pUnit) < iBest)
				{
					iBest = UnitValue(pUnit);
					pBest = pUnit;
				}
			}
			if(pBest == NULL)
				continue;
			if(bStep)
			{
				StepCapture(kPlayer, kCache, pBest, pPlot, iBest);
				continue;
			}
			MoveTo(kPlayer, kCache, pBest, pPlot, "capture civilian", iBest);
			if(!pBest->isDelayedDeath())
				Finish(pBest);
		}
	}
}

void Position(CvPlayerAI& kPlayer, ReachCache& kCache, Battlefield& kField)
{
	Evacuate(kPlayer, kCache, kField);
	Garrison(kPlayer, kCache, kField);
	std::vector<Spot> aSpots;
	std::set<int> aiHealing;
	int iHealLoop = 0;
	for(const CvUnit* pUnit = kPlayer.firstUnit(&iHealLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iHealLoop))
	{
		if(Steerable(pUnit) && Healing(kField, pUnit))
			aiHealing.insert(pUnit->GetID());
	}
	int iSpotLoop = 0;
	for(CvUnit* pUnit = kPlayer.firstUnit(&iSpotLoop); pUnit != NULL && kField.bHealSpot; pUnit = kPlayer.nextUnit(&iSpotLoop))
	{
		if(aiHealing.count(pUnit->GetID()) > 0 && Steerable(pUnit) && Engaged(pUnit, kField) && !SoleDefender(kField, pUnit) && HealSpot(kPlayer, kCache, kField, pUnit))
			Count(kField);
	}
	for(int iPass = 0; iPass < 5; iPass++)
	{
		int iLoop = 0;
		for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
		{
			if(!Steerable(pUnit) || !Engaged(pUnit, kField))
				continue;
			const bool bWounded = pUnit->GetCurrHitPoints() * 100 < pUnit->GetMaxHitPoints() * WOUNDED_PERCENT;
			const bool bRanged = pUnit->IsCanAttackRanged();
			const bool bMeleePass = iPass == 1 || iPass == 2;
			if((iPass == 0) != bWounded || (bMeleePass && bRanged) || (iPass >= 3 && !bRanged) || (iPass > 0 && (aiHealing.count(pUnit->GetID()) > 0) != (iPass == 2 || iPass == 4)))
				continue;
			if(SoleDefender(kField, pUnit))
			{
				Finish(pUnit);
				continue;
			}
			aSpots = kCache.Get(pUnit);
			if(iPass == 0 || (bMeleePass && LoneCapturerHeals(kPlayer, kField, pUnit)) || (kField.bDoomedFlee && StayDeath(kField, pUnit, aSpots) >= 100))
				Retreat(kPlayer, kCache, pUnit, aSpots, kField);
			else if(bMeleePass)
				PlaceMelee(kPlayer, kCache, pUnit, aSpots, kField);
			else
				PlaceRanged(kPlayer, kCache, pUnit, aSpots, kField);
			Count(kField);
		}
	}
}
}

bool HumanizedTactics::AvoidsFog(const CvUnit* pUnit, int iDestX, int iDestY, int iPathFlags)
{
	if(pUnit->isHuman() || !pUnit->IsCombatUnit() || pUnit->getDomainType() != DOMAIN_LAND || pUnit->AI_getUnitAIType() == UNITAI_EXPLORE || iDestX < 0 || iDestY < 0 || (iPathFlags & MOVE_MAXIMIZE_EXPLORE))
		return false;
	if(plotDistance(pUnit->getX(), pUnit->getY(), iDestX, iDestY) <= pUnit->baseMoves() + 1 || GET_TEAM(pUnit->getTeam()).getAtWarCount(true) == 0)
		return false;
	return s_abFogPath[pUnit->getOwner()];
}

int HumanizedTactics::FogPathCost(const CvPlot* pToPlot, TeamTypes eTeam, bool bEndTurn)
{
	int iCost = pToPlot->isVisible(eTeam) ? 0 : FOG_STEP_COST;
	if(bEndTurn)
	{
		for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
		{
			const CvPlot* pAdj = plotDirection(pToPlot->getX(), pToPlot->getY(), (DirectionTypes)iDir);
			if(pAdj && !pAdj->isWater() && !pAdj->isImpassable() && !pAdj->isVisible(eTeam))
				iCost += FOG_END_TURN_COST;
		}
	}
	return iCost;
}

int HumanizedTactics::SafeFirePositions(CvPlayerAI& kPlayer, const CvCity* pCity, const CvUnit* pSample, const CvPlot* pFrom, const std::vector<int>& aiRing)
{
	Battlefield kField;
	Collect(kPlayer, kField);
	kField.aGarrison.clear();
	const CvPlot* pCityPlot = pCity->plot();
	int iCount = 0;
	for(int iDX = -2; iDX <= 2; iDX++)
	{
		for(int iDY = -2; iDY <= 2; iDY++)
		{
			const CvPlot* pPlot = plotXYWithRangeCheck(pCity->getX(), pCity->getY(), iDX, iDY, 2);
			if(pPlot == NULL || plotDistance(pPlot->getX(), pPlot->getY(), pCity->getX(), pCity->getY()) != 2 || pPlot->isWater() || pPlot->isImpassable() || pPlot->isMountain() || pPlot->isCity())
				continue;
			if(!aiRing.empty() && !std::binary_search(aiRing.begin(), aiRing.end(), pPlot->GetPlotIndex()))
				continue;
			if(pPlot->isVisibleEnemyUnit(kPlayer.GetID()) || !pPlot->canSeePlot(pCityPlot, kPlayer.getTeam(), 2, NO_DIRECTION))
				continue;
			int iCities = 0;
			for(size_t i = 0; i < kField.aEnemyCities.size(); i++)
			{
				if(CityShootsAt(kField.aEnemyCities[i], pPlot))
					iCities++;
			}
			if(iCities >= 2)
				continue;
			if(WorstIncoming(kField, pSample, pPlot, -pSample->fortifyModifier(), pSample) >= pSample->GetMaxHitPoints())
				continue;
			const bool bBehind = pFrom && Distance(pPlot, pFrom) > Distance(pCityPlot, pFrom);
			bool bClear = pPlot->isVisible(kPlayer.getTeam());
			for(size_t i = 0; i < kField.aEnemies.size() && bClear && bBehind; i++)
				bClear = kField.aEnemies[i]->plot() == pCityPlot || Distance(kField.aEnemies[i]->plot(), pPlot) > 2;
			iCount += !bBehind || bClear ? 2 : 1;
		}
	}
	return iCount;
}

int HumanizedTactics::WoundedPercent()
{
	return WOUNDED_PERCENT;
}

void HumanizedTactics::LogForecast(CvPlayerAI& kPlayer)
{
	FILogFile* pLog = GC.getLogging() && GC.getAILogging() ? LOGFILEMGR.GetLog("HumanizedForecastLog.csv", FILogFile::kDontTimeStamp) : NULL;
	if(!pLog)
		return;
	Battlefield kField;
	EnemyReach kEnemyReach(kPlayer.GetID());
	EnemyReachScope kEnemyScope(&kEnemyReach);
	s_bForecastOnly = true;
	Collect(kPlayer, kField);
	s_bForecastOnly = false;
	CvString strSeen;
	for(size_t i = 0; i < kField.aEnemies.size(); i++)
		strSeen += CvString::format(" %d:%d:%d", (int)kField.aEnemies[i]->getOwner(), kField.aEnemies[i]->GetID(), kField.aEnemies[i]->plot()->GetPlotIndex());
	CvString strSeenLog;
	strSeenLog.Format("%03d, %d, seen,%s, memory %d", GC.getGame().getGameTurn(), (int)kPlayer.GetID(), strSeen.c_str(), (int)kPlayer.GetHumanizedTactics().m_aMemory.size());
	pLog->Msg(strSeenLog);
	for(size_t iU = 0; iU < kField.aOurs.size(); iU++)
	{
		const CvUnit* pUnit = kField.aOurs[iU];
		const CvPlot* pPlot = pUnit->plot();
		if(pUnit->isDelayedDeath() || pPlot->isFriendlyCity(*pUnit, false))
			continue;
		CvString strLog;
		strLog.Format("%03d, %d, %d, %s, %d, %d, %s", GC.getGame().getGameTurn(), (int)kPlayer.GetID(), pUnit->GetID(), pUnit->getUnitInfo().GetType(), pPlot->getX(), pPlot->getY(), ForecastText(kField, pUnit, pPlot).c_str());
		pLog->Msg(strLog);
	}
}

class FieldDanger : public HumanizedTactics::Danger
{
public:
	explicit FieldDanger(const Battlefield& kField) : m_kField(kField)
	{
	}
	virtual int Incoming(const CvUnit* pUnit, const CvPlot* pPlot) const
	{
		return WorstIncoming(m_kField, pUnit, pPlot, pPlot == pUnit->plot() ? 0 : -pUnit->fortifyModifier(), NULL);
	}
private:
	FieldDanger& operator=(const FieldDanger&);
	const Battlefield& m_kField;
};

void HumanizedTactics::Sweep(CvPlayerAI& kPlayer)
{
	static int s_aiTurn[MAX_PLAYERS] = {0};
	static std::set<int> s_aiMoved[MAX_PLAYERS];
	if(!HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_REPLY_SWEEP", kPlayer.GetID()) || kPlayer.hasBusyUnitOrCity())
		return;
	const int iTurn = GC.getGame().getGameTurn() + 1;
	if(s_aiTurn[kPlayer.GetID()] != iTurn)
	{
		s_aiTurn[kPlayer.GetID()] = iTurn;
		s_aiMoved[kPlayer.GetID()].clear();
	}
	Battlefield kField;
	ReachCache kCache;
	EnemyReach kEnemyReach(kPlayer.GetID());
	EnemyReachScope kEnemyScope(&kEnemyReach);
	Collect(kPlayer, kField);
	for(size_t iU = 0; iU < kField.aOurs.size(); iU++)
	{
		CvUnit* pUnit = kField.aOurs[iU];
		const UnitAITypes eAI = pUnit->AI_getUnitAIType();
		if(pUnit->isDelayedDeath() || !pUnit->canMove() || pUnit->IsBusy() || pUnit->getArmyID() != FFreeList::INVALID_INDEX || eAI == UNITAI_EXPLORE || eAI == UNITAI_EXPLORE_SEA || pUnit->plot()->isFriendlyCity(*pUnit, false) || s_aiMoved[kPlayer.GetID()].count(pUnit->GetID()) > 0)
			continue;
		const int iHP = pUnit->GetCurrHitPoints();
		if(DeathPercent(kField, pUnit, pUnit->plot(), iHP, 0) < 100)
			continue;
		const std::vector<Spot>& aSpots = kCache.Get(pUnit);
		const Spot* pBest = NULL;
		int iBest = MAX_INT;
		for(size_t i = 0; i < aSpots.size(); i++)
		{
			const CvPlot* pPlot = aSpots[i].pPlot;
			if(pPlot == pUnit->plot() || IsFalling(kField, pPlot) || DeathPercent(kField, pUnit, pPlot, iHP, -pUnit->fortifyModifier()) > 0)
				continue;
			const int iThreat = Threat(kField, pUnit, pPlot, iHP, NULL);
			if(iThreat < iBest)
			{
				iBest = iThreat;
				pBest = &aSpots[i];
			}
		}
		if(pBest == NULL)
			continue;
		s_aiMoved[kPlayer.GetID()].insert(pUnit->GetID());
		MoveTo(kPlayer, kCache, pUnit, pBest->pPlot, "sweep", iBest);
		if(!pUnit->isDelayedDeath())
			Finish(pUnit);
		Count(kField);
	}
}

void ScoutSafety(CvPlayerAI& kPlayer, ReachCache& kCache, const Battlefield& kField)
{
	int iLoop = 0;
	for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		const UnitAITypes eAI = pUnit->AI_getUnitAIType();
		if((eAI != UNITAI_EXPLORE && eAI != UNITAI_EXPLORE_SEA) || pUnit->getDamage() <= 0 || !pUnit->IsCombatUnit() || pUnit->TurnProcessed() || pUnit->isDelayedDeath() || !pUnit->canMove() || pUnit->isEmbarked())
			continue;
		const int iHP = pUnit->GetCurrHitPoints();
		const std::vector<Spot>& aSpots = kCache.Get(pUnit);
		bool bDeadly = false;
		const Spot* pBest = NULL;
		int iBest = MAX_INT;
		for(size_t i = 0; i < aSpots.size(); i++)
		{
			const CvPlot* pPlot = aSpots[i].pPlot;
			const int iHit = WorstIncoming(kField, pUnit, pPlot, pPlot == pUnit->plot() ? 0 : -pUnit->fortifyModifier());
			if(iHit >= iHP)
				bDeadly = true;
			if(iHit < iBest)
			{
				iBest = iHit;
				pBest = &aSpots[i];
			}
		}
		if(!bDeadly || pBest == NULL)
			continue;
		Log(kPlayer, "scout safe", CvString::format("%s %d from %d:%d to %d:%d hp %d incoming %d", pUnit->getUnitInfo().GetType(), pUnit->GetID(), pUnit->getX(), pUnit->getY(), pBest->pPlot->getX(), pBest->pPlot->getY(), iHP, iBest), iBest);
		MoveTo(kPlayer, kCache, pUnit, pBest->pPlot, "scout safe", iBest);
		if(!pUnit->isDelayedDeath())
			Finish(pUnit);
	}
}

bool HumanizedTactics::Update(CvPlayerAI& kPlayer)
{
	HumanizedExplore::TurnStart(kPlayer);
	s_abFogPath[kPlayer.GetID()] = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_FOG_PATH", kPlayer.GetID());
	s_abLandStep[kPlayer.GetID()] = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_LAND_STEP", kPlayer.GetID());
	Battlefield kField;
	ReachCache kCache;
	EnemyReach kEnemyReach(kPlayer.GetID());
	EnemyReachScope kEnemyScope(&kEnemyReach);
	std::vector<CvUnit*> aUnits;
	std::vector< std::vector<Spot> > aUnitSpots;
	const CvPlot* pLoggedHex = NULL;
	const CvUnit* pLoggedUnit = NULL;
	for(int iAction = 0; iAction < MAX_ACTIONS; iAction++)
	{
		Collect(kPlayer, kField);
		if(kField.aTargets.empty())
			break;
		Zones(kPlayer, kCache, kField, false);
		FallingCities(kPlayer, kField, false);
		aUnits.clear();
		int iLoop = 0;
		for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
		{
			if(Usable(pUnit) && Engaged(pUnit, kField))
				aUnits.push_back(pUnit);
		}
		aUnitSpots.resize(aUnits.size());
		for(size_t iU = 0; iU < aUnits.size(); iU++)
			aUnitSpots[iU] = kCache.Get(aUnits[iU]);
		Potential(kPlayer, kField, aUnits, aUnitSpots);
		CapturePlan kPlan;
		if(PlanCapture(kField, aUnits, aUnitSpots, kPlan) && (kPlan.pHex != pLoggedHex || kPlan.pUnit != pLoggedUnit))
		{
			pLoggedHex = kPlan.pHex;
			pLoggedUnit = kPlan.pUnit;
			Log(kPlayer, "capture plan", CvString::format("%s %d to %d:%d at %d:%d volley %d after %d dealt %d", kPlan.pUnit->getUnitInfo().GetType(), kPlan.pUnit->GetID(), kPlan.pHex->getX(), kPlan.pHex->getY(), kPlan.pCity->getX(), kPlan.pCity->getY(), kPlan.iVolley, kPlan.iAfter, kPlan.iDealt), kPlan.iDealt - kPlan.iAfter);
		}
		if(iAction == 0)
		{
			std::vector<CvUnit*> aSnapUnits(aUnits);
			std::vector< std::vector<Spot> > aSnapSpots(aUnitSpots);
			int iSnapLoop = 0;
			for(CvUnit* pUnit = kPlayer.firstUnit(&iSnapLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iSnapLoop))
			{
				if(!ExploringSoldier(pUnit) || std::find(aUnits.begin(), aUnits.end(), pUnit) != aUnits.end() || pUnit->TurnProcessed() || pUnit->isDelayedDeath() || !pUnit->canMove() || pUnit->isEmbarked() || !Engaged(pUnit, kField))
					continue;
				aSnapUnits.push_back(pUnit);
				aSnapSpots.push_back(std::vector<Spot>());
				Reach(pUnit, aSnapSpots.back());
			}
			for(CvUnit* pUnit = kPlayer.firstUnit(&iSnapLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iSnapLoop))
			{
				if(!pUnit->isEmbarked() || pUnit->getDomainType() != DOMAIN_LAND || !pUnit->IsCombatUnit() || pUnit->TurnProcessed() || pUnit->isDelayedDeath() || !pUnit->canMove() || std::find(aSnapUnits.begin(), aSnapUnits.end(), pUnit) != aSnapUnits.end() || !Engaged(pUnit, kField))
					continue;
				aSnapUnits.push_back(pUnit);
				aSnapSpots.push_back(std::vector<Spot>());
				Reach(pUnit, aSnapSpots.back(), true);
			}
			for(CvUnit* pUnit = kPlayer.firstUnit(&iSnapLoop); pUnit != NULL && HumanizedJournal::IsEnabled(); pUnit = kPlayer.nextUnit(&iSnapLoop))
			{
				if(pUnit->TurnProcessed() || pUnit->isDelayedDeath() || !pUnit->canMove() || pUnit->getDomainType() == DOMAIN_AIR || std::find(aSnapUnits.begin(), aSnapUnits.end(), pUnit) != aSnapUnits.end() || !Engaged(pUnit, kField))
					continue;
				aSnapUnits.push_back(pUnit);
				aSnapSpots.push_back(std::vector<Spot>());
				Reach(pUnit, aSnapSpots.back(), pUnit->isEmbarked());
			}
			for(size_t iS = 0; iS < aSnapUnits.size(); iS++)
			{
				CvUnit* pUnit = aSnapUnits[iS];
				if(pUnit->getDomainType() == DOMAIN_LAND && !pUnit->isEmbarked() && pUnit->CanEverEmbark() && GET_TEAM(pUnit->getTeam()).canEmbark())
					Reach(pUnit, aSnapSpots[iS], true);
			}
			Snapshot(kPlayer, kField, aSnapUnits, aSnapSpots);
			PlaceGenerals(kPlayer, kCache, kField, false);
			const bool bPillaged = PillageFirst(kPlayer, kCache, kField, aUnits);
			const bool bRotated = RotateWounded(kPlayer, kCache, kField);
			if(ClearWay(kPlayer, kCache, kField) || bPillaged || bRotated)
				continue;
		}
		Action kBest = {ACT_NONE, -1, NULL, NULL, NULL, 0, 0, 0};
		CityStrikes(kPlayer, kField, kBest);
		for(size_t iU = 0; iU < aUnits.size(); iU++)
			UnitAttacks(aUnits[iU], aUnitSpots[iU], kField, kBest, kPlan);
		RoomForCapture(kPlayer, kField, aUnits, aUnitSpots, kBest, kPlan);
		RoomForShot(kField, aUnits, aUnitSpots, kBest, kPlan);
		if(kBest.eType == ACT_NONE)
			break;
		Execute(kPlayer, kCache, kBest);
		if(kBest.eType == ACT_RANGED || kBest.eType == ACT_MELEE || kBest.eType == ACT_LAST_STRIKE)
		{
			const CvUnit* pActor = kPlayer.getUnit(kBest.iUnitID);
			if(pActor)
				LogDecision(kPlayer, kField, pActor, pActor->plot(), kBest.eType == ACT_RANGED ? "ranged" : (kBest.eType == ACT_MELEE ? "melee" : "last strike"));
		}
		if(kPlayer.hasBusyUnitOrCity())
			return true;
	}
	Collect(kPlayer, kField);
	if(!kField.aTargets.empty())
	{
		Zones(kPlayer, kCache, kField, true);
		FallingCities(kPlayer, kField, true);
		CaptureCivilians(kPlayer, kCache, kField);
		Position(kPlayer, kCache, kField);
		PlaceGenerals(kPlayer, kCache, kField, true);
	}
	March(kPlayer, kCache);
	CampHunt(kPlayer, kCache);
	if(kField.bScoutSafe)
		ScoutSafety(kPlayer, kCache, kField);
	const FieldDanger kDanger(kField);
	HumanizedExplore::Update(kPlayer, kDanger);
	return kPlayer.hasBusyUnitOrCity();
}

void CvHumanizedTacticsState::Reset()
{
	m_aMemory.clear();
}

void CvHumanizedTacticsState::Read(FDataStream& kStream)
{
	Reset();
	int iVersion = 0;
	kStream >> iVersion;
	int iCount = 0;
	kStream >> iCount;
	for(int i = 0; i < iCount; i++)
	{
		HumanizedMemo kMemo = {0, 0, 0, 0, 0, 0};
		kStream >> kMemo.iOwner;
		kStream >> kMemo.iUnit;
		kStream >> kMemo.iType;
		kStream >> kMemo.iPlot;
		kStream >> kMemo.iDamage;
		kStream >> kMemo.iTurn;
		m_aMemory.push_back(kMemo);
	}
}

void CvHumanizedTacticsState::Write(FDataStream& kStream) const
{
	kStream << TACTICS_STATE_VERSION;
	kStream << (int)m_aMemory.size();
	for(size_t i = 0; i < m_aMemory.size(); i++)
	{
		const HumanizedMemo& kMemo = m_aMemory[i];
		kStream << kMemo.iOwner;
		kStream << kMemo.iUnit;
		kStream << kMemo.iType;
		kStream << kMemo.iPlot;
		kStream << kMemo.iDamage;
		kStream << kMemo.iTurn;
	}
}
