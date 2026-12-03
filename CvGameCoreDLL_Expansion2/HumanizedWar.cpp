#include "CvGameCoreDLLPCH.h"
#include "CvGameCoreUtils.h"
#include "CvAIOperation.h"
#include "HumanizedEconomy.h"
#include "HumanizedJournal.h"
#include "HumanizedWar.h"
#include "LintFree.h"

namespace
{
const int WAR_STATE_VERSION = 4;
const int THREAT_RANGE = 6;
const int THREAT_MARGIN_PERCENT = 120;
const int RANGED_SHARE_PERCENT = 50;
const int UPKEEP_CAP = 15;
const int UPKEEP_CAP_THREAT = 35;
const int UNIQUE_UNIT_PERCENT = 125;
const int BORDER_CITY_RANGE = 8;
const int CAMPAIGN_RANGE = 12;
const int CAMPAIGN_UNIT_RANGE = 15;
const int GATHER_RANGE = 3;
const int GATHER_PERCENT = 70;
const int GATHER_TURNS = 8;
const int STAGE_RANGE = 4;
const int STAGE_PERCENT = 70;
const int STAGE_TURNS = 8;
const int VOLLEY_TURNS = 4;
const int MELEE_VOLLEY_PERCENT = 50;
const int ASSAULT_TURNS = 12;
const int MOBILIZE_TURNS = 15;
const int MOBILIZE_CITIES = 2;
const int MOBILIZE_COOLDOWN = 10;
const int NAVAL_RANGE = 15;
const int NAVAL_UNIT_RANGE = 20;
const int NAVY_BASE = 3;
const int NAVY_MAX = 8;
const int SEA_DISTANCE_PENALTY = 4;
const int CAMPAIGN_MIN_SHIPS = 4;
const int CAMPAIGN_MIN_RANGED_SHIPS = 2;
const int SEA_SCOUT_MAX_COST = 150;
const int SEA_SCOUT_INTERVAL = 25;
const int SHIP_PATH_TURNS = 10;
const int FAILED_TARGET_TURNS = 30;
const int RETARGET_PERCENT = 50;
const int RETARGET_TURNS = 4;
const int LAND_PATH_TURNS = 10;
const int LAND_UNIT_PATH_TURNS = 12;
const int LAUNCH_CHECKS = 4;
const int ANNEX_HAPPINESS_MARGIN = 5;
const int RAZE_MAX_POPULATION = 6;
const int RAZE_HAPPINESS = -6;
const int ABORT_POWER_PERCENT = 40;

const int COOLDOWN_WIN = 3;
const int COOLDOWN_LOSS = 10;
const int CITY_DEFENSE_FACTOR = 2;
const int CAMPAIGN_MIN_UNITS = 6;
const int SUPPORT_RANGE = 4;
const int CAMPAIGN_MIN_RANGED = 3;
const int CAMPAIGN_MAX_UNITS = 12;
const int SIEGE_WANTED = 2;
const int TECH_MELEE_VALUE = 400;
const int TECH_RANGED_VALUE = 300;
const int TECH_SIEGE_VALUE = 300;
const int TECH_UNIQUE_VALUE = 400;
const int WALLS_BORDER_VALUE = 120;
const int WALLS_THREAT_VALUE = 400;

void Log(const CvPlayer& kPlayer, const char* szKind, const CvString& strWhat, int iValue)
{
	bool bFile = GC.getLogging() && GC.getAILogging();
	if(!bFile && !HumanizedJournal::IsEnabled())
		return;
	CvString strEntry;
	strEntry.Format("war, %s, %s, %d", szKind, strWhat.c_str(), iValue);
	HumanizedJournal::AiLog(kPlayer.GetID(), strEntry.c_str());
	FILogFile* pLog = bFile ? LOGFILEMGR.GetLog("HumanizedWarLog.csv", FILogFile::kDontTimeStamp) : NULL;
	if(!pLog)
		return;
	CvString strLog;
	strLog.Format("%03d, %d, %s", GC.getGame().getElapsedGameTurns(), (int)kPlayer.GetID(), strEntry.c_str());
	pLog->Msg(strLog);
}

bool IsEnemy(const CvPlayer& kPlayer, PlayerTypes eOther)
{
	return eOther != NO_PLAYER && eOther != kPlayer.GetID() && GET_TEAM(kPlayer.getTeam()).isAtWar(GET_PLAYER(eOther).getTeam());
}

bool IsArmyUnit(const CvUnitEntry* pkUnit)
{
	return pkUnit && pkUnit->GetDomainType() == DOMAIN_LAND && pkUnit->GetCombat() > 0 && pkUnit->GetDefaultUnitAIType() != UNITAI_EXPLORE;
}

int UnitStrength(const CvUnitEntry* pkUnit)
{
	return std::max(pkUnit->GetCombat(), pkUnit->GetRangedCombat());
}

int Strength(const CvUnit* pUnit)
{
	return std::max(pUnit->GetBaseCombatStrength(), pUnit->GetBaseRangedCombatStrength()) * pUnit->GetCurrHitPoints() / pUnit->GetMaxHitPoints();
}

bool IsSiege(const CvUnitEntry* pkUnit);

HumanizedArmyRole RoleOf(const CvUnitEntry* pkUnit)
{
	if(IsSiege(pkUnit))
		return ARMY_ROLE_SIEGE;
	return pkUnit->GetRangedCombat() > 0 ? ARMY_ROLE_RANGED : ARMY_ROLE_MELEE;
}

bool IsUniqueUnit(UnitTypes eUnit)
{
	const CvUnitEntry* pkUnit = GC.getUnitInfo(eUnit);
	const CvUnitClassInfo* pkClass = pkUnit ? GC.getUnitClassInfo((UnitClassTypes)pkUnit->GetUnitClassType()) : NULL;
	return pkClass && pkClass->getDefaultUnitIndex() != eUnit;
}

const char* const WARLIKE_CIVS[] = {"CIVILIZATION_HUNS", "CIVILIZATION_MONGOL", "CIVILIZATION_ASSYRIA", "CIVILIZATION_ZULU", "CIVILIZATION_AZTEC", "CIVILIZATION_JAPAN"};
const char* const UU_WINDOW_CIVS[] = {"CIVILIZATION_ENGLAND", "CIVILIZATION_CHINA", "CIVILIZATION_ARABIA", "CIVILIZATION_ROME", "CIVILIZATION_OTTOMAN", "CIVILIZATION_FRANCE", "CIVILIZATION_POLAND", "CIVILIZATION_SWEDEN"};

bool CivIn(const CvPlayer& kPlayer, const char* const* aszCivs, int iCount)
{
	const CvCivilizationInfo* pkCiv = GC.getCivilizationInfo(kPlayer.getCivilizationType());
	if(pkCiv == NULL)
		return false;
	for(int i = 0; i < iCount; i++)
	{
		if(strcmp(pkCiv->GetType(), aszCivs[i]) == 0)
			return true;
	}
	return false;
}

bool IsSiege(const CvUnitEntry* pkUnit)
{
	return pkUnit->GetUnitCombatType() == GC.getInfoTypeForString("UNITCOMBAT_SIEGE", true);
}

bool IsShip(const CvUnitEntry* pkUnit)
{
	return pkUnit && pkUnit->GetDomainType() == DOMAIN_SEA && (pkUnit->GetCombat() > 0 || pkUnit->GetRangedCombat() > 0) && !pkUnit->IsRangeAttackOnlyInDomain();
}

bool IsWarship(const CvUnit* pUnit)
{
	return IsShip(&pUnit->getUnitInfo()) && pUnit->AI_getUnitAIType() != UNITAI_EXPLORE_SEA;
}

void WaterAreas(const CvPlot* pPlot, std::vector<int>& aiAreas)
{
	aiAreas.clear();
	if(pPlot->isWater())
	{
		aiAreas.push_back(pPlot->getArea());
		return;
	}
	for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
	{
		const CvPlot* pAdjacent = plotDirection(pPlot->getX(), pPlot->getY(), (DirectionTypes)iDir);
		if(pAdjacent == NULL || !pAdjacent->isWater() || pAdjacent->area() == NULL || pAdjacent->area()->getNumTiles() < GC.getMIN_WATER_SIZE_FOR_OCEAN())
			continue;
		if(std::find(aiAreas.begin(), aiAreas.end(), pAdjacent->getArea()) == aiAreas.end())
			aiAreas.push_back(pAdjacent->getArea());
	}
}

bool ShareWater(const CvPlot* pA, const CvPlot* pB)
{
	std::vector<int> aiA;
	std::vector<int> aiB;
	WaterAreas(pA, aiA);
	WaterAreas(pB, aiB);
	for(size_t i = 0; i < aiA.size(); i++)
	{
		if(std::find(aiB.begin(), aiB.end(), aiA[i]) != aiB.end())
			return true;
	}
	return false;
}

UnitTypes BestShip(CvCity* pCity, bool bRanged)
{
	UnitTypes eBest = NO_UNIT;
	int iBest = 0;
	for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		const CvUnitEntry* pkUnit = GC.getUnitInfo((UnitTypes)iI);
		if(!IsShip(pkUnit) || (pkUnit->GetRangedCombat() > 0) != bRanged || !pCity->canTrain((UnitTypes)iI))
			continue;
		const int iStrength = UnitStrength(pkUnit);
		const int iScore = iStrength * iStrength * 100 / std::max(1, pkUnit->GetProductionCost());
		if(iScore > iBest)
		{
			iBest = iScore;
			eBest = (UnitTypes)iI;
		}
	}
	return eBest;
}

