#include "CvGameCoreDLLPCH.h"
#include "CvPlayerAI.h"
#include "CvGameCoreUtils.h"
#include "CvTypes.h"
#include "HumanizedJournal.h"
#include "HumanizedTactics.h"
#include "LintFree.h"

namespace
{
const int ENGAGE_RANGE = 6;
const int MAX_ACTIONS = 96;
const int WOUNDED_PERCENT = 40;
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

enum ActionType
{
	ACT_NONE,
	ACT_CITY_STRIKE,
	ACT_RANGED,
	ACT_MELEE,
};

struct Target
{
	CvPlot* pPlot;
	CvUnit* pUnit;
	CvCity* pCity;
	int iPotential;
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
};

struct Battlefield
{
	std::vector<Target> aTargets;
	std::vector<CvUnit*> aEnemies;
	std::vector<CvCity*> aEnemyCities;
	std::vector<CvUnit*> aOurs;
	std::vector<int> aEnemyCount;
	std::vector<int> aCityCount;
	int iRisk;
	bool bAssault;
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

bool EnemyReaches(const CvUnit* pEnemy, const CvPlot* pPlot)
{
	const int iDistance = Distance(pEnemy->plot(), pPlot);
	if(pEnemy->IsCanAttackRanged())
		return iDistance <= pEnemy->GetRange() + std::max(0, pEnemy->baseMoves() - 1);
	if(pEnemy->getDomainType() == DOMAIN_SEA)
		return pPlot->isWater() && iDistance <= pEnemy->baseMoves() + 1;
	return pEnemy->getDomainType() == DOMAIN_LAND && !pPlot->isWater() && pEnemy->getArea() == pPlot->getArea() && iDistance <= pEnemy->baseMoves() + 1;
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

bool Usable(const CvUnit* pUnit)
{
	return !pUnit->TurnProcessed() && !pUnit->isDelayedDeath() && pUnit->canMove() && (pUnit->getDomainType() == DOMAIN_SEA || (pUnit->getDomainType() == DOMAIN_LAND && !pUnit->isEmbarked())) &&
		(pUnit->IsCombatUnit() || pUnit->IsCanAttackRanged()) && pUnit->getArmyID() == FFreeList::INVALID_INDEX &&
		pUnit->AI_getUnitAIType() != UNITAI_EXPLORE && pUnit->AI_getUnitAIType() != UNITAI_EXPLORE_SEA && pUnit->AI_getUnitAIType() != UNITAI_UNKNOWN;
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

void Count(Battlefield& kField)
{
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
			if(CityReaches(kField.aEnemyCities[i], pOur->plot()))
				kField.aCityCount[i]++;
		}
	}
}

void Collect(CvPlayerAI& kPlayer, Battlefield& kField)
{
	kField.aTargets.clear();
	kField.aEnemies.clear();
	kField.aEnemyCities.clear();
	kField.aOurs.clear();
	kField.bAssault = HumanizedWar::IsAssault(kPlayer);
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
			Target kTarget = {pCity->plot(), NULL, pCity, 0, false, false, HumanizedWar::IsCampaignTarget(kPlayer, pCity->plot())};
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
			Target kTarget = {pUnit->plot(), pUnit, NULL, 0, false, false, false};
			kField.aTargets.push_back(kTarget);
		}
	}
	const ImprovementTypes eCamp = (ImprovementTypes)GC.getBARBARIAN_CAMP_IMPROVEMENT();
	for(int iPlot = 0; iPlot < GC.getMap().numPlots() && eCamp != NO_IMPROVEMENT; iPlot++)
	{
		CvPlot* pPlot = GC.getMap().plotByIndexUnchecked(iPlot);
		if(pPlot->getRevealedImprovementType(eTeam) != eCamp || !pPlot->isVisible(eTeam) || pPlot->getNumUnits() > 0)
			continue;
		Target kTarget = {pPlot, NULL, NULL, 0, false, true, false};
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
	Count(kField);
}

int MeleeThreatDamage(const CvUnit* pEnemy, const CvUnit* pUnit, const CvPlot* pPlot)
{
	const int iAttack = pEnemy->GetMaxAttackStrength(NULL, pPlot, pUnit);
	const int iDefense = pUnit->GetMaxDefenseStrength(pPlot, pEnemy);
	return pEnemy->getCombatDamage(iAttack, iDefense, pEnemy->getDamage(), false, false, false);
}

int Threat(const Battlefield& kField, const CvUnit* pUnit, const CvPlot* pPlot, int iHP, const CvUnit* pIgnore)
{
	if(pPlot->isFriendlyCity(*pUnit, false))
		return 0;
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
		if(!CityReaches(pCity, pPlot))
			continue;
		const int iHit = pCity->rangeCombatDamage(pUnit, NULL, false);
		const int iShare = std::max(1, kField.aCityCount[i] + (CityReaches(pCity, pUnit->plot()) ? 0 : 1));
		iDamage += iHit >= iHP ? iHit : iHit / iShare;
	}
	return iDamage;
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

void Reach(CvUnit* pUnit, std::vector<Spot>& aSpots)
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
			if(pPlot == NULL || pPlot == pUnit->plot() || pPlot->isImpassable() || (bSea ? !pPlot->isWater() && !(pPlot->isCity() && pPlot->getOwner() == eOwner) : pPlot->isWater()))
				continue;
			if(pPlot->isCity() && pPlot->getOwner() != eOwner)
				continue;
			if(pPlot->isVisibleEnemyUnit(eOwner) || HasOwnCombatUnit(pPlot, eOwner, pUnit))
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

bool CanStrikeFrom(const CvUnit* pUnit, const CvPlot* pFrom, const CvPlot* pTarget)
{
	if(Distance(pFrom, pTarget) > pUnit->GetRange() || (pUnit->getUnitInfo().IsRangeAttackOnlyInDomain() && !pTarget->isWater()))
		return false;
	if(!pTarget->isVisible(pUnit->getTeam()))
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
			Action kAction = {ACT_CITY_STRIKE, -1, pCity, pCity->plot(), kTarget.pPlot, iDealt, 0, DamageValue(kTarget, iDealt, false, bKill) + 1};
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

void UnitAttacks(CvUnit* pUnit, const std::vector<Spot>& aSpots, const Battlefield& kField, Action& kBest)
{
	if(pUnit->isOutOfAttacks())
		return;
	const int iHP = pUnit->GetCurrHitPoints();
	const bool bSole = SoleDefender(pUnit);
	const int iFlee = BestExposure(kField, pUnit, aSpots);
	const int iBase = iHP * 100 < pUnit->GetMaxHitPoints() * FIGHT_PERCENT ? iFlee : Exposure(kField, pUnit, pUnit->plot(), iHP, NULL);
	if(pUnit->IsCanAttackRanged())
	{
		for(size_t iS = 0; iS < aSpots.size(); iS++)
		{
			const Spot& kSpot = aSpots[iS];
			if(!CanShootFrom(pUnit, kSpot) || (bSole && kSpot.pPlot != pUnit->plot()))
				continue;
			for(size_t iT = 0; iT < kField.aTargets.size(); iT++)
			{
				const Target& kTarget = kField.aTargets[iT];
				if(kTarget.bCamp || OutOfReach(pUnit, kTarget) || !CanStrikeFrom(pUnit, kSpot.pPlot, kTarget.pPlot))
					continue;
				if(kTarget.bSiege && !kField.bAssault && CityReaches(kTarget.pCity, kSpot.pPlot))
					continue;
				const int iDealt = RangedDamage(pUnit, kTarget);
				if(iDealt <= 0)
					continue;
				bool bKill = false;
				const int iValue = DamageValue(kTarget, iDealt, false, bKill);
				const int iAfter = pUnit->canMoveAfterAttacking() ? iFlee : Exposure(kField, pUnit, kSpot.pPlot, iHP, KilledBy(kTarget, bKill));
				Action kAction = {ACT_RANGED, pUnit->GetID(), NULL, kSpot.pPlot, kTarget.pPlot, iDealt, 0, iValue - (iAfter - iBase)};
				Consider(kBest, kAction);
			}
		}
		return;
	}
	if(bSole)
		return;
	const int iOurValue = UnitValue(pUnit);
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
			int iDealt = 0;
			int iTaken = 0;
			MeleeOutcome(pUnit, kSpot.pPlot, kTarget, iDealt, iTaken);
			const int iHPLeft = pUnit->GetCurrHitPoints() - iTaken;
			if(iHPLeft <= 0 || (kTarget.bSiege && !kField.bAssault && iDealt < TargetLeft(kTarget)))
				continue;
			bool bKill = false;
			int iValue = DamageValue(kTarget, iDealt, true, bKill, pUnit);
			iValue -= iOurValue * iTaken / pUnit->GetMaxHitPoints();
			const CvPlot* pEnd = (bKill && (kTarget.pCity || kTarget.pPlot->getNumUnits() <= 1)) ? kTarget.pPlot : kSpot.pPlot;
			iValue -= Exposure(kField, pUnit, pEnd, iHPLeft, KilledBy(kTarget, bKill)) - iBase;
			Action kAction = {ACT_MELEE, pUnit->GetID(), NULL, kSpot.pPlot, kTarget.pPlot, iDealt, iTaken, iValue};
			Consider(kBest, kAction);
		}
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
		return;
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
	const char* aszNames[] = {"none", "city strike", "ranged", "melee"};
	Log(kPlayer, aszNames[kAction.eType], Describe(kPlayer, kAction), kAction.iValue);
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
		if(HumanizedWar::LandDefenders(pCity->plot(), kPlayer.GetID()) > 0)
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
			if(!Usable(pUnit) || pUnit->getDomainType() != DOMAIN_LAND || SoleDefender(pUnit) || Distance(pUnit->plot(), pCity->plot()) > 4)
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
		HumanizedWar::PathTurns(pUnit, pGoal, &pStep);
	return pStep;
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
			return STAGE_PULL * abs(iDistance - (pGoal->getPlotCity() ? CityRange(pGoal->getPlotCity()) + 1 : STAGE_STAND));
		const CvCity* pCity = pGoal->getPlotCity();
		const bool bLow = pCity && pCity->getDamage() * 2 >= pCity->GetMaxHitPoints();
		const int iStand = pUnit->IsCanAttackRanged() ? std::max(1, pUnit->GetRange()) : ((bLow || pUnit->IsCityAttackOnly()) ? 1 : 2);
		return CAMPAIGN_PULL * std::max(0, iDistance - iStand);
	}
	return APPROACH_COST * NearestTarget(pPlot, kField);
}