bool CanBuildShips(CvPlayer& kPlayer, bool bRanged)
{
	int iLoop = 0;
	for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		if(pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()) && (BestShip(pCity, true) != NO_UNIT || (!bRanged && BestShip(pCity, false) != NO_UNIT)))
			return true;
	}
	return false;
}

CvCity* NearestSeaCity(CvPlayer& kPlayer, const CvPlot* pTarget, int& iDistance)
{
	CvCity* pBest = NULL;
	iDistance = MAX_INT;
	int iLoop = 0;
	for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		const int iThis = plotDistance(pCity->getX(), pCity->getY(), pTarget->getX(), pTarget->getY());
		if(iThis < iDistance && pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()) && ShareWater(pCity->plot(), pTarget))
		{
			iDistance = iThis;
			pBest = pCity;
		}
	}
	return pBest;
}

bool IsSeaTarget(CvPlayer& kPlayer, const CvCity* pCity, const CvCity* pFrom)
{
	if(!pCity->plot()->isRevealed(kPlayer.getTeam()) || !pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
		return false;
	if(pFrom)
		return plotDistance(pFrom->getX(), pFrom->getY(), pCity->getX(), pCity->getY()) <= NAVAL_RANGE && ShareWater(pFrom->plot(), pCity->plot());
	int iDistance = 0;
	return NearestSeaCity(kPlayer, pCity->plot(), iDistance) != NULL && iDistance <= NAVAL_RANGE;
}

bool HasSeaTarget(CvPlayer& kPlayer, const CvCity* pFrom)
{
	for(int iPlayer = 0; iPlayer < MAX_MAJOR_CIVS; iPlayer++)
	{
		const CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || !IsEnemy(kPlayer, kOther.GetID()))
			continue;
		int iLoop = 0;
		for(const CvCity* pCity = kOther.firstCity(&iLoop); pCity != NULL; pCity = kOther.nextCity(&iLoop))
		{
			if(IsSeaTarget(kPlayer, pCity, pFrom))
				return true;
		}
	}
	return false;
}

CvCity* NearestOwnCity(CvPlayer& kPlayer, const CvPlot* pPlot, int& iDistance);

bool HasLandTarget(CvPlayer& kPlayer)
{
	for(int iPlayer = 0; iPlayer < MAX_MAJOR_CIVS; iPlayer++)
	{
		const CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || !IsEnemy(kPlayer, kOther.GetID()))
			continue;
		int iLoop = 0;
		for(const CvCity* pCity = kOther.firstCity(&iLoop); pCity != NULL; pCity = kOther.nextCity(&iLoop))
		{
			int iDistance = 0;
			if(pCity->plot()->isRevealed(kPlayer.getTeam()) && NearestOwnCity(kPlayer, pCity->plot(), iDistance) != NULL && iDistance <= CAMPAIGN_RANGE)
				return true;
		}
	}
	return false;
}

int SeaScouts(CvPlayer& kPlayer)
{
	int iCount = kPlayer.GetNumUnitsWithUnitAI(UNITAI_EXPLORE_SEA, false);
	int iLoop = 0;
	for(const CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		if(pCity->getProductionUnit() != NO_UNIT && pCity->getProductionUnitAI() == UNITAI_EXPLORE_SEA)
			iCount++;
	}
	return iCount;
}

int CityHeal(const CvCity* pCity)
{
	int iHeal = GC.getCITY_HIT_POINTS_HEALED_PER_TURN();
	if(pCity->isCapital() && !GET_PLAYER(pCity->getOwner()).isMinorCiv())
		iHeal++;
	iHeal += pCity->GetCityBuildings()->GetBuildingDefense() * (100 + pCity->GetCityBuildings()->GetBuildingDefenseMod()) / 100 / 500;
#ifdef BUILDING_CITY_EXTRA_HEAL
	iHeal /= 2;
	if(pCity->getCityExtraHeal() > 0)
		iHeal *= 1 + pCity->getCityExtraHeal();
#endif
	return iHeal;
}
}

CvHumanizedWarState::CvHumanizedWarState()
{
	Reset();
}

void CvHumanizedWarState::Reset()
{
	m_iTargetPlot = -1;
	m_iEnemy = -1;
	m_iStage = 0;
	m_iRallyPlot = -1;
	m_iStartTurn = 0;
	m_iStageTurn = 0;
	m_iStartPower = 0;
	m_iCooldown = 0;
	m_iWon = 0;
	m_iLost = 0;
	m_iMobilize = 0;
	m_iMobilizePlot = -1;
	m_iMobilizeTurn = 0;
	m_iMobilizeDomain = DOMAIN_LAND;
	m_iSeaRallyPlot = -1;
	m_iScoutTurn = -SEA_SCOUT_INTERVAL;
	m_iFailedPlot = -1;
	m_iFailedTurn = 0;
	m_aiUnits.clear();
}

void CvHumanizedWarState::Read(FDataStream& kStream)
{
	Reset();
	int iVersion = 0;
	kStream >> iVersion;
	kStream >> m_iTargetPlot;
	kStream >> m_iEnemy;
	kStream >> m_iStage;
	kStream >> m_iRallyPlot;
	kStream >> m_iStartTurn;
	kStream >> m_iStageTurn;
	kStream >> m_iStartPower;
	kStream >> m_iCooldown;
	kStream >> m_iWon;
	kStream >> m_iLost;
	kStream >> m_iMobilize;
	if(iVersion >= 2)
	{
		kStream >> m_iMobilizePlot;
		kStream >> m_iMobilizeTurn;
		kStream >> m_iMobilizeDomain;
		kStream >> m_iSeaRallyPlot;
	}
	if(iVersion >= 3)
		kStream >> m_iScoutTurn;
	if(iVersion >= 4)
	{
		kStream >> m_iFailedPlot;
		kStream >> m_iFailedTurn;
	}
	int iCount = 0;
	kStream >> iCount;
	for(int i = 0; i < iCount; i++)
	{
		int iID = 0;
		kStream >> iID;
		m_aiUnits.push_back(iID);
	}
}

void CvHumanizedWarState::Write(FDataStream& kStream) const
{
	kStream << WAR_STATE_VERSION;
	kStream << m_iTargetPlot;
	kStream << m_iEnemy;
	kStream << m_iStage;
	kStream << m_iRallyPlot;
	kStream << m_iStartTurn;
	kStream << m_iStageTurn;
	kStream << m_iStartPower;
	kStream << m_iCooldown;
	kStream << m_iWon;
	kStream << m_iLost;
	kStream << m_iMobilize;
	kStream << m_iMobilizePlot;
	kStream << m_iMobilizeTurn;
	kStream << m_iMobilizeDomain;
	kStream << m_iSeaRallyPlot;
	kStream << m_iScoutTurn;
	kStream << m_iFailedPlot;
	kStream << m_iFailedTurn;
	kStream << (int)m_aiUnits.size();
	for(size_t i = 0; i < m_aiUnits.size(); i++)
		kStream << m_aiUnits[i];
}

int HumanizedWar::LandDefenders(const CvPlot* pPlot, PlayerTypes ePlayer)
{
	int iCount = 0;
	for(int i = 0; i < pPlot->getNumUnits(); i++)
	{
		const CvUnit* pUnit = pPlot->getUnitByIndex(i);
		if(pUnit && pUnit->getOwner() == ePlayer && pUnit->getDomainType() == DOMAIN_LAND && pUnit->IsCanDefend())
			iCount++;
	}
	return iCount;
}

bool HumanizedWar::IsActive(const CvPlayer& kPlayer)
{
	return HumanizedEconomy::IsActive(kPlayer) && !HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_WAR_STOCK", kPlayer.GetID());
}

bool HumanizedWar::HasCampaigns(const CvPlayer& kPlayer)
{
	return IsActive(kPlayer) && (CivIn(kPlayer, WARLIKE_CIVS, sizeof(WARLIKE_CIVS) / sizeof(WARLIKE_CIVS[0])) || HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_WAR_VARIANT", kPlayer.GetID()));
}

int HumanizedWar::CityThreat(const CvPlayer& kPlayer, const CvCity* pCity, int iRange)
{
	int iThreat = 0;
	const TeamTypes eTeam = kPlayer.getTeam();
	for(int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
	{
		const CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || !IsEnemy(kPlayer, kOther.GetID()))
			continue;
		int iLoop = 0;
		for(const CvUnit* pUnit = kOther.firstUnit(&iLoop); pUnit != NULL; pUnit = kOther.nextUnit(&iLoop))
		{
			if(pUnit->isDelayedDeath() || pUnit->getDomainType() != DOMAIN_LAND || !pUnit->IsCombatUnit())
				continue;
			if(!pUnit->plot()->isVisible(eTeam) || pUnit->isInvisible(eTeam, false))
				continue;
			if(plotDistance(pUnit->getX(), pUnit->getY(), pCity->getX(), pCity->getY()) <= iRange)
				iThreat += Strength(pUnit);
		}
	}
	return iThreat;
}

UnitTypes HumanizedWar::BestUnitForRole(CvCity* pCity, HumanizedArmyRole eRole)
{
	UnitTypes eBest = NO_UNIT;
	int iBest = 0;
	for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		const CvUnitEntry* pkUnit = GC.getUnitInfo((UnitTypes)iI);
		if(!IsArmyUnit(pkUnit) || RoleOf(pkUnit) != eRole || !pCity->canTrain((UnitTypes)iI))
			continue;
		const int iStrength = UnitStrength(pkUnit);
		int iScore = iStrength * iStrength * 100 / std::max(1, pkUnit->GetProductionCost());
		if(IsUniqueUnit((UnitTypes)iI))
			iScore = iScore * UNIQUE_UNIT_PERCENT / 100;
		if(iScore > iBest)
		{
			iBest = iScore;
			eBest = (UnitTypes)iI;
		}
	}
	return eBest;
}

HumanizedArmyPlan HumanizedWar::GetArmyPlan(CvPlayer& kPlayer)
{
	HumanizedArmyPlan kPlan;
	const int iCities = kPlayer.getNumCities();
	const bool bAtWar = GET_TEAM(kPlayer.getTeam()).getAtWarCount(true) > 0;
	const int iBase = bAtWar ? iCities + 1 : (GC.getGame().isOption(GAMEOPTION_NO_BARBARIANS) ? std::max(1, iCities / 2) : iCities + 1);
	kPlan.iThreat = 0;
	int iLoop = 0;
	for(const CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		kPlan.iThreat = std::max(kPlan.iThreat, CityThreat(kPlayer, pCity, THREAT_RANGE));
	kPlan.iPower = 0;
	int aiRoles[NUM_ARMY_ROLES] = {0, 0, 0};
	int iArmyUnits = 0;
	for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pUnit->isDelayedDeath() || !IsArmyUnit(&pUnit->getUnitInfo()))
			continue;
		kPlan.iPower += std::max(pUnit->GetBaseCombatStrength(), pUnit->GetBaseRangedCombatStrength());
		aiRoles[RoleOf(&pUnit->getUnitInfo())]++;
		iArmyUnits++;
	}
	int iBestStrength = 8;
	for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		const UnitTypes eUnit = pCity->getProductionUnit();
		const CvUnitEntry* pkUnit = eUnit != NO_UNIT ? GC.getUnitInfo(eUnit) : NULL;
		if(IsArmyUnit(pkUnit))
			aiRoles[RoleOf(pkUnit)]++;
	}
	CvCity* pCapital = kPlayer.getCapitalCity();
	const UnitTypes eBest = pCapital ? BestUnitForRole(pCapital, ARMY_ROLE_MELEE) : NO_UNIT;
	if(eBest != NO_UNIT)
		iBestStrength = std::max(1, UnitStrength(GC.getUnitInfo(eBest)));
	const int iGap = std::max(0, kPlan.iThreat * THREAT_MARGIN_PERCENT / 100 - kPlan.iPower);
	const int iExtra = std::min((iGap + iBestStrength - 1) / iBestStrength, iCities * 2 + 2);
	const CvHumanizedWarState& kState = kPlayer.GetHumanizedWar();
	const bool bOffense = kState.m_iMobilize > 0 || kState.m_iStage > 0;
	kPlan.iTarget = iBase + iExtra;
	if(kState.m_iMobilizeDomain == DOMAIN_LAND && kState.m_iMobilize > 0)
		kPlan.iTarget = std::max(kPlan.iTarget, iArmyUnits + std::min(kState.m_iMobilize, iCities * 2 + 2));
	const int iGross = kPlayer.GetTreasury()->CalculateGrossGold();
	int iFreeUnits = 0;
	int iPaidUnits = 0;
	int iBaseUnitCost = 0;
	int iExtraCost = 0;
	kPlan.iUpkeepPercent = kPlayer.GetTreasury()->CalculateUnitCost(iFreeUnits, iPaidUnits, iBaseUnitCost, iExtraCost) * 100 / std::max(1, iGross);
	kPlan.iUpkeepCap = (iExtra > 0 || bOffense) ? UPKEEP_CAP_THREAT : UPKEEP_CAP;
	const int iArmy = aiRoles[ARMY_ROLE_MELEE] + aiRoles[ARMY_ROLE_RANGED];
	kPlan.eRole = aiRoles[ARMY_ROLE_RANGED] * 100 < (iArmy + 1) * RANGED_SHARE_PERCENT ? ARMY_ROLE_RANGED : ARMY_ROLE_MELEE;
	if(bOffense && aiRoles[ARMY_ROLE_SIEGE] < SIEGE_WANTED && pCapital && BestUnitForRole(pCapital, ARMY_ROLE_SIEGE) != NO_UNIT)
		kPlan.eRole = ARMY_ROLE_SIEGE;
	kPlan.iNavy = 0;
	kPlan.iNavyRanged = 0;
	kPlan.iNavyTarget = 0;
	if(!HasCampaigns(kPlayer))
		return kPlan;
	for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pUnit->isDelayedDeath() || !IsShip(&pUnit->getUnitInfo()))
			continue;
		kPlan.iNavy++;
		if(pUnit->getUnitInfo().GetRangedCombat() > 0)
			kPlan.iNavyRanged++;
	}
	for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		const UnitTypes eUnit = pCity->getProductionUnit();
		const CvUnitEntry* pkUnit = eUnit != NO_UNIT ? GC.getUnitInfo(eUnit) : NULL;
		if(!IsShip(pkUnit))
			continue;
		kPlan.iNavy++;
		if(pkUnit->GetRangedCombat() > 0)
			kPlan.iNavyRanged++;
	}
	const bool bSeaMobilize = kState.m_iMobilizeDomain == DOMAIN_SEA && kState.m_iMobilize > 0;
	if(HasSeaTarget(kPlayer, NULL) && (bSeaMobilize || CanBuildShips(kPlayer, true) || !HasLandTarget(kPlayer)))
		kPlan.iNavyTarget = NAVY_BASE + (kState.m_iMobilizeDomain == DOMAIN_SEA ? std::min(kState.m_iMobilize, NAVY_MAX) : 0);
	return kPlan;
}