bool InRangeOfTarget(const CvUnit* pUnit, const CvPlot* pPlot, const Battlefield& kField)
{
	for(size_t i = 0; i < kField.aTargets.size(); i++)
	{
		const Target& kTarget = kField.aTargets[i];
		if(kTarget.bCamp || (kTarget.bSiege && !kField.bAssault && CityReaches(kTarget.pCity, pPlot)))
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

void Retreat(CvPlayerAI& kPlayer, ReachCache& kCache, CvUnit* pUnit, const std::vector<Spot>& aSpots, const Battlefield& kField)
{
	const int iHP = pUnit->GetCurrHitPoints();
	const int iHere = Threat(kField, pUnit, pUnit->plot(), iHP, NULL);
	const Spot* pBest = NULL;
	int iBestThreat = iHere;
	for(size_t i = 1; i < aSpots.size() && iHere > 0; i++)
	{
		const int iThreat = Threat(kField, pUnit, aSpots[i].pPlot, iHP, NULL);
		if(iThreat < iBestThreat || (iThreat == iBestThreat && pBest && aSpots[i].pPlot->getOwner() == kPlayer.GetID() && pBest->pPlot->getOwner() != kPlayer.GetID()))
		{
			iBestThreat = iThreat;
			pBest = &aSpots[i];
		}
	}
	if(pBest)
		MoveTo(kPlayer, kCache, pUnit, pBest->pPlot, "retreat", iHere - iBestThreat);
	if(!pUnit->isDelayedDeath())
		Finish(pUnit);
}

void PlaceMelee(CvPlayerAI& kPlayer, ReachCache& kCache, CvUnit* pUnit, const std::vector<Spot>& aSpots, const Battlefield& kField)
{
	const CvPlot* pStep = CampaignStep(kPlayer, pUnit);
	const Spot* pBest = NULL;
	int iBestScore = MIN_INT;
	for(size_t i = 0; i < aSpots.size(); i++)
	{
		const Spot& kSpot = aSpots[i];
		const int iScore = -Exposure(kField, pUnit, kSpot.pPlot, pUnit->GetCurrHitPoints(), NULL) - ApproachCost(kPlayer, pUnit, kSpot.pPlot, kField, pStep) + SCREEN_VALUE * RangedNear(kPlayer, kSpot.pPlot);
		if(iScore > iBestScore)
		{
			iBestScore = iScore;
			pBest = &kSpot;
		}
	}
	if(pBest)
		MoveTo(kPlayer, kCache, pUnit, pBest->pPlot, "place melee", iBestScore);
	if(!pUnit->isDelayedDeath())
		Finish(pUnit);
}

void PlaceRanged(CvPlayerAI& kPlayer, ReachCache& kCache, CvUnit* pUnit, const std::vector<Spot>& aSpots, const Battlefield& kField)
{
	const bool bSiege = pUnit->isMustSetUpToRangedAttack();
	const int iDenominator = GC.getMOVE_DENOMINATOR();
	const CvPlot* pGoal = HumanizedWar::CampaignGoal(kPlayer, pUnit);
	const bool bAssault = pGoal && kField.bAssault && HumanizedWar::IsCampaignTarget(kPlayer, pGoal);
	const CvPlot* pStep = CampaignStep(kPlayer, pUnit);
	const Spot* pBest = NULL;
	int iBestScore = MIN_INT;
	for(size_t i = 0; i < aSpots.size(); i++)
	{
		const Spot& kSpot = aSpots[i];
		int iScore = -Exposure(kField, pUnit, kSpot.pPlot, pUnit->GetCurrHitPoints(), NULL);
		if(bAssault ? CanStrikeFrom(pUnit, kSpot.pPlot, pGoal) : InRangeOfTarget(pUnit, kSpot.pPlot, kField))
			iScore += (bAssault ? ASSAULT_VALUE : 0) + ((bSiege && kSpot.iMoves >= iDenominator) ? SIEGE_READY_VALUE : IN_RANGE_VALUE);
		else
			iScore -= ApproachCost(kPlayer, pUnit, kSpot.pPlot, kField, pStep);
		if(iScore > iBestScore)
		{
			iBestScore = iScore;
			pBest = &kSpot;
		}
	}
	if(pBest)
		MoveTo(kPlayer, kCache, pUnit, pBest->pPlot, "place ranged", iBestScore);
	if(pUnit->isDelayedDeath())
		return;
	if(bSiege && !pUnit->isSetUpForRangedAttack() && pUnit->getMoves() >= iDenominator && InRangeOfTarget(pUnit, pUnit->plot(), kField))
		pUnit->PushMission(CvTypes::getMISSION_SET_UP_FOR_RANGED_ATTACK());
	Finish(pUnit);
}

void March(CvPlayerAI& kPlayer, ReachCache& kCache)
{
	std::vector<Spot> aSpots;
	int iLoop = 0;
	for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(!Usable(pUnit))
			continue;
		const CvPlot* pGoal = HumanizedWar::CampaignGoal(kPlayer, pUnit);
		if(pGoal == NULL)
			continue;
		if(SoleDefender(pUnit) || Distance(pUnit->plot(), pGoal) <= MARCH_STOP)
		{
			Finish(pUnit);
			continue;
		}
		const CvPlot* pStep = NULL;
		HumanizedWar::PathTurns(pUnit, pGoal, &pStep);
		aSpots = kCache.Get(pUnit);
		const Spot* pBest = NULL;
		int iBest = pStep ? Distance(pUnit->plot(), pStep) * 10 + Distance(pUnit->plot(), pGoal) : Distance(pUnit->plot(), pGoal) * 10;
		for(size_t i = 1; i < aSpots.size(); i++)
		{
			if(aSpots[i].pPlot->isCity() && aSpots[i].pPlot != pGoal && aSpots[i].pPlot->getOwner() != kPlayer.GetID())
				continue;
			const int iScore = pStep ? Distance(aSpots[i].pPlot, pStep) * 10 + Distance(aSpots[i].pPlot, pGoal) : Distance(aSpots[i].pPlot, pGoal) * 10;
			if(iScore < iBest && Distance(aSpots[i].pPlot, pGoal) >= (HumanizedWar::IsCampaignTarget(kPlayer, pGoal) ? MARCH_STOP : 0))
			{
				iBest = iScore;
				pBest = &aSpots[i];
			}
		}
		if(pBest)
			MoveTo(kPlayer, kCache, pUnit, pBest->pPlot, "march", Distance(pBest->pPlot, pGoal));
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
				if(!Usable(pUnit) || pUnit->getDomainType() != DOMAIN_LAND || pUnit->IsCanAttackRanged() || !pUnit->IsCanAttack() || SoleDefender(pUnit))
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

void Position(CvPlayerAI& kPlayer, ReachCache& kCache, Battlefield& kField)
{
	Garrison(kPlayer, kCache, kField);
	std::vector<Spot> aSpots;
	for(int iPass = 0; iPass < 3; iPass++)
	{
		int iLoop = 0;
		for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
		{
			if(!Usable(pUnit) || !Engaged(pUnit, kField))
				continue;
			const bool bWounded = pUnit->GetCurrHitPoints() * 100 < pUnit->GetMaxHitPoints() * WOUNDED_PERCENT;
			const bool bRanged = pUnit->IsCanAttackRanged();
			if((iPass == 0) != bWounded || (iPass == 1 && bRanged) || (iPass == 2 && !bRanged))
				continue;
			if(SoleDefender(pUnit))
			{
				Finish(pUnit);
				continue;
			}
			aSpots = kCache.Get(pUnit);
			if(iPass == 0)
				Retreat(kPlayer, kCache, pUnit, aSpots, kField);
			else if(iPass == 1)
				PlaceMelee(kPlayer, kCache, pUnit, aSpots, kField);
			else
				PlaceRanged(kPlayer, kCache, pUnit, aSpots, kField);
			Count(kField);
		}
	}
}
}

int HumanizedTactics::WoundedPercent()
{
	return WOUNDED_PERCENT;
}

bool HumanizedTactics::Update(CvPlayerAI& kPlayer)
{
	Battlefield kField;
	ReachCache kCache;
	std::vector<CvUnit*> aUnits;
	std::vector< std::vector<Spot> > aUnitSpots;
	for(int iAction = 0; iAction < MAX_ACTIONS; iAction++)
	{
		Collect(kPlayer, kField);
		if(kField.aTargets.empty())
			break;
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
		Action kBest = {ACT_NONE, -1, NULL, NULL, NULL, 0, 0, 0};
		CityStrikes(kPlayer, kField, kBest);
		for(size_t iU = 0; iU < aUnits.size(); iU++)
			UnitAttacks(aUnits[iU], aUnitSpots[iU], kField, kBest);
		if(kBest.eType == ACT_NONE)
			break;
		Execute(kPlayer, kCache, kBest);
		if(kPlayer.hasBusyUnitOrCity())
			return true;
	}
	Collect(kPlayer, kField);
	if(!kField.aTargets.empty())
		Position(kPlayer, kCache, kField);
	March(kPlayer, kCache);
	CampHunt(kPlayer, kCache);
	return kPlayer.hasBusyUnitOrCity();
}