int HumanizedWar::BuildingWarValue(CvCity* pCity, const CvBuildingEntry* pkBuilding)
{
	if(pkBuilding->GetDefenseModifier() <= 0 && pkBuilding->GetExtraCityHitPoints() <= 0)
		return 0;
	const CvPlayer& kPlayer = GET_PLAYER(pCity->getOwner());
	bool bBorder = false;
	for(int iPlayer = 0; iPlayer < MAX_PLAYERS && !bBorder; iPlayer++)
	{
		const CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || !IsEnemy(kPlayer, kOther.GetID()) || kOther.isBarbarian())
			continue;
		int iLoop = 0;
		for(const CvCity* pOther = kOther.firstCity(&iLoop); pOther != NULL && !bBorder; pOther = kOther.nextCity(&iLoop))
			bBorder = pOther->plot()->isRevealed(kPlayer.getTeam()) && plotDistance(pOther->getX(), pOther->getY(), pCity->getX(), pCity->getY()) <= BORDER_CITY_RANGE;
	}
	if(CityThreat(kPlayer, pCity, 5) > 0)
		return WALLS_THREAT_VALUE;
	return bBorder ? WALLS_BORDER_VALUE : 0;
}

void HumanizedWar::DoPurchases(CvPlayer& kPlayer)
{
	int iLoop = 0;
	for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		if(LandDefenders(pCity->plot(), kPlayer.GetID()) > 0 || CityThreat(kPlayer, pCity, 3) == 0)
			continue;
		const UnitTypes eUnit = BestUnitForRole(pCity, ARMY_ROLE_RANGED);
		if(eUnit == NO_UNIT || !pCity->IsCanPurchase(true, true, eUnit, NO_BUILDING, NO_PROJECT, YIELD_GOLD))
			continue;
		const int iCost = pCity->GetPurchaseCost(eUnit);
		Log(kPlayer, "emergency buy", CvString::format("%s in %s", GC.getUnitInfo(eUnit)->GetType(), pCity->getNameKey()), iCost);
		pCity->Purchase(eUnit, NO_BUILDING, NO_PROJECT, YIELD_GOLD);
	}
}

namespace
{
CvPlot* PlotAt(int iIndex)
{
	return iIndex >= 0 ? GC.getMap().plotByIndex(iIndex) : NULL;
}

bool IsLandMilitaryOperation(int iType)
{
	switch(iType)
	{
	case AI_OPERATION_CITY_CLOSE_DEFENSE:
	case AI_OPERATION_RAPID_RESPONSE:
	case AI_OPERATION_BASIC_CITY_ATTACK:
	case AI_OPERATION_DESTROY_BARBARIAN_CAMP:
	case AI_OPERATION_PILLAGE_ENEMY:
	case AI_OPERATION_NAVAL_BOMBARDMENT:
	case AI_OPERATION_NAVAL_SUPERIORITY:
	case AI_OPERATION_NAVAL_ATTACK:
	case AI_OPERATION_PURE_NAVAL_CITY_ATTACK:
		return true;
	default:
		return false;
	}
}

void KillStockOperations(CvPlayer& kPlayer)
{
	std::vector<int> aiIDs;
	for(CvAIOperation* pOperation = kPlayer.getFirstAIOperation(); pOperation != NULL; pOperation = kPlayer.getNextAIOperation())
	{
		if(IsLandMilitaryOperation(pOperation->GetOperationType()))
			aiIDs.push_back(pOperation->GetID());
	}
	for(size_t i = 0; i < aiIDs.size(); i++)
	{
		CvAIOperation* pOperation = kPlayer.getAIOperation(aiIDs[i]);
		if(pOperation)
		{
			Log(kPlayer, "stock operation killed", CvString::format("type %d", pOperation->GetOperationType()), aiIDs[i]);
			pOperation->Kill(AI_ABORT_WAR_STATE_CHANGE);
		}
	}
}

int CityValue(const CvCity* pCity)
{
	return 300 + 60 * pCity->getPopulation() + (pCity->isCapital() ? 300 : 0) + 100 * pCity->getNumWorldWonders();
}

int CityDefense(const CvPlayer& kPlayer, const CvCity* pCity)
{
	int iDefense = pCity->getStrengthValue() / 100 * (pCity->GetMaxHitPoints() - pCity->getDamage()) / pCity->GetMaxHitPoints() * CITY_DEFENSE_FACTOR;
	const TeamTypes eTeam = kPlayer.getTeam();
	const CvPlayer& kOwner = GET_PLAYER(pCity->getOwner());
	int iLoop = 0;
	for(const CvUnit* pUnit = kOwner.firstUnit(&iLoop); pUnit != NULL; pUnit = kOwner.nextUnit(&iLoop))
	{
		if(!pUnit->IsCombatUnit() || pUnit->getDomainType() != DOMAIN_LAND || !pUnit->plot()->isVisible(eTeam) || pUnit->isInvisible(eTeam, false))
			continue;
		if(plotDistance(pUnit->getX(), pUnit->getY(), pCity->getX(), pCity->getY()) <= 2)
			iDefense += Strength(pUnit);
	}
	return iDefense;
}

CvCity* NearestOwnCity(CvPlayer& kPlayer, const CvPlot* pPlot, int& iDistance)
{
	CvCity* pBest = NULL;
	iDistance = MAX_INT;
	int iLoop = 0;
	for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		const int iThis = plotDistance(pCity->getX(), pCity->getY(), pPlot->getX(), pPlot->getY());
		if(iThis < iDistance && pCity->getArea() == pPlot->getArea())
		{
			iDistance = iThis;
			pBest = pCity;
		}
	}
	return pBest;
}

bool IsFreeArmyUnit(const CvPlayer& kPlayer, const CvUnit* pUnit)
{
	if(pUnit->isDelayedDeath() || pUnit->getArmyID() != FFreeList::INVALID_INDEX)
		return false;
	if(pUnit->getDomainType() == DOMAIN_SEA)
		return IsWarship(pUnit);
	if(pUnit->getDomainType() != DOMAIN_LAND || !IsArmyUnit(&pUnit->getUnitInfo()) || pUnit->isEmbarked() || pUnit->AI_getUnitAIType() == UNITAI_EXPLORE)
		return false;
	const CvPlot* pPlot = pUnit->plot();
	if(pPlot->isCity() && pPlot->getOwner() == kPlayer.GetID() && HumanizedWar::LandDefenders(pPlot, kPlayer.GetID()) <= 1)
		return false;
	return true;
}

int CampaignPower(const CvPlayer& kPlayer, const CvHumanizedWarState& kState)
{
	int iPower = 0;
	for(size_t i = 0; i < kState.m_aiUnits.size(); i++)
	{
		const CvUnit* pUnit = kPlayer.getUnit(kState.m_aiUnits[i]);
		if(pUnit && !pUnit->isDelayedDeath())
			iPower += std::max(pUnit->GetBaseCombatStrength(), pUnit->GetBaseRangedCombatStrength());
	}
	return iPower;
}

void EndCampaign(CvPlayer& kPlayer, CvHumanizedWarState& kState, const char* szWhy, bool bWon, int iCooldown)
{
	const CvPlot* pTarget = PlotAt(kState.m_iTargetPlot);
	Log(kPlayer, bWon ? "campaign won" : "campaign ended", CvString::format("%s target %d:%d turns %d", szWhy, pTarget ? pTarget->getX() : -1, pTarget ? pTarget->getY() : -1, GC.getGame().getGameTurn() - kState.m_iStartTurn), (int)kState.m_aiUnits.size());
	if(bWon)
		kState.m_iWon++;
	else
		kState.m_iLost++;
	const int iWon = kState.m_iWon;
	const int iLost = kState.m_iLost;
	const int iScoutTurn = kState.m_iScoutTurn;
	const int iFailedPlot = bWon ? kState.m_iFailedPlot : kState.m_iTargetPlot;
	const int iFailedTurn = bWon ? kState.m_iFailedTurn : GC.getGame().getGameTurn();
	kState.Reset();
	kState.m_iWon = iWon;
	kState.m_iLost = iLost;
	kState.m_iScoutTurn = iScoutTurn;
	kState.m_iFailedPlot = iFailedPlot;
	kState.m_iFailedTurn = iFailedTurn;
	kState.m_iCooldown = GC.getGame().getGameTurn() + iCooldown;
}

struct LaunchOption
{
	int iScore;
	int iPlot;
	CvCity* pCity;
	CvCity* pRally;
	CvCity* pSeaRally;
	int iDefense;
};

bool BetterOption(const LaunchOption& kA, const LaunchOption& kB)
{
	return kA.iScore != kB.iScore ? kA.iScore > kB.iScore : kA.iPlot < kB.iPlot;
}

CvUnit* NearestFreeLandUnit(CvPlayer& kPlayer, const CvPlot* pPlot)
{
	CvUnit* pBest = NULL;
	int iBest = MAX_INT;
	int iLoop = 0;
	for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pUnit->getDomainType() != DOMAIN_LAND || !IsFreeArmyUnit(kPlayer, pUnit) || pUnit->getArea() != pPlot->getArea())
			continue;
		const int iDistance = plotDistance(pUnit->getX(), pUnit->getY(), pPlot->getX(), pPlot->getY());
		if(iDistance < iBest)
		{
			iBest = iDistance;
			pBest = pUnit;
		}
	}
	return pBest;
}

const CvPlot* RallyFor(const CvHumanizedWarState& kState, const CvUnit* pUnit)
{
	if(pUnit->getDomainType() == DOMAIN_SEA && kState.m_iSeaRallyPlot >= 0)
		return PlotAt(kState.m_iSeaRallyPlot);
	return PlotAt(kState.m_iRallyPlot);
}

void TryLaunch(CvPlayer& kPlayer, CvHumanizedWarState& kState)
{
	const int iAggression = HumanizedWar::Aggression(kPlayer);
	const int iRatio = iAggression >= 2 ? 250 : 350;
	const bool bRangedShips = CanBuildShips(kPlayer, true);
	const bool bShips = bRangedShips || CanBuildShips(kPlayer, false);
	CvCity* pBestTarget = NULL;
	CvCity* pBestRally = NULL;
	CvCity* pBestSeaRally = NULL;
	int iBestDefense = 0;
	std::vector<LaunchOption> aOptions;
	int aiSeen[5] = {0, 0, 0, 0, 0};
	for(int iPlayer = 0; iPlayer < MAX_MAJOR_CIVS; iPlayer++)
	{
		CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || !IsEnemy(kPlayer, kOther.GetID()))
			continue;
		int iLoop = 0;
		for(CvCity* pCity = kOther.firstCity(&iLoop); pCity != NULL; pCity = kOther.nextCity(&iLoop))
		{
			aiSeen[0]++;
			if(!pCity->plot()->isRevealed(kPlayer.getTeam()))
				continue;
			if(pCity->plot()->GetPlotIndex() == kState.m_iFailedPlot && GC.getGame().getGameTurn() - kState.m_iFailedTurn < FAILED_TARGET_TURNS)
				continue;
			aiSeen[1]++;
			int iLandDistance = 0;
			CvCity* pRally = NearestOwnCity(kPlayer, pCity->plot(), iLandDistance);
			if(pRally && iLandDistance > CAMPAIGN_RANGE)
				pRally = NULL;
			const bool bSeaTarget = IsSeaTarget(kPlayer, pCity, NULL);
			int iSeaDistance = 0;
			CvCity* pSeaRally = bShips && bSeaTarget ? NearestSeaCity(kPlayer, pCity->plot(), iSeaDistance) : NULL;
			aiSeen[2] += pRally ? 1 : 0;
			aiSeen[3] += bSeaTarget ? 1 : 0;
			aiSeen[4] += pSeaRally ? 1 : 0;
			if(pRally == NULL && pSeaRally == NULL)
				continue;
			int iDefense = std::max(1, CityDefense(kPlayer, pCity));
			int iNearLoop = 0;
			for(const CvCity* pNear = kOther.firstCity(&iNearLoop); pNear != NULL; pNear = kOther.nextCity(&iNearLoop))
			{
				if(pNear != pCity && plotDistance(pNear->getX(), pNear->getY(), pCity->getX(), pCity->getY()) <= SUPPORT_RANGE)
					iDefense += CityDefense(kPlayer, pNear) / 2;
			}
			const int iDistance = pRally ? iLandDistance : iSeaDistance + SEA_DISTANCE_PENALTY;
			const LaunchOption kOption = {CityValue(pCity) * 1000 / ((iDistance + 4) * iDefense), pCity->plot()->GetPlotIndex(), pCity, pRally, pSeaRally, iDefense};
			aOptions.push_back(kOption);
		}
	}
	std::sort(aOptions.begin(), aOptions.end(), BetterOption);
	for(size_t i = 0; i < aOptions.size() && (int)i < LAUNCH_CHECKS && pBestTarget == NULL; i++)
	{
		LaunchOption& kOption = aOptions[i];
		if(kOption.pRally)
		{
			CvUnit* pProbe = NearestFreeLandUnit(kPlayer, kOption.pCity->plot());
			const int iTurns = pProbe ? HumanizedWar::PathTurns(pProbe, kOption.pCity->plot(), NULL) : 0;
			if(iTurns > LAND_PATH_TURNS)
			{
				if(GC.getGame().getGameTurn() % 10 == 0)
					Log(kPlayer, "campaign check", CvString::format("%s at %d:%d land path %d turns", kOption.pCity->getNameKey(), kOption.pCity->getX(), kOption.pCity->getY(), iTurns), iAggression);
				kOption.pRally = NULL;
			}
		}
		if(kOption.pRally == NULL && kOption.pSeaRally == NULL)
			continue;
		pBestTarget = kOption.pCity;
		pBestRally = kOption.pRally;
		pBestSeaRally = kOption.pSeaRally;
		iBestDefense = kOption.iDefense;
	}
	if(pBestTarget == NULL)
	{
		kState.m_iMobilize = 0;
		if(GC.getGame().getGameTurn() % 10 == 0)
			Log(kPlayer, "campaign check", CvString::format("no target enemy cities %d revealed %d land %d coastal %d sea %d ships %d", aiSeen[0], aiSeen[1], aiSeen[2], aiSeen[3], aiSeen[4], bShips ? 1 : 0), iAggression);
		return;
	}
	const bool bSeaOnly = pBestRally == NULL;
	std::vector< std::pair<int, int> > aCandidates;
	int iLoop = 0;
	for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(!IsFreeArmyUnit(kPlayer, pUnit))
			continue;
		const int iDistance = plotDistance(pUnit->getX(), pUnit->getY(), pBestTarget->getX(), pBestTarget->getY());
		if(pUnit->getDomainType() == DOMAIN_SEA)
		{
			if(pBestSeaRally && iDistance <= NAVAL_UNIT_RANGE && ShareWater(pUnit->plot(), pBestTarget->plot()) && HumanizedWar::PathTurns(const_cast<CvUnit*>(pUnit), pBestTarget->plot(), NULL) <= SHIP_PATH_TURNS)
				aCandidates.push_back(std::make_pair(iDistance, pUnit->GetID()));
		}
		else if(pBestRally && pUnit->getArea() == pBestTarget->getArea() && iDistance <= CAMPAIGN_UNIT_RANGE && HumanizedWar::PathTurns(const_cast<CvUnit*>(pUnit), pBestTarget->plot(), NULL) <= LAND_UNIT_PATH_TURNS)
			aCandidates.push_back(std::make_pair(iDistance, pUnit->GetID()));
	}
	std::sort(aCandidates.begin(), aCandidates.end());
	const int iNeed = iBestDefense * iRatio / 100;
	int iPower = 0;
	int iRanged = 0;
	int iCapture = 0;
	std::vector<int> aiUnits;
	std::vector<int> aiTakenFrom;
	for(size_t i = 0; i < aCandidates.size() && (int)aiUnits.size() < CAMPAIGN_MAX_UNITS; i++)
	{
		const CvUnit* pUnit = kPlayer.getUnit(aCandidates[i].second);
		const CvPlot* pFrom = pUnit->plot();
		if(pUnit->getDomainType() == DOMAIN_LAND && pFrom->isCity() && pFrom->getOwner() == kPlayer.GetID())
		{
			const int iTaken = (int)std::count(aiTakenFrom.begin(), aiTakenFrom.end(), pFrom->GetPlotIndex());
			if(iTaken + 1 >= HumanizedWar::LandDefenders(pFrom, kPlayer.GetID()))
				continue;
			aiTakenFrom.push_back(pFrom->GetPlotIndex());
		}
		iPower += Strength(pUnit);
		if(pUnit->IsCanAttackRanged())
			iRanged++;
		else if(!pUnit->isNoCapture())
			iCapture++;
		aiUnits.push_back(pUnit->GetID());
	}
	const int iMinUnits = bSeaOnly ? CAMPAIGN_MIN_SHIPS : CAMPAIGN_MIN_UNITS;
	const int iMinRanged = bSeaOnly ? (bRangedShips ? CAMPAIGN_MIN_RANGED_SHIPS : 0) : CAMPAIGN_MIN_RANGED;
	if(iPower < iNeed || (int)aiUnits.size() < iMinUnits || iRanged < iMinRanged || iCapture == 0)
	{
		int iBestStrength = 8;
		CvCity* pCapital = kPlayer.getCapitalCity();
		const UnitTypes eBestShip = pBestSeaRally ? BestShip(pBestSeaRally, true) : NO_UNIT;
		const UnitTypes eBest = bSeaOnly ? (eBestShip != NO_UNIT ? eBestShip : (pBestSeaRally ? BestShip(pBestSeaRally, false) : NO_UNIT)) : (pCapital ? HumanizedWar::BestUnitForRole(pCapital, ARMY_ROLE_MELEE) : NO_UNIT);
		if(eBest != NO_UNIT)
			iBestStrength = std::max(1, UnitStrength(GC.getUnitInfo(eBest)));
		const int iMobilize = iAggression >= 2 ? std::max((std::max(0, iNeed - iPower) + iBestStrength - 1) / iBestStrength, std::max(std::max(iMinUnits - (int)aiUnits.size(), iMinRanged - iRanged), 1 - iCapture)) : 0;
		const int iTurn = GC.getGame().getGameTurn();
		if(iMobilize > 0 && kState.m_iMobilize == 0)
			kState.m_iMobilizeTurn = iTurn;
		if(iMobilize > 0 && iTurn - kState.m_iMobilizeTurn >= MOBILIZE_TURNS)
		{
			Log(kPlayer, "mobilization expired", CvString::format("%s at %d:%d power %d need %d sea %d", pBestTarget->getNameKey(), pBestTarget->getX(), pBestTarget->getY(), iPower, iNeed, bSeaOnly ? 1 : 0), iMobilize);
			kState.m_iMobilize = 0;
			kState.m_iMobilizePlot = -1;
			kState.m_iCooldown = iTurn + MOBILIZE_COOLDOWN;
			kState.m_iFailedPlot = pBestTarget->plot()->GetPlotIndex();
			kState.m_iFailedTurn = iTurn;
			return;
		}
		kState.m_iMobilize = iMobilize;
		kState.m_iMobilizePlot = iMobilize > 0 ? pBestTarget->plot()->GetPlotIndex() : -1;
		kState.m_iMobilizeDomain = bSeaOnly ? DOMAIN_SEA : DOMAIN_LAND;
		if(GC.getGame().getGameTurn() % 10 == 0)
			Log(kPlayer, "campaign check", CvString::format("%s at %d:%d defense %d need %d power %d units %d ranged %d capture %d candidates %d mobilize %d sea %d", pBestTarget->getNameKey(), pBestTarget->getX(), pBestTarget->getY(), iBestDefense, iNeed, iPower, (int)aiUnits.size(), iRanged, iCapture, (int)aCandidates.size(), kState.m_iMobilize, bSeaOnly ? 1 : 0), iAggression);
		return;
	}
	kState.m_iTargetPlot = pBestTarget->plot()->GetPlotIndex();
	kState.m_iEnemy = pBestTarget->getOwner();
	kState.m_iStage = 1;
	kState.m_iRallyPlot = (bSeaOnly ? pBestSeaRally : pBestRally)->plot()->GetPlotIndex();
	kState.m_iSeaRallyPlot = pBestSeaRally ? pBestSeaRally->plot()->GetPlotIndex() : -1;
	kState.m_iStartTurn = GC.getGame().getGameTurn();
	kState.m_iStageTurn = kState.m_iStartTurn;
	kState.m_iMobilize = 0;
	kState.m_aiUnits = aiUnits;
	kState.m_iStartPower = CampaignPower(kPlayer, kState);
	int iShips = 0;
	for(size_t i = 0; i < aiUnits.size(); i++)
		iShips += kPlayer.getUnit(aiUnits[i])->getDomainType() == DOMAIN_SEA ? 1 : 0;
	Log(kPlayer, "campaign launched", CvString::format("%s at %d:%d rally %s defense %d power %d aggression %d ships %d sea %d", pBestTarget->getNameKey(), pBestTarget->getX(), pBestTarget->getY(), (bSeaOnly ? pBestSeaRally : pBestRally)->getNameKey(), iBestDefense, iPower, iAggression, iShips, bSeaOnly ? 1 : 0), (int)aiUnits.size());
}
}

int HumanizedWar::Aggression(CvPlayer& kPlayer)
{
	if(CivIn(kPlayer, WARLIKE_CIVS, sizeof(WARLIKE_CIVS) / sizeof(WARLIKE_CIVS[0])))
		return 2;
	if(CivIn(kPlayer, UU_WINDOW_CIVS, sizeof(UU_WINDOW_CIVS) / sizeof(UU_WINDOW_CIVS[0])))
	{
		CvCity* pCapital = kPlayer.getCapitalCity();
		for(int iRole = 0; pCapital && iRole < NUM_ARMY_ROLES; iRole++)
		{
			const UnitTypes eUnit = BestUnitForRole(pCapital, (HumanizedArmyRole)iRole);
			if(eUnit != NO_UNIT && IsUniqueUnit(eUnit))
				return 2;
		}
	}
	return 1;
}

void HumanizedWar::DoTurn(CvPlayer& kPlayer)
{
	KillStockOperations(kPlayer);
	CvHumanizedWarState& kState = kPlayer.GetHumanizedWar();
	const int iTurn = GC.getGame().getGameTurn();
	if(SeaScouts(kPlayer) > 0)
		kState.m_iScoutTurn = iTurn;
	std::vector<int> aiAlive;
	for(size_t i = 0; i < kState.m_aiUnits.size(); i++)
	{
		const CvUnit* pUnit = kPlayer.getUnit(kState.m_aiUnits[i]);
		if(pUnit && !pUnit->isDelayedDeath())
			aiAlive.push_back(kState.m_aiUnits[i]);
	}
	kState.m_aiUnits = aiAlive;
	if(kState.m_iStage > 0)
	{
		const CvPlot* pTarget = PlotAt(kState.m_iTargetPlot);
		const CvCity* pCity = pTarget ? pTarget->getPlotCity() : NULL;
		if(pCity == NULL || pCity->getOwner() == kPlayer.GetID())
			EndCampaign(kPlayer, kState, pCity ? "captured" : "target gone", pCity != NULL, COOLDOWN_WIN);
		else if(pCity->getOwner() != kState.m_iEnemy || !IsEnemy(kPlayer, pCity->getOwner()))
			EndCampaign(kPlayer, kState, "owner changed", false, COOLDOWN_WIN);
		else if(CampaignPower(kPlayer, kState) * 100 < kState.m_iStartPower * ABORT_POWER_PERCENT)
			EndCampaign(kPlayer, kState, "too weak", false, COOLDOWN_LOSS);
		else if(kState.m_iStage == 3 && iTurn - kState.m_iStageTurn > ASSAULT_TURNS)
			EndCampaign(kPlayer, kState, "stalled", false, COOLDOWN_LOSS);
		else if(kState.m_iStage == 2)
		{
			int iStaged = 0;
			int iVolley = 0;
			int iMelee = 0;
			for(size_t i = 0; i < kState.m_aiUnits.size(); i++)
			{
				const CvUnit* pUnit = kPlayer.getUnit(kState.m_aiUnits[i]);
				if(plotDistance(pUnit->getX(), pUnit->getY(), pTarget->getX(), pTarget->getY()) > STAGE_RANGE)
					continue;
				iStaged++;
				if(pUnit->IsCanAttackRanged())
					iVolley += pUnit->GetRangeCombatDamage(NULL, const_cast<CvCity*>(pCity), false);
				else
				{
					if(!pUnit->isNoCapture())
						iMelee++;
					const int iAttack = pUnit->GetMaxAttackStrength(pUnit->plot(), pCity->plot(), NULL);
					iVolley += pUnit->getCombatDamage(iAttack, pCity->getStrengthValue(), pUnit->getDamage(), false, false, true) * MELEE_VOLLEY_PERCENT / 100;
				}
			}
			if(iStaged == 0 && iTurn - kState.m_iStageTurn >= RETARGET_TURNS)
			{
				CvCity* pBlocker = NULL;
				int iBlockerUnits = 0;
				for(int iPlayer = 0; iPlayer < MAX_MAJOR_CIVS; iPlayer++)
				{
					CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
					if(!kOther.isAlive() || !IsEnemy(kPlayer, kOther.GetID()))
						continue;
					int iCityLoop = 0;
					for(CvCity* pOther = kOther.firstCity(&iCityLoop); pOther != NULL; pOther = kOther.nextCity(&iCityLoop))
					{
						int iNear = 0;
						for(size_t i = 0; i < kState.m_aiUnits.size(); i++)
						{
							const CvUnit* pUnit = kPlayer.getUnit(kState.m_aiUnits[i]);
							if(plotDistance(pUnit->getX(), pUnit->getY(), pOther->getX(), pOther->getY()) <= STAGE_RANGE)
								iNear++;
						}
						if(iNear > iBlockerUnits)
						{
							iBlockerUnits = iNear;
							pBlocker = pOther;
						}
					}
				}
				const bool bFailed = pBlocker && pBlocker->plot()->GetPlotIndex() == kState.m_iFailedPlot && iTurn - kState.m_iFailedTurn < FAILED_TARGET_TURNS;
				if(pBlocker && !bFailed && iBlockerUnits * 100 >= (int)kState.m_aiUnits.size() * RETARGET_PERCENT)
				{
					Log(kPlayer, "campaign retarget", CvString::format("%s at %d:%d blocks %d:%d, units near %d of %d", pBlocker->getNameKey(), pBlocker->getX(), pBlocker->getY(), pTarget->getX(), pTarget->getY(), iBlockerUnits, (int)kState.m_aiUnits.size()), CampaignPower(kPlayer, kState));
					kState.m_iTargetPlot = pBlocker->plot()->GetPlotIndex();
					kState.m_iEnemy = pBlocker->getOwner();
					kState.m_iStageTurn = iTurn;
					return;
				}
			}
			const int iNeed = pCity->GetMaxHitPoints() - pCity->getDamage() + CityHeal(pCity) * VOLLEY_TURNS;
			const bool bReady = iMelee > 0 && iVolley * VOLLEY_TURNS >= iNeed;
			const bool bLate = iTurn - kState.m_iStageTurn >= (iStaged > 0 ? STAGE_TURNS : STAGE_TURNS * 2);
			if(bReady && (iStaged * 100 >= (int)kState.m_aiUnits.size() * STAGE_PERCENT || bLate))
			{
				kState.m_iStage = 3;
				kState.m_iStageTurn = iTurn;
				Log(kPlayer, "campaign assault", CvString::format("staged %d of %d volley %d need %d melee %d", iStaged, (int)kState.m_aiUnits.size(), iVolley, iNeed, iMelee), CampaignPower(kPlayer, kState));
			}
			else if(bLate)
				EndCampaign(kPlayer, kState, CvString::format("outgunned volley %d need %d melee %d", iVolley, iNeed, iMelee).c_str(), false, COOLDOWN_LOSS);
		}
		else if(kState.m_iStage == 1)
		{
			int iNear = 0;
			for(size_t i = 0; i < kState.m_aiUnits.size(); i++)
			{
				const CvUnit* pUnit = kPlayer.getUnit(kState.m_aiUnits[i]);
				const CvPlot* pRally = RallyFor(kState, pUnit);
				if(pRally && plotDistance(pUnit->getX(), pUnit->getY(), pRally->getX(), pRally->getY()) <= GATHER_RANGE)
					iNear++;
			}
			if(iNear * 100 >= (int)kState.m_aiUnits.size() * GATHER_PERCENT || iTurn - kState.m_iStageTurn >= GATHER_TURNS)
			{
				kState.m_iStage = 2;
				kState.m_iStageTurn = iTurn;
				Log(kPlayer, "campaign stage", CvString::format("gathered %d of %d", iNear, (int)kState.m_aiUnits.size()), CampaignPower(kPlayer, kState));
			}
		}
	}
	if(kState.m_iStage == 0 && iTurn >= kState.m_iCooldown)
		TryLaunch(kPlayer, kState);
}

const CvPlot* HumanizedWar::CampaignGoal(const CvPlayer& kPlayer, const CvUnit* pUnit)
{
	const CvHumanizedWarState& kState = const_cast<CvPlayer&>(kPlayer).GetHumanizedWar();
	if(kState.m_iStage == 0 || std::find(kState.m_aiUnits.begin(), kState.m_aiUnits.end(), pUnit->GetID()) == kState.m_aiUnits.end())
		return NULL;
	return kState.m_iStage == 1 ? RallyFor(kState, pUnit) : PlotAt(kState.m_iTargetPlot);
}

bool HumanizedWar::IsCampaignTarget(const CvPlayer& kPlayer, const CvPlot* pPlot)
{
	const CvHumanizedWarState& kState = const_cast<CvPlayer&>(kPlayer).GetHumanizedWar();
	return kState.m_iStage >= 2 && pPlot && pPlot->GetPlotIndex() == kState.m_iTargetPlot;
}

int HumanizedWar::PathTurns(CvUnit* pUnit, const CvPlot* pTarget, const CvPlot** ppStep)
{
	int iTurns = 0;
	if(ppStep)
		*ppStep = NULL;
	if(pUnit->GeneratePath(pTarget, 0, false, &iTurns))
	{
		if(ppStep)
			*ppStep = pUnit->GetPathEndTurnPlot();
		return iTurns;
	}
	const bool bSea = pUnit->getDomainType() == DOMAIN_SEA;
	int iBest = MAX_INT;
	for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
	{
		const CvPlot* pAdjacent = plotDirection(pTarget->getX(), pTarget->getY(), (DirectionTypes)iDir);
		if(pAdjacent == NULL || pAdjacent->isImpassable() || pAdjacent->isWater() != bSea || pAdjacent->isCity())
			continue;
		if(pUnit->GeneratePath(pAdjacent, 0, false, &iTurns) && iTurns < iBest)
		{
			iBest = iTurns;
			if(ppStep)
				*ppStep = pUnit->GetPathEndTurnPlot();
		}
	}
	return iBest;
}

bool HumanizedWar::IsAssault(const CvPlayer& kPlayer)
{
	return const_cast<CvPlayer&>(kPlayer).GetHumanizedWar().m_iStage == 3;
}

bool HumanizedWar::IsMobilizing(CvPlayer& kPlayer, const CvCity* pCity, bool bSea)
{
	const CvHumanizedWarState& kState = kPlayer.GetHumanizedWar();
	const CvPlot* pTarget = PlotAt(kState.m_iMobilizePlot);
	if(kState.m_iMobilize <= 0 || pTarget == NULL || (kState.m_iMobilizeDomain == DOMAIN_SEA) != bSea)
		return false;
	const int iMinWater = GC.getMIN_WATER_SIZE_FOR_OCEAN();
	if(bSea ? !(pCity->isCoastal(iMinWater) && ShareWater(pCity->plot(), pTarget)) : pCity->getArea() != pTarget->getArea())
		return false;
	const int iDistance = plotDistance(pCity->getX(), pCity->getY(), pTarget->getX(), pTarget->getY());
	int iCloser = 0;
	int iLoop = 0;
	for(const CvCity* pLoop = kPlayer.firstCity(&iLoop); pLoop != NULL; pLoop = kPlayer.nextCity(&iLoop))
	{
		if(pLoop == pCity || plotDistance(pLoop->getX(), pLoop->getY(), pTarget->getX(), pTarget->getY()) >= iDistance)
			continue;
		if(bSea ? (pLoop->isCoastal(iMinWater) && ShareWater(pLoop->plot(), pTarget)) : pLoop->getArea() == pTarget->getArea())
			iCloser++;
	}
	return iCloser < MOBILIZE_CITIES && kPlayer.GetTreasury()->CalculateBaseNetGold() >= 0;
}

void HumanizedWar::ChooseConquest(CvPlayer& kPlayer, CvCity* pCity)
{
	const bool bValuable = pCity->IsOriginalMajorCapital() || pCity->getNumWorldWonders() > 0;
	const int iAsPuppet = kPlayer.GetHappiness() - kPlayer.GetUnhappiness(NULL, pCity);
	const int iAsAnnexed = kPlayer.GetHappiness() - kPlayer.GetUnhappiness(pCity, NULL);
	if(!bValuable && iAsPuppet <= RAZE_HAPPINESS && pCity->getPopulation() <= RAZE_MAX_POPULATION && kPlayer.canRaze(pCity))
	{
		Log(kPlayer, "conquest", CvString::format("raze %s pop %d happiness as puppet %d", pCity->getNameKey(), pCity->getPopulation(), iAsPuppet), 0);
		pCity->doTask(TASK_RAZE);
		return;
	}
	const bool bKeep = pCity->getOriginalOwner() == kPlayer.GetID() || (bValuable && !kPlayer.GetPlayerTraits()->IsNoAnnexing() && iAsAnnexed >= ANNEX_HAPPINESS_MARGIN);
	Log(kPlayer, "conquest", CvString::format("%s %s pop %d happiness as puppet %d annexed %d", bKeep ? "annex" : "puppet", pCity->getNameKey(), pCity->getPopulation(), iAsPuppet, iAsAnnexed), bValuable ? 1 : 0);
	if(!bKeep)
		pCity->DoCreatePuppet();
}

UnitTypes HumanizedWar::SeaScoutToBuild(CvPlayer& kPlayer, CvCity* pCity)
{
	if(!HasCampaigns(kPlayer) || GC.getGame().isOption(GAMEOPTION_ALWAYS_PEACE) || !pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()) || SeaScouts(kPlayer) > 0)
		return NO_UNIT;
	if(GC.getGame().getGameTurn() - kPlayer.GetHumanizedWar().m_iScoutTurn < SEA_SCOUT_INTERVAL)
		return NO_UNIT;
	int iLoop = 0;
	for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(IsShip(&pUnit->getUnitInfo()))
			return NO_UNIT;
	}
	const CvTeam& kTeam = GET_TEAM(kPlayer.getTeam());
	bool bUnknown = false;
	for(int iPlayer = 0; iPlayer < MAX_MAJOR_CIVS && !bUnknown; iPlayer++)
	{
		const CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || kOther.getTeam() == kPlayer.getTeam() || kOther.getNumCities() == 0)
			continue;
		if(!kTeam.isHasMet(kOther.getTeam()))
		{
			bUnknown = true;
			continue;
		}
		if(!IsEnemy(kPlayer, kOther.GetID()))
			continue;
		bUnknown = true;
		int iLoop = 0;
		for(const CvCity* pCity = kOther.firstCity(&iLoop); pCity != NULL && bUnknown; pCity = kOther.nextCity(&iLoop))
			bUnknown = !pCity->plot()->isRevealed(kPlayer.getTeam());
	}
	if(!bUnknown)
		return NO_UNIT;
	UnitTypes eBest = NO_UNIT;
	int iBestCost = 0;
	for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		const CvUnitEntry* pkUnit = GC.getUnitInfo((UnitTypes)iI);
		if(pkUnit == NULL || pkUnit->GetDomainType() != DOMAIN_SEA || !pkUnit->GetUnitAIType(UNITAI_EXPLORE_SEA) || pkUnit->GetProductionCost() > SEA_SCOUT_MAX_COST || !pCity->canTrain((UnitTypes)iI))
			continue;
		if(pkUnit->GetProductionCost() > iBestCost)
		{
			iBestCost = pkUnit->GetProductionCost();
			eBest = (UnitTypes)iI;
		}
	}
	return eBest;
}

UnitTypes HumanizedWar::ShipToBuild(CvPlayer& kPlayer, CvCity* pCity, const HumanizedArmyPlan& kPlan)
{
	if(kPlan.iNavy >= kPlan.iNavyTarget || !pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()) || !HasSeaTarget(kPlayer, pCity))
		return NO_UNIT;
	const UnitTypes eRanged = BestShip(pCity, true);
	const UnitTypes eMelee = BestShip(pCity, false);
	if(eRanged == NO_UNIT)
		return eMelee;
	const bool bRanged = kPlan.iNavyRanged * 3 < (kPlan.iNavy + 1) * 2;
	return bRanged || eMelee == NO_UNIT ? eRanged : eMelee;
}

int HumanizedWar::TechWarValue(CvPlayer& kPlayer, TechTypes eTech)
{
	CvCity* pCapital = kPlayer.getCapitalCity();
	if(pCapital == NULL || Aggression(kPlayer) < 2)
		return 0;
	int aiBest[NUM_ARMY_ROLES];
	for(int iRole = 0; iRole < NUM_ARMY_ROLES; iRole++)
	{
		const UnitTypes eBest = BestUnitForRole(pCapital, (HumanizedArmyRole)iRole);
		aiBest[iRole] = eBest != NO_UNIT ? UnitStrength(GC.getUnitInfo(eBest)) : 0;
	}
	const CvCivilizationInfo& kCiv = kPlayer.getCivilizationInfo();
	CvCity* pPort = NULL;
	int iLoop = 0;
	for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL && pPort == NULL && HasCampaigns(kPlayer); pCity = kPlayer.nextCity(&iLoop))
	{
		if(pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
			pPort = pCity;
	}
	int aiBestShip[2] = {0, 0};
	for(int iRanged = 0; iRanged < 2 && pPort; iRanged++)
	{
		const UnitTypes eShip = BestShip(pPort, iRanged == 1);
		aiBestShip[iRanged] = eShip != NO_UNIT ? UnitStrength(GC.getUnitInfo(eShip)) : 0;
	}
	int iValue = 0;
	for(int iClass = 0; iClass < GC.getNumUnitClassInfos(); iClass++)
	{
		const UnitTypes eUnit = (UnitTypes)kCiv.getCivilizationUnits(iClass);
		const CvUnitEntry* pkUnit = eUnit != NO_UNIT ? GC.getUnitInfo(eUnit) : NULL;
		if(pPort && IsShip(pkUnit) && pkUnit->GetPrereqAndTech() == eTech)
		{
			const int iRanged = pkUnit->GetRangedCombat() > 0 ? 1 : 0;
			const int iStrength = UnitStrength(pkUnit);
			if(iStrength > aiBestShip[iRanged])
				iValue = std::max(iValue, (iRanged ? TECH_RANGED_VALUE : TECH_MELEE_VALUE / 2) * std::min(100, (iStrength - aiBestShip[iRanged]) * 100 / std::max(1, aiBestShip[iRanged])) / 100);
			continue;
		}
		if(!IsArmyUnit(pkUnit) || pkUnit->GetPrereqAndTech() != eTech)
			continue;
		const HumanizedArmyRole eRole = RoleOf(pkUnit);
		const int iStrength = UnitStrength(pkUnit);
		if(iStrength <= aiBest[eRole])
			continue;
		int iThis = 0;
		if(eRole == ARMY_ROLE_SIEGE)
			iThis = aiBest[eRole] == 0 ? TECH_SIEGE_VALUE : TECH_SIEGE_VALUE / 2;
		else
			iThis = (eRole == ARMY_ROLE_MELEE ? TECH_MELEE_VALUE : TECH_RANGED_VALUE) * std::min(100, (iStrength - aiBest[eRole]) * 100 / std::max(1, aiBest[eRole])) / 100;
		if(IsUniqueUnit(eUnit))
			iThis += TECH_UNIQUE_VALUE;
		iValue = std::max(iValue, iThis);
	}
	return iValue;
}
