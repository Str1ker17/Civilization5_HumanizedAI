#include "CvGameCoreDLLPCH.h"
#include "CvGameCoreUtils.h"
#include "CvAIOperation.h"
#include "CvDiplomacyAI.h"
#include "HumanizedEconomy.h"
#include "HumanizedJournal.h"
#include "HumanizedPlan.h"
#include "HumanizedTactics.h"
#include "HumanizedWar.h"
#include "LintFree.h"

namespace
{
const int WAR_STATE_VERSION = 8;
const int THREAT_RANGE = 6;
const int THREAT_MARGIN_PERCENT = 120;
const int RANGED_SHARE_PERCENT = 50;
const int UPKEEP_CAP = 15;
const int UPKEEP_CAP_THREAT = 35;
const int PARITY_PERCENT = 80;
const int PARITY_PERCENT_WARLIKE = 120;
const int UNIQUE_UNIT_PERCENT = 125;
const int BORDER_CITY_RANGE = 8;
const int CAMPAIGN_RANGE = 12;
const int CAMPAIGN_UNIT_RANGE = 15;
const int GATHER_RANGE = 3;
const int STAGE_RANGE = 4;
const int DEFENDER_RANGE = 2;
const int SIEGE_RING = 3;
const int NAVAL_RANGE = 15;
const int NAVAL_UNIT_RANGE = 20;
const int NAVY_BASE = 3;
const int SEA_DISTANCE_PENALTY = 4;
const int SEA_SCOUT_MAX_COST = 150;
const int SEA_SCOUT_INTERVAL = 25;
const int SHIP_PATH_TURNS = 10;
const int RETARGET_PERCENT = 50;
const int LAND_PATH_TURNS = 10;
const int LAND_UNIT_PATH_TURNS = 12;
const int LAUNCH_CHECKS = 4;
const int ANNEX_HAPPINESS_MARGIN = 5;
const int RAZE_MAX_POPULATION = 6;
const int RAZE_HAPPINESS = -6;
const int CITY_DEFENSE_FACTOR = 2;
const int SUPPORT_RANGE = 4;
const int CAMPAIGN_MAX_UNITS = 12;
const int SIEGE_WANTED = 2;
const int WEAK_MIGHT_PERCENT = 60;
const int SCIENCE_LEAD_TECHS = 3;
const int RUNAWAY_LEAD_TECHS = 5;
const int WINDOW_PREP_TURNS = 10;
const int WINDOW_BEELINE_TURNS = 20;
const int WINDOW_UNIQUE_WANTED = 4;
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

bool CivIn(const CvPlayer& kPlayer, const char* const* aszCivs, int iCount);

TechTypes UniqueTech(CvPlayer& kPlayer, bool bKnown)
{
	if(!CivIn(kPlayer, UU_WINDOW_CIVS, sizeof(UU_WINDOW_CIVS) / sizeof(UU_WINDOW_CIVS[0])))
		return NO_TECH;
	const CvTeamTechs* pTeamTechs = GET_TEAM(kPlayer.getTeam()).GetTeamTechs();
	const CvCivilizationInfo& kCiv = kPlayer.getCivilizationInfo();
	TechTypes eBest = NO_TECH;
	int iBestCost = 0;
	for(int iClass = 0; iClass < GC.getNumUnitClassInfos(); iClass++)
	{
		const UnitTypes eUnit = (UnitTypes)kCiv.getCivilizationUnits(iClass);
		const CvUnitEntry* pkUnit = eUnit != NO_UNIT ? GC.getUnitInfo(eUnit) : NULL;
		if(!IsArmyUnit(pkUnit) || !IsUniqueUnit(eUnit))
			continue;
		const TechTypes eTech = (TechTypes)pkUnit->GetPrereqAndTech();
		const TechTypes eObsolete = (TechTypes)pkUnit->GetObsoleteTech();
		if(eTech == NO_TECH || pTeamTechs->HasTech(eTech) != bKnown || (eObsolete != NO_TECH && pTeamTechs->HasTech(eObsolete)))
			continue;
		const int iCost = kPlayer.GetPlayerTechs()->GetResearchCost(eTech);
		if(eBest == NO_TECH || (bKnown ? iCost > iBestCost : iCost < iBestCost))
		{
			eBest = eTech;
			iBestCost = iCost;
		}
	}
	return eBest;
}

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

int BestSeenDefender(const CvPlayer& kPlayer)
{
	int iBest = 0;
	const TeamTypes eTeam = kPlayer.getTeam();
	for(int iPlayer = 0; iPlayer < MAX_MAJOR_CIVS; iPlayer++)
	{
		const CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || kOther.getTeam() == eTeam || !GET_TEAM(eTeam).isHasMet(kOther.getTeam()))
			continue;
		int iLoop = 0;
		for(const CvUnit* pUnit = kOther.firstUnit(&iLoop); pUnit != NULL; pUnit = kOther.nextUnit(&iLoop))
		{
			if(pUnit->getDomainType() == DOMAIN_LAND && pUnit->IsCombatUnit() && pUnit->plot()->isVisible(eTeam) && !pUnit->isInvisible(eTeam, false))
				iBest = std::max(iBest, pUnit->GetBaseCombatStrength());
		}
	}
	return iBest;
}

int WindowRole(CvPlayer& kPlayer)
{
	if(GC.getGame().isOption(GAMEOPTION_ALWAYS_PEACE) || !CivIn(kPlayer, UU_WINDOW_CIVS, sizeof(UU_WINDOW_CIVS) / sizeof(UU_WINDOW_CIVS[0])))
		return NUM_ARMY_ROLES;
	const CvHumanizedWarState& kState = kPlayer.GetHumanizedWar();
	CvCity* pCapital = kPlayer.getCapitalCity();
	if(pCapital == NULL || kState.m_iWindowTech == NO_TECH)
		return NUM_ARMY_ROLES;
	const int iDefender = BestSeenDefender(kPlayer);
	for(int iRole = 0; iRole < NUM_ARMY_ROLES; iRole++)
	{
		const UnitTypes eUnit = HumanizedWar::BestUnitForRole(pCapital, (HumanizedArmyRole)iRole);
		if(eUnit != NO_UNIT && IsUniqueUnit(eUnit) && UnitStrength(GC.getUnitInfo(eUnit)) > iDefender)
			return iRole;
	}
	return NUM_ARMY_ROLES;
}

int WindowState(CvPlayer& kPlayer)
{
	if(GC.getGame().isOption(GAMEOPTION_ALWAYS_PEACE))
		return 0;
	if(WindowRole(kPlayer) != NUM_ARMY_ROLES)
		return 2;
	const TechTypes eNext = UniqueTech(kPlayer, false);
	return eNext != NO_TECH && HumanizedEconomy::ResearchLeft(kPlayer, eNext) <= (long long)std::max(1, kPlayer.GetScience()) * WINDOW_PREP_TURNS ? 1 : 0;
}

int ParityUnits(CvPlayer& kPlayer, UnitTypes eBest)
{
	if(GC.getGame().isOption(GAMEOPTION_ALWAYS_PEACE) || eBest == NO_UNIT)
		return 0;
	int iSum = 0;
	int iCount = 0;
	for(int iPlayer = 0; iPlayer < MAX_MAJOR_CIVS; iPlayer++)
	{
		const CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || kOther.GetID() == kPlayer.GetID() || kOther.getNumCities() == 0)
			continue;
		iSum += HumanizedPlan::ArmyStrength(kPlayer, kOther);
		iCount++;
	}
	if(iCount == 0)
		return 0;
	const int iWanted = iSum / iCount * (HumanizedWar::Aggression(kPlayer) >= 2 ? PARITY_PERCENT_WARLIKE : PARITY_PERCENT) / 100;
	const int iGap = iWanted - HumanizedPlan::ArmyStrength(kPlayer, kPlayer);
	const int iPower = std::max(1, GC.getUnitInfo(eBest)->GetPower());
	return iGap > 0 ? (iGap + iPower - 1) / iPower : 0;
}

int CityVolley(const CvUnit* pUnit, const CvCity* pCity)
{
	if(pUnit->IsCanAttackRanged())
		return pUnit->GetRangeCombatDamage(NULL, const_cast<CvCity*>(pCity), false);
	if(!pUnit->IsCityAttackOnly())
		return 0;
	const int iAttack = pUnit->GetMaxAttackStrength(pUnit->plot(), pCity->plot(), NULL);
	return pUnit->getCombatDamage(iAttack, pCity->getStrengthValue(), pUnit->getDamage(), false, false, true);
}

int StrengthRatio1000(int iAttack, int iDefense)
{
	const bool bWeaker = iDefense > iAttack;
	const long long iHigh = std::max(1, bWeaker ? iDefense : iAttack);
	const long long iLow = std::max(1, bWeaker ? iAttack : iDefense);
	const long long iBase = (iHigh * 1000 / iLow + 3000) / 4;
	const long long iPow = iBase * iBase / 1000 * iBase / 1000 * iBase / 1000;
	const long long iRatio = (iPow + 1000) / 2;
	return (int)(bWeaker ? 1000000 / iRatio : iRatio);
}

int DamageEstimate(int iAttack, int iDefense, bool bRanged, bool bAtCity)
{
	const int iMin = bRanged ? GC.getRANGE_ATTACK_SAME_STRENGTH_MIN_DAMAGE() : GC.getATTACK_SAME_STRENGTH_MIN_DAMAGE();
	const int iExtra = bRanged ? GC.getRANGE_ATTACK_SAME_STRENGTH_POSSIBLE_EXTRA_DAMAGE() : GC.getATTACK_SAME_STRENGTH_POSSIBLE_EXTRA_DAMAGE();
	int iDamage = (iMin + (iExtra - 1) / 2) * StrengthRatio1000(iAttack, iDefense) / 1000;
	if(!bRanged && bAtCity)
		iDamage = iDamage * GC.getATTACKING_CITY_MELEE_DAMAGE_MOD() / 100;
	return std::max(1, iDamage / 100);
}

int CityCounterEstimate(int iCityStrength, int iAttack)
{
	const int iBase = GC.getATTACK_SAME_STRENGTH_MIN_DAMAGE() + (GC.getATTACK_SAME_STRENGTH_POSSIBLE_EXTRA_DAMAGE() - 1) / 2;
	return std::max(1, iBase * StrengthRatio1000(iCityStrength, iAttack) / 1000 * GC.getCITY_ATTACKING_DAMAGE_MOD() / 100 / 100);
}

bool TypePromotion(const CvUnitEntry* pkUnit, bool bCityAttackOnly, bool bNoCapture, int& iCityAttack)
{
	bool bFound = false;
	iCityAttack = 0;
	for(int iP = 0; iP < GC.getNumPromotionInfos(); iP++)
	{
		const CvPromotionEntry* pkPromotion = GC.getPromotionInfo((PromotionTypes)iP);
		if(pkPromotion == NULL || !pkUnit->GetFreePromotions(iP))
			continue;
		iCityAttack += pkPromotion->GetCityAttackPercent();
		if((bCityAttackOnly && pkPromotion->IsCityAttackOnly()) || (bNoCapture && pkPromotion->IsNoCapture()))
			bFound = true;
	}
	return bFound;
}

bool TypeCaptures(const CvUnitEntry* pkUnit)
{
	int iCityAttack = 0;
	return pkUnit->GetRangedCombat() == 0 && !TypePromotion(pkUnit, false, true, iCityAttack);
}

int TypeVolley(const CvPlayer& kPlayer, UnitTypes eUnit, const CvCity* pCity)
{
	int iBest = 0;
	int iLoop = 0;
	for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pUnit->getUnitType() == eUnit && !pUnit->isDelayedDeath())
			iBest = std::max(iBest, CityVolley(pUnit, pCity));
	}
	if(iBest > 0)
		return iBest;
	const CvUnitEntry* pkUnit = GC.getUnitInfo(eUnit);
	const bool bRanged = pkUnit->GetRangedCombat() > 0;
	int iCityAttack = 0;
	const bool bCityOnly = TypePromotion(pkUnit, true, false, iCityAttack);
	if(!bRanged && !bCityOnly)
		return 0;
	const int iStrength = (bRanged ? pkUnit->GetRangedCombat() : pkUnit->GetCombat()) * (100 + iCityAttack);
	return DamageEstimate(iStrength, pCity->getStrengthValue(), bRanged, true);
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
bool LandPathShort(CvPlayer& kPlayer, CvCity* pFrom, const CvCity* pTarget);
CvCity* CityAt(int iPlot);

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
			if(!pCity->plot()->isRevealed(kPlayer.getTeam()))
				continue;
			int iDistance = 0;
			CvCity* pRally = NearestOwnCity(kPlayer, pCity->plot(), iDistance);
			if(pRally && LandPathShort(kPlayer, pRally, pCity))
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

bool EnemyUnknown(const CvPlayer& kPlayer)
{
	const CvTeam& kTeam = GET_TEAM(kPlayer.getTeam());
	for(int iPlayer = 0; iPlayer < MAX_MAJOR_CIVS; iPlayer++)
	{
		const CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || kOther.getTeam() == kPlayer.getTeam() || kOther.getNumCities() == 0)
			continue;
		if(!kTeam.isHasMet(kOther.getTeam()))
			return true;
		if(!IsEnemy(kPlayer, kOther.GetID()))
			continue;
		bool bRevealed = false;
		int iLoop = 0;
		for(const CvCity* pCity = kOther.firstCity(&iLoop); pCity != NULL && !bRevealed; pCity = kOther.nextCity(&iLoop))
			bRevealed = pCity->plot()->isRevealed(kPlayer.getTeam());
		if(!bRevealed)
			return true;
	}
	return false;
}

bool NeedsSeaScout(CvPlayer& kPlayer)
{
	if(!HumanizedWar::HasCampaigns(kPlayer) || GC.getGame().isOption(GAMEOPTION_ALWAYS_PEACE) || SeaScouts(kPlayer) > 0)
		return false;
	if(GC.getGame().getGameTurn() - kPlayer.GetHumanizedWar().m_iScoutTurn < SEA_SCOUT_INTERVAL)
		return false;
	return EnemyUnknown(kPlayer);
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
	m_iWon = 0;
	m_iLost = 0;
	m_iSeaRallyPlot = -1;
	m_iScoutTurn = -SEA_SCOUT_INTERVAL;
	m_iWindowTech = NO_TECH;
	m_iWindowTurn = 0;
	m_iLastDistance = MAX_INT;
	m_aiUnits.clear();
	m_iSeenPlot = -1;
	m_iSeenOwner = -1;
	m_aiSeenUnits.clear();
	m_aiSeenAt.clear();
}

void CvHumanizedWarState::Read(FDataStream& kStream)
{
	Reset();
	int iVersion = 0;
	int iUnused = 0;
	kStream >> iVersion;
	kStream >> m_iTargetPlot;
	kStream >> m_iEnemy;
	kStream >> m_iStage;
	kStream >> m_iRallyPlot;
	kStream >> m_iStartTurn;
	kStream >> m_iStageTurn;
	if(iVersion >= 7)
	{
		kStream >> m_iWon;
		kStream >> m_iLost;
		kStream >> m_iSeaRallyPlot;
		kStream >> m_iScoutTurn;
		kStream >> m_iWindowTech;
		kStream >> m_iWindowTurn;
		kStream >> m_iLastDistance;
	}
	else
	{
		kStream >> iUnused;
		kStream >> iUnused;
		kStream >> m_iWon;
		kStream >> m_iLost;
		kStream >> iUnused;
		if(iVersion >= 2)
		{
			kStream >> iUnused;
			kStream >> iUnused;
			kStream >> iUnused;
			kStream >> m_iSeaRallyPlot;
		}
		if(iVersion >= 3)
			kStream >> m_iScoutTurn;
		if(iVersion >= 4)
		{
			kStream >> iUnused;
			kStream >> iUnused;
		}
		if(iVersion >= 5)
		{
			kStream >> m_iWindowTech;
			kStream >> m_iWindowTurn;
		}
		if(iVersion >= 6)
			kStream >> iUnused;
	}
	int iCount = 0;
	kStream >> iCount;
	for(int i = 0; i < iCount; i++)
	{
		int iID = 0;
		kStream >> iID;
		m_aiUnits.push_back(iID);
	}
	if(iVersion >= 8)
	{
		kStream >> m_iSeenPlot;
		kStream >> m_iSeenOwner;
		kStream >> iCount;
		for(int i = 0; i < iCount; i++)
		{
			int iID = 0;
			int iAt = 0;
			kStream >> iID;
			kStream >> iAt;
			m_aiSeenUnits.push_back(iID);
			m_aiSeenAt.push_back(iAt);
		}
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
	kStream << m_iWon;
	kStream << m_iLost;
	kStream << m_iSeaRallyPlot;
	kStream << m_iScoutTurn;
	kStream << m_iWindowTech;
	kStream << m_iWindowTurn;
	kStream << m_iLastDistance;
	kStream << (int)m_aiUnits.size();
	for(size_t i = 0; i < m_aiUnits.size(); i++)
		kStream << m_aiUnits[i];
	kStream << m_iSeenPlot;
	kStream << m_iSeenOwner;
	kStream << (int)m_aiSeenUnits.size();
	for(size_t i = 0; i < m_aiSeenUnits.size(); i++)
	{
		kStream << m_aiSeenUnits[i];
		kStream << m_aiSeenAt[i];
	}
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
	return IsActive(kPlayer);
}

bool HumanizedWar::NeedsLandScout(const CvPlayer& kPlayer)
{
	if(!HasCampaigns(kPlayer) || GC.getGame().isOption(GAMEOPTION_ALWAYS_PEACE))
		return false;
	bool bEnemy = false;
	for(int iPlayer = 0; iPlayer < MAX_MAJOR_CIVS && !bEnemy; iPlayer++)
	{
		const CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		bEnemy = kOther.isAlive() && IsEnemy(kPlayer, kOther.GetID());
	}
	return bEnemy && !HasLandTarget(const_cast<CvPlayer&>(kPlayer));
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
	int iUnique = 0;
	for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pUnit->isDelayedDeath() || !IsArmyUnit(&pUnit->getUnitInfo()))
			continue;
		kPlan.iPower += std::max(pUnit->GetBaseCombatStrength(), pUnit->GetBaseRangedCombatStrength());
		aiRoles[RoleOf(&pUnit->getUnitInfo())]++;
		if(IsUniqueUnit(pUnit->getUnitType()))
			iUnique++;
		iArmyUnits++;
	}
	int iBestStrength = 8;
	for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		const UnitTypes eUnit = pCity->getProductionUnit();
		const CvUnitEntry* pkUnit = eUnit != NO_UNIT ? GC.getUnitInfo(eUnit) : NULL;
		if(IsArmyUnit(pkUnit))
		{
			aiRoles[RoleOf(pkUnit)]++;
			if(IsUniqueUnit(eUnit))
				iUnique++;
		}
	}
	CvCity* pCapital = kPlayer.getCapitalCity();
	const UnitTypes eBest = pCapital ? BestUnitForRole(pCapital, ARMY_ROLE_MELEE) : NO_UNIT;
	if(eBest != NO_UNIT)
		iBestStrength = std::max(1, UnitStrength(GC.getUnitInfo(eBest)));
	const int iGap = std::max(0, kPlan.iThreat * THREAT_MARGIN_PERCENT / 100 - kPlan.iPower);
	const int iExtra = std::min((iGap + iBestStrength - 1) / iBestStrength, iCities * 2 + 2);
	const int iParity = std::min(ParityUnits(kPlayer, eBest), iCities * 2 + 2);
	const CvHumanizedWarState& kState = kPlayer.GetHumanizedWar();
	const bool bOffense = HumanizedPlan::Target(kPlayer) != NULL || kState.m_iStage > 0;
	kPlan.iTarget = iBase + std::max(iExtra, iParity);
	if(bOffense)
		kPlan.iTarget = std::max(kPlan.iTarget, iArmyUnits);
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
	const int iWindowRole = WindowRole(kPlayer);
	if(iWindowRole != NUM_ARMY_ROLES && iUnique < WINDOW_UNIQUE_WANTED)
		kPlan.eRole = (HumanizedArmyRole)iWindowRole;
	kPlan.iNavy = 0;
	kPlan.iNavyRanged = 0;
	kPlan.iNavyTarget = 0;
	if(!HasCampaigns(kPlayer) || (kState.m_iStage == 0 && Aggression(kPlayer) < 2))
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
	if(HasSeaTarget(kPlayer, NULL) && (CanBuildShips(kPlayer, true) || !HasLandTarget(kPlayer)))
		kPlan.iNavyTarget = NAVY_BASE;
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

void EndCampaign(CvPlayer& kPlayer, CvHumanizedWarState& kState, const char* szWhy, bool bWon)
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
	const int iWindowTech = kState.m_iWindowTech;
	const int iWindowTurn = kState.m_iWindowTurn;
	kState.Reset();
	kState.m_iWindowTech = iWindowTech;
	kState.m_iWindowTurn = iWindowTurn;
	kState.m_iWon = iWon;
	kState.m_iLost = iLost;
	kState.m_iScoutTurn = iScoutTurn;
	HumanizedPlan::NoteCampaignEnd(kPlayer, pTarget, bWon);
}

int Motive(const CvPlayer& kPlayer, const CvPlayer& kOther)
{
	const PlayerTypes eOther = kOther.GetID();
	int iMotive = 0;
	if(kPlayer.GetDiplomacyAI()->GetLandDisputeLevel(eOther) >= DISPUTE_LEVEL_STRONG || kOther.GetDiplomacyAI()->IsDenouncedPlayer(kPlayer.GetID()))
		iMotive |= 1;
	int iLoop = 0;
	bool bNeighbor = false;
	for(const CvCity* pCity = kOther.firstCity(&iLoop); pCity != NULL; pCity = kOther.nextCity(&iLoop))
	{
		if(pCity->getOriginalOwner() == kPlayer.GetID())
			iMotive |= 1;
		int iOwnLoop = 0;
		for(const CvCity* pOwn = kPlayer.firstCity(&iOwnLoop); pOwn != NULL && !bNeighbor; pOwn = kPlayer.nextCity(&iOwnLoop))
			bNeighbor = plotDistance(pOwn->getX(), pOwn->getY(), pCity->getX(), pCity->getY()) <= CAMPAIGN_RANGE;
	}
	if(bNeighbor && kOther.GetMilitaryMight() * 100 <= kPlayer.GetMilitaryMight() * WEAK_MIGHT_PERCENT)
		iMotive |= 2;
	const int iTechs = GET_TEAM(kOther.getTeam()).GetTeamTechs()->GetNumTechsKnown();
	bool bLeader = iTechs >= GET_TEAM(kPlayer.getTeam()).GetTeamTechs()->GetNumTechsKnown() + SCIENCE_LEAD_TECHS;
	for(int iPlayer = 0; iPlayer < MAX_MAJOR_CIVS && bLeader; iPlayer++)
	{
		const CvPlayer& kThird = GET_PLAYER((PlayerTypes)iPlayer);
		if(kThird.isAlive() && kThird.getTeam() != kOther.getTeam() && GET_TEAM(kThird.getTeam()).GetTeamTechs()->GetNumTechsKnown() > iTechs)
			bLeader = false;
	}
	if(bLeader)
		iMotive |= 4;
	if(bLeader && iTechs >= GET_TEAM(kPlayer.getTeam()).GetTeamTechs()->GetNumTechsKnown() + RUNAWAY_LEAD_TECHS)
		iMotive |= 8;
	return iMotive;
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

bool LandPathShort(CvPlayer& kPlayer, CvCity* pFrom, const CvCity* pTarget)
{
	CvStepPathFinder& kFinder = GC.getStepFinder();
	if(!kFinder.DoesPathExist(kPlayer.GetID(), pTarget->getOwner(), pFrom->plot(), pTarget->plot()))
		return false;
	int iSteps = -1;
	for(const CvAStarNode* pNode = kFinder.GetLastNode(); pNode != NULL; pNode = pNode->m_pParent)
		iSteps++;
	const UnitTypes eUnit = HumanizedWar::BestUnitForRole(pFrom, ARMY_ROLE_MELEE);
	const CvUnitEntry* pkUnit = eUnit != NO_UNIT ? GC.getUnitInfo(eUnit) : NULL;
	const int iMoves = std::max(1, pkUnit ? pkUnit->GetMoves() : 1);
	return (iSteps + iMoves - 1) / iMoves <= LAND_PATH_TURNS;
}

const CvPlot* RallyFor(const CvHumanizedWarState& kState, const CvUnit* pUnit)
{
	if(pUnit->getDomainType() == DOMAIN_SEA && kState.m_iSeaRallyPlot >= 0)
		return PlotAt(kState.m_iSeaRallyPlot);
	return PlotAt(kState.m_iRallyPlot);
}

void AssignSeaScout(CvPlayer& kPlayer, CvHumanizedWarState& kState)
{
	if(!NeedsSeaScout(kPlayer))
		return;
	CvUnit* pBest = NULL;
	int iLoop = 0;
	for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pUnit->isDelayedDeath() || !IsShip(&pUnit->getUnitInfo()) || !pUnit->getUnitInfo().GetUnitAIType(UNITAI_EXPLORE_SEA))
			continue;
		if(std::find(kState.m_aiUnits.begin(), kState.m_aiUnits.end(), pUnit->GetID()) != kState.m_aiUnits.end())
			continue;
		if(pBest == NULL || (pBest->isTerrainImpassable(TERRAIN_OCEAN) && !pUnit->isTerrainImpassable(TERRAIN_OCEAN)))
			pBest = pUnit;
	}
	if(pBest == NULL)
		return;
	pBest->AI_setUnitAIType(UNITAI_EXPLORE_SEA);
	kState.m_iScoutTurn = GC.getGame().getGameTurn();
	Log(kPlayer, "sea scout assigned", CvString::format("%s at %d:%d", pBest->getUnitInfo().GetType(), pBest->getX(), pBest->getY()), pBest->GetID());
}

void ReleaseSeaScouts(CvPlayer& kPlayer)
{
	int iLoop = 0;
	for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pUnit->isDelayedDeath() || pUnit->AI_getUnitAIType() != UNITAI_EXPLORE_SEA || !IsShip(&pUnit->getUnitInfo()))
			continue;
		const UnitAITypes eAI = pUnit->getUnitInfo().GetRangedCombat() > 0 ? UNITAI_ASSAULT_SEA : UNITAI_ATTACK_SEA;
		pUnit->AI_setUnitAIType(eAI);
		Log(kPlayer, "sea scout released", CvString::format("%s at %d:%d", pUnit->getUnitInfo().GetType(), pUnit->getX(), pUnit->getY()), pUnit->GetID());
	}
}

bool ServesSiege(const CvCity* pCity, const HumanizedSiege& kSiege, const CvUnitEntry* pkUnit)
{
	if(pkUnit == NULL)
		return false;
	if(IsShip(pkUnit))
		return kSiege.pSeaRally != NULL && pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()) && ShareWater(pCity->plot(), kSiege.pTarget->plot());
	return IsArmyUnit(pkUnit) && !kSiege.bSea && pCity->getArea() == kSiege.pTarget->getArea();
}

int CappedVolley(const HumanizedSiege& kSiege)
{
	int iVolley = kSiege.iVolley;
	if(kSiege.iPositions >= 0 && (int)kSiege.aiShots.size() * 2 > kSiege.iPositions)
	{
		std::vector<int> aiShots = kSiege.aiShots;
		std::sort(aiShots.begin(), aiShots.end(), std::greater<int>());
		int iShots = 0;
		int iKept = 0;
		for(size_t i = 0; i < aiShots.size(); i++)
		{
			iShots += aiShots[i];
			if((int)i * 2 + 2 <= kSiege.iPositions)
				iKept += aiShots[i];
			else if((int)i * 2 + 1 == kSiege.iPositions)
				iKept += aiShots[i] / 2;
		}
		iVolley += iKept - iShots;
	}
	if(kSiege.iClosePositions >= 0 && (int)kSiege.aiClose.size() > kSiege.iClosePositions)
	{
		std::vector<int> aiClose = kSiege.aiClose;
		std::sort(aiClose.begin(), aiClose.end(), std::greater<int>());
		for(size_t i = kSiege.iClosePositions; i < aiClose.size(); i++)
			iVolley -= aiClose[i];
	}
	return iVolley;
}

void FallAndHold(HumanizedSiege& kSiege)
{
	kSiege.iFallTurns = MAX_INT;
	kSiege.iHoldTurns = MAX_INT;
	kSiege.iIncoming = kSiege.iStrike;
	for(size_t i = 0; i < kSiege.aiGuardHit.size(); i++)
		kSiege.iIncoming += kSiege.aiGuardHit[i];
	std::vector<int> aiHP = kSiege.aiGuardHP;
	const int iMaxHP = kSiege.pTarget->GetMaxHitPoints();
	int iCityHP = kSiege.iCityHP;
	int iPool = kSiege.iPool;
	for(int iTurn = 1; ; iTurn++)
	{
		const bool bShoot = iTurn > kSiege.iApproach;
		const int iVolley = CappedVolley(kSiege);
		int iField = bShoot ? std::min(kSiege.iFieldVolley, iVolley) : 0;
		int iCity = bShoot ? iVolley - iField : 0;
		for(size_t i = 0; i < aiHP.size() && iField > 0; i++)
		{
			const int iHit = std::min(iField, aiHP[i]);
			aiHP[i] -= iHit;
			iField -= iHit;
		}
		iCity += iField;
		if(kSiege.iFallTurns == MAX_INT)
		{
			iCityHP -= iCity;
			if(iCityHP <= 0)
				kSiege.iFallTurns = iTurn;
			else
				iCityHP = std::min(iMaxHP, iCityHP + kSiege.iHeal);
		}
		bool bGuards = false;
		int iIncoming = kSiege.iStrike;
		for(size_t i = 0; i < aiHP.size(); i++)
		{
			if(aiHP[i] > 0)
			{
				bGuards = true;
				iIncoming += kSiege.aiGuardHit[i];
			}
		}
		if(kSiege.iHoldTurns == MAX_INT)
		{
			iPool -= iIncoming;
			if(iPool < 0)
				kSiege.iHoldTurns = iTurn - 1;
		}
		const bool bFallKnown = kSiege.iFallTurns != MAX_INT || (bShoot && (!bGuards || std::min(kSiege.iFieldVolley, iVolley) == 0) && iVolley <= kSiege.iHeal);
		const bool bHoldKnown = kSiege.iHoldTurns != MAX_INT || iIncoming == 0;
		if(bFallKnown && bHoldKnown)
			break;
	}
}

bool SiegeWins(HumanizedSiege& kSiege)
{
	FallAndHold(kSiege);
	return kSiege.iAccess != 0 && kSiege.iCapture >= kSiege.iNeedCapture && kSiege.iCapture > 0 && kSiege.iFallTurns != MAX_INT && kSiege.iFallTurns <= kSiege.iHoldTurns;
}

bool SeenNow(const CvUnit* pEnemy, TeamTypes eTeam)
{
	return pEnemy->plot()->isVisible(eTeam) && !pEnemy->isInvisible(eTeam, false);
}

bool IsFieldDefender(const CvUnit* pEnemy)
{
	return !pEnemy->isDelayedDeath() && pEnemy->IsCombatUnit() && pEnemy->getDomainType() == DOMAIN_LAND;
}

bool NearTarget(const CvUnit* pEnemy, const CvCity* pTarget)
{
	return plotDistance(pEnemy->getX(), pEnemy->getY(), pTarget->getX(), pTarget->getY()) <= DEFENDER_RANGE;
}

void TargetDefenders(const CvPlayer& kPlayer, const CvCity* pTarget, std::vector<const CvUnit*>& apDefenders)
{
	apDefenders.clear();
	const CvPlayer& kOwner = GET_PLAYER(pTarget->getOwner());
	const TeamTypes eTeam = kPlayer.getTeam();
	int iLoop = 0;
	for(const CvUnit* pEnemy = kOwner.firstUnit(&iLoop); pEnemy != NULL; pEnemy = kOwner.nextUnit(&iLoop))
	{
		if(IsFieldDefender(pEnemy) && SeenNow(pEnemy, eTeam) && NearTarget(pEnemy, pTarget))
			apDefenders.push_back(pEnemy);
	}
	const CvHumanizedWarState& kState = const_cast<CvPlayer&>(kPlayer).GetHumanizedWar();
	if(kState.m_iSeenPlot != pTarget->plot()->GetPlotIndex() || kState.m_iSeenOwner != pTarget->getOwner())
		return;
	for(size_t i = 0; i < kState.m_aiSeenUnits.size(); i++)
	{
		const CvUnit* pEnemy = kOwner.getUnit(kState.m_aiSeenUnits[i]);
		if(pEnemy && IsFieldDefender(pEnemy) && !SeenNow(pEnemy, eTeam))
			apDefenders.push_back(pEnemy);
	}
}

void UpdateSeen(const CvPlayer& kPlayer, CvHumanizedWarState& kState, const CvCity* pTarget)
{
	if(kState.m_iSeenPlot != pTarget->plot()->GetPlotIndex() || kState.m_iSeenOwner != pTarget->getOwner())
	{
		kState.m_iSeenPlot = pTarget->plot()->GetPlotIndex();
		kState.m_iSeenOwner = pTarget->getOwner();
		kState.m_aiSeenUnits.clear();
		kState.m_aiSeenAt.clear();
	}
	const CvPlayer& kOwner = GET_PLAYER(pTarget->getOwner());
	const TeamTypes eTeam = kPlayer.getTeam();
	std::vector<int> aiUnits;
	std::vector<int> aiAt;
	for(size_t i = 0; i < kState.m_aiSeenUnits.size(); i++)
	{
		const CvUnit* pEnemy = kOwner.getUnit(kState.m_aiSeenUnits[i]);
		const CvPlot* pAt = PlotAt(kState.m_aiSeenAt[i]);
		if(pEnemy == NULL || !IsFieldDefender(pEnemy) || SeenNow(pEnemy, eTeam) || pAt == NULL || pAt->isVisible(eTeam))
			continue;
		aiUnits.push_back(kState.m_aiSeenUnits[i]);
		aiAt.push_back(kState.m_aiSeenAt[i]);
	}
	int iLoop = 0;
	for(const CvUnit* pEnemy = kOwner.firstUnit(&iLoop); pEnemy != NULL; pEnemy = kOwner.nextUnit(&iLoop))
	{
		if(!IsFieldDefender(pEnemy) || !SeenNow(pEnemy, eTeam) || !NearTarget(pEnemy, pTarget))
			continue;
		aiUnits.push_back(pEnemy->GetID());
		aiAt.push_back(pEnemy->plot()->GetPlotIndex());
	}
	kState.m_aiSeenUnits = aiUnits;
	kState.m_aiSeenAt = aiAt;
}

void AddGuard(HumanizedSiege& kSiege, const CvUnit* pEnemy, int iHit)
{
	if(iHit <= 0)
		return;
	if(pEnemy->plot() == kSiege.pTarget->plot())
	{
		kSiege.iStrike += iHit;
		return;
	}
	const int iHP = pEnemy->GetCurrHitPoints();
	size_t iAt = 0;
	while(iAt < kSiege.aiGuardHit.size() && kSiege.aiGuardHit[iAt] * iHP >= iHit * kSiege.aiGuardHP[iAt])
		iAt++;
	kSiege.aiGuardHP.insert(kSiege.aiGuardHP.begin() + iAt, iHP);
	kSiege.aiGuardHit.insert(kSiege.aiGuardHit.begin() + iAt, iHit);
}

void UnitIncoming(const CvPlayer& kPlayer, HumanizedSiege& kSiege, const CvUnit* pSample)
{
	kSiege.iStrike += kSiege.pTarget->rangeCombatDamage(pSample, NULL, false);
	std::vector<const CvUnit*> apDefenders;
	TargetDefenders(kPlayer, kSiege.pTarget, apDefenders);
	for(size_t i = 0; i < apDefenders.size(); i++)
	{
		const CvUnit* pEnemy = apDefenders[i];
		if(pEnemy->IsCanAttackRanged())
			AddGuard(kSiege, pEnemy, pEnemy->GetRangeCombatDamage(pSample, NULL, false));
		else if(pEnemy->IsCanAttack() && !pEnemy->isOnlyDefensive() && !pEnemy->IsCityAttackOnly())
			AddGuard(kSiege, pEnemy, pEnemy->getCombatDamage(pEnemy->GetMaxAttackStrength(pEnemy->plot(), pSample->plot(), pSample), pSample->GetMaxDefenseStrength(pSample->plot(), pEnemy), pEnemy->getDamage(), false, false, false));
	}
}

void EstimatedIncoming(const CvPlayer& kPlayer, HumanizedSiege& kSiege, UnitTypes eSample)
{
	const int iDefense = std::max(1, GC.getUnitInfo(eSample)->GetCombat()) * 100;
	kSiege.iStrike += DamageEstimate(kSiege.pTarget->getStrengthValue(true), iDefense, true, false);
	std::vector<const CvUnit*> apDefenders;
	TargetDefenders(kPlayer, kSiege.pTarget, apDefenders);
	for(size_t i = 0; i < apDefenders.size(); i++)
	{
		const CvUnit* pEnemy = apDefenders[i];
		if(pEnemy->IsCanAttackRanged())
			AddGuard(kSiege, pEnemy, DamageEstimate(pEnemy->GetBaseRangedCombatStrength() * 100, iDefense, true, false));
		else if(pEnemy->IsCanAttack() && !pEnemy->isOnlyDefensive() && !pEnemy->IsCityAttackOnly())
			AddGuard(kSiege, pEnemy, DamageEstimate(pEnemy->GetBaseCombatStrength() * 100, iDefense, false, false));
	}
}

bool CloseVolley(const CvUnitEntry* pkUnit)
{
	int iCityAttack = 0;
	return pkUnit->GetRangedCombat() == 0 && TypePromotion(pkUnit, true, false, iCityAttack);
}

void AddUnitType(HumanizedSiege& kSiege, UnitTypes eUnit, int iVolley)
{
	const CvUnitEntry* pkUnit = GC.getUnitInfo(eUnit);
	const int iMaxHP = GC.getMAX_HIT_POINTS();
	kSiege.iVolley += iVolley;
	kSiege.iPool += iMaxHP - iMaxHP * HumanizedTactics::WoundedPercent() / 100;
	if(TypeCaptures(pkUnit))
		kSiege.iCapture++;
	if(iVolley > 0 && CloseVolley(pkUnit))
	{
		int iCityAttack = 0;
		TypePromotion(pkUnit, true, false, iCityAttack);
		kSiege.aiClose.push_back(iVolley);
		kSiege.iApproach = 1;
		kSiege.iStrike += CityCounterEstimate(kSiege.pTarget->getStrengthValue(), pkUnit->GetCombat() * (100 + iCityAttack));
	}
	else if(pkUnit->GetRangedCombat() > 0)
	{
		kSiege.iFieldVolley += iVolley;
		kSiege.aiShots.push_back(iVolley);
	}
}

void SiegeFacts(CvPlayer& kPlayer, HumanizedSiege& kSiege, bool bVirtual, HumanizedSiege* pReal = NULL)
{
	CvCity* pTarget = kSiege.pTarget;
	const int iReserve = GC.getMAX_HIT_POINTS() * HumanizedTactics::WoundedPercent() / 100;
	kSiege.iVolley = 0;
	kSiege.iFieldVolley = 0;
	kSiege.aiShots.clear();
	kSiege.iPositions = -1;
	kSiege.aiClose.clear();
	kSiege.iClosePositions = -1;
	kSiege.iNeedCapture = 1;
	kSiege.iAccess = -1;
	kSiege.iPool = 0;
	kSiege.iCapture = 0;
	kSiege.iIncoming = 0;
	kSiege.iStrike = 0;
	kSiege.aiGuardHP.clear();
	kSiege.aiGuardHit.clear();
	kSiege.iApproach = 0;
	kSiege.aeMissing.clear();
	kSiege.iHeal = CityHeal(pTarget);
	kSiege.iCityHP = pTarget->GetMaxHitPoints() - pTarget->getDamage();
	CvCity* pBuild = kSiege.bSea ? kSiege.pSeaRally : kSiege.pRally;
	UnitTypes eCapture = NO_UNIT;
	std::vector<UnitTypes> aeVolley;
	if(pBuild && kSiege.bSea)
	{
		eCapture = BestShip(pBuild, false);
		aeVolley.push_back(BestShip(pBuild, true));
	}
	else if(pBuild)
	{
		eCapture = HumanizedWar::BestUnitForRole(pBuild, ARMY_ROLE_MELEE);
		aeVolley.push_back(HumanizedWar::BestUnitForRole(pBuild, ARMY_ROLE_RANGED));
		aeVolley.push_back(HumanizedWar::BestUnitForRole(pBuild, ARMY_ROLE_SIEGE));
		aeVolley.push_back(eCapture);
	}
	UnitTypes eBest = NO_UNIT;
	int iBestVolley = 0;
	int iBestScore = 0;
	for(size_t i = 0; i < aeVolley.size(); i++)
	{
		if(aeVolley[i] == NO_UNIT)
			continue;
		const int iVolley = TypeVolley(kPlayer, aeVolley[i], pTarget);
		const int iScore = iVolley * 1000 / std::max(1, GC.getUnitInfo(aeVolley[i])->GetProductionCost());
		if(iVolley > 0 && iScore > iBestScore)
		{
			iBestScore = iScore;
			iBestVolley = iVolley;
			eBest = aeVolley[i];
		}
	}
	const CvUnit* pSample = NULL;
	int iUnits = 0;
	int iCounter = 0;
	for(size_t i = 0; i < kSiege.aiUnits.size(); i++)
	{
		const CvUnit* pUnit = kPlayer.getUnit(kSiege.aiUnits[i]);
		if(pUnit == NULL || pUnit->isDelayedDeath())
			continue;
		iUnits++;
		const int iVolley = CityVolley(pUnit, pTarget);
		kSiege.iVolley += iVolley;
		if(pUnit->IsCanAttackRanged())
		{
			kSiege.iFieldVolley += iVolley;
			kSiege.aiShots.push_back(iVolley);
		}
		kSiege.iPool += std::max(0, pUnit->GetCurrHitPoints() - iReserve);
		if(!pUnit->IsCanAttackRanged() && !pUnit->isNoCapture())
			kSiege.iCapture++;
		if(iVolley > 0 && pUnit->IsCityAttackOnly())
		{
			kSiege.aiClose.push_back(iVolley);
			kSiege.iApproach = 1;
			iCounter += pUnit->getCombatDamage(pTarget->getStrengthValue(), pUnit->GetMaxAttackStrength(pUnit->plot(), pTarget->plot(), NULL), pTarget->getDamage(), false, true, false);
		}
		if(pSample == NULL || (pUnit->IsCanAttackRanged() && !pSample->IsCanAttackRanged()))
			pSample = pUnit;
	}
	std::vector<int> aiRing;
	const CvPlot* pFrom = pBuild ? pBuild->plot() : (pSample ? pSample->plot() : NULL);
	if(!kSiege.bSea && pFrom && HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_SIEGE_ACCESS", kPlayer.GetID()))
	{
		HumanizedWar::EntryRing(pTarget, pFrom, aiRing);
		kSiege.iAccess = 0;
		for(size_t i = 0; i < aiRing.size(); i++)
		{
			const CvPlot* pPlot = PlotAt(aiRing[i]);
			if(pPlot && plotDistance(pPlot->getX(), pPlot->getY(), pTarget->getX(), pTarget->getY()) == 1)
				kSiege.iAccess++;
		}
	}
	if(!kSiege.bSea && HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_FIRE_POSITIONS", kPlayer.GetID()))
	{
		const CvUnit* pShooter = pSample && pSample->IsCanAttackRanged() ? pSample : NULL;
		int iLoop = 0;
		for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL && pShooter == NULL; pUnit = kPlayer.nextUnit(&iLoop))
		{
			if(pUnit->IsCanAttackRanged() && pUnit->getDomainType() == DOMAIN_LAND && !pUnit->isDelayedDeath())
				pShooter = pUnit;
		}
		if(pShooter)
			kSiege.iPositions = HumanizedTactics::SafeFirePositions(static_cast<CvPlayerAI&>(kPlayer), pTarget, pShooter, pBuild ? pBuild->plot() : pShooter->plot(), aiRing);
	}
	if(pSample)
	{
		UnitIncoming(kPlayer, kSiege, pSample);
		kSiege.iStrike += iCounter;
	}
	else
	{
		const UnitTypes eFirst = eBest != NO_UNIT ? eBest : eCapture;
		if(eFirst != NO_UNIT)
			EstimatedIncoming(kPlayer, kSiege, eFirst);
	}
	const bool bMixed = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_MIXED_ARMY", kPlayer.GetID());
	if(bMixed && !kSiege.bSea)
	{
		kSiege.iClosePositions = 0;
		for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
		{
			const CvPlot* pNext = plotDirection(pTarget->getX(), pTarget->getY(), (DirectionTypes)iDir);
			if(pNext && !pNext->isWater() && !pNext->isImpassable() && !pNext->isMountain() && !pNext->isCity())
				kSiege.iClosePositions++;
		}
		if(kSiege.iAccess >= 0)
			kSiege.iClosePositions = std::max(0, kSiege.iAccess - 1);
		if(!kSiege.aiGuardHP.empty())
			kSiege.iNeedCapture = 2;
	}
	kSiege.bReadyNow = SiegeWins(kSiege);
	kSiege.bWithSupply = kSiege.bReadyNow;
	if(pReal)
		*pReal = kSiege;
	if(bVirtual)
	{
		int iLoop = 0;
		for(const CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			if(!HumanizedWar::SuppliesNow(pCity, kSiege))
				continue;
			const UnitTypes eUnit = pCity->getProductionUnit();
			iUnits++;
			AddUnitType(kSiege, eUnit, TypeVolley(kPlayer, eUnit, pTarget));
		}
		kSiege.bWithSupply = SiegeWins(kSiege);
	}
	while(!SiegeWins(kSiege) && iUnits < CAMPAIGN_MAX_UNITS)
	{
		UnitTypes eAdd = kSiege.iCapture < kSiege.iNeedCapture ? eCapture : eBest;
		int iAddVolley = eAdd == eBest ? iBestVolley : TypeVolley(kPlayer, eAdd, pTarget);
		if(bMixed && kSiege.iCapture >= kSiege.iNeedCapture)
		{
			const int iNow = CappedVolley(kSiege);
			int iBestGain = 0;
			int iCheapest = MAX_INT;
			UnitTypes eGain = NO_UNIT;
			UnitTypes eCheap = NO_UNIT;
			for(size_t i = 0; i < aeVolley.size(); i++)
			{
				if(aeVolley[i] == NO_UNIT)
					continue;
				const int iCost = std::max(1, GC.getUnitInfo(aeVolley[i])->GetProductionCost());
				const int iVolley = TypeVolley(kPlayer, aeVolley[i], pTarget);
				HumanizedSiege kTry = kSiege;
				AddUnitType(kTry, aeVolley[i], iVolley);
				const int iGain = (CappedVolley(kTry) - iNow) * 1000 / iCost;
				if(iGain > iBestGain)
				{
					iBestGain = iGain;
					eGain = aeVolley[i];
				}
				if(iCost < iCheapest)
				{
					iCheapest = iCost;
					eCheap = aeVolley[i];
				}
			}
			eAdd = eGain != NO_UNIT ? eGain : eCheap;
			iAddVolley = eAdd != NO_UNIT ? TypeVolley(kPlayer, eAdd, pTarget) : 0;
		}
		if(eAdd == NO_UNIT)
			break;
		kSiege.aeMissing.push_back(eAdd);
		iUnits++;
		AddUnitType(kSiege, eAdd, iAddVolley);
	}
	kSiege.bFeasible = SiegeWins(kSiege);
}

struct ForceUnit
{
	int iDistance;
	int iID;
	int iTurns;
};

bool CloserUnit(const ForceUnit& kA, const ForceUnit& kB)
{
	return kA.iDistance != kB.iDistance ? kA.iDistance < kB.iDistance : kA.iID < kB.iID;
}

void FreeForce(CvPlayer& kPlayer, HumanizedSiege& kSiege)
{
	const CvPlot* pTarget = kSiege.pTarget->plot();
	std::vector<ForceUnit> aCandidates;
	int iLoop = 0;
	for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(!IsFreeArmyUnit(kPlayer, pUnit))
			continue;
		const int iDistance = plotDistance(pUnit->getX(), pUnit->getY(), pTarget->getX(), pTarget->getY());
		int iTurns = MAX_INT;
		if(pUnit->getDomainType() == DOMAIN_SEA)
		{
			if(kSiege.pSeaRally && iDistance <= NAVAL_UNIT_RANGE && ShareWater(pUnit->plot(), pTarget))
				iTurns = HumanizedWar::PathTurns(pUnit, pTarget, NULL);
			if(iTurns > SHIP_PATH_TURNS)
				continue;
		}
		else
		{
			if(!kSiege.bSea && pUnit->getArea() == pTarget->getArea() && iDistance <= CAMPAIGN_UNIT_RANGE)
				iTurns = HumanizedWar::PathTurns(pUnit, pTarget, NULL);
			if(iTurns > LAND_UNIT_PATH_TURNS)
				continue;
		}
		const ForceUnit kUnit = {iDistance, pUnit->GetID(), iTurns};
		aCandidates.push_back(kUnit);
	}
	std::sort(aCandidates.begin(), aCandidates.end(), CloserUnit);
	kSiege.aiUnits.clear();
	kSiege.iTravel = 0;
	std::vector<int> aiTakenFrom;
	for(size_t i = 0; i < aCandidates.size() && (int)kSiege.aiUnits.size() < CAMPAIGN_MAX_UNITS; i++)
	{
		const CvUnit* pUnit = kPlayer.getUnit(aCandidates[i].iID);
		const CvPlot* pFrom = pUnit->plot();
		if(pUnit->getDomainType() == DOMAIN_LAND && pFrom->isCity() && pFrom->getOwner() == kPlayer.GetID())
		{
			const int iTaken = (int)std::count(aiTakenFrom.begin(), aiTakenFrom.end(), pFrom->GetPlotIndex());
			if(iTaken + 1 >= HumanizedWar::LandDefenders(pFrom, kPlayer.GetID()))
				continue;
			aiTakenFrom.push_back(pFrom->GetPlotIndex());
		}
		kSiege.aiUnits.push_back(aCandidates[i].iID);
		kSiege.iTravel = std::max(kSiege.iTravel, aCandidates[i].iTurns);
	}
}

void CampaignForce(CvPlayer& kPlayer, const CvHumanizedWarState& kState, HumanizedSiege& kSiege)
{
	const CvPlot* pTarget = kSiege.pTarget->plot();
	const int iRange = kState.m_iStage == 1 ? GATHER_RANGE : STAGE_RANGE;
	int iDistance = 0;
	int iNear = 0;
	for(size_t i = 0; i < kState.m_aiUnits.size(); i++)
	{
		const CvUnit* pUnit = kPlayer.getUnit(kState.m_aiUnits[i]);
		const CvPlot* pGoal = pUnit ? (kState.m_iStage == 1 ? RallyFor(kState, pUnit) : pTarget) : NULL;
		const int iThis = pGoal ? plotDistance(pUnit->getX(), pUnit->getY(), pGoal->getX(), pGoal->getY()) : 0;
		iDistance += iThis;
		if(pGoal && iThis <= iRange)
			iNear++;
	}
	const bool bStuck = iNear > 0 && iDistance >= kState.m_iLastDistance;
	kSiege.aiUnits.clear();
	kSiege.iTravel = 0;
	for(size_t i = 0; i < kState.m_aiUnits.size(); i++)
	{
		const CvUnit* pUnit = kPlayer.getUnit(kState.m_aiUnits[i]);
		if(pUnit == NULL || pUnit->isDelayedDeath())
			continue;
		const CvPlot* pGoal = kState.m_iStage == 1 ? RallyFor(kState, pUnit) : pTarget;
		if(bStuck && pGoal && plotDistance(pUnit->getX(), pUnit->getY(), pGoal->getX(), pGoal->getY()) > iRange)
			continue;
		kSiege.aiUnits.push_back(kState.m_aiUnits[i]);
		const int iMoves = std::max(1, pUnit->baseMoves());
		kSiege.iTravel = std::max(kSiege.iTravel, (plotDistance(pUnit->getX(), pUnit->getY(), pTarget->getX(), pTarget->getY()) + iMoves - 1) / iMoves);
	}
}

bool CampaignBySea(CvPlayer& kPlayer, const CvHumanizedWarState& kState, const CvCity* pTarget)
{
	if(kState.m_iSeaRallyPlot < 0 || kState.m_iRallyPlot != kState.m_iSeaRallyPlot)
		return false;
	CvCity* pRally = CityAt(kState.m_iRallyPlot);
	return pRally == NULL || pTarget == NULL || !LandPathShort(kPlayer, pRally, pTarget);
}

void JoinCampaign(CvPlayer& kPlayer, CvHumanizedWarState& kState, const CvCity* pTarget)
{
	const CvPlot* pSeaRally = PlotAt(kState.m_iSeaRallyPlot);
	const bool bSeaOnly = pSeaRally != NULL && CampaignBySea(kPlayer, kState, pTarget);
	int iLoop = 0;
	for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL && (int)kState.m_aiUnits.size() < CAMPAIGN_MAX_UNITS; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(!IsFreeArmyUnit(kPlayer, pUnit) || std::find(kState.m_aiUnits.begin(), kState.m_aiUnits.end(), pUnit->GetID()) != kState.m_aiUnits.end())
			continue;
		const int iDistance = plotDistance(pUnit->getX(), pUnit->getY(), pTarget->getX(), pTarget->getY());
		bool bJoin = false;
		if(pUnit->getDomainType() == DOMAIN_SEA)
			bJoin = pSeaRally != NULL && iDistance <= NAVAL_UNIT_RANGE && ShareWater(pUnit->plot(), pTarget->plot());
		else
			bJoin = !bSeaOnly && pUnit->getArea() == pTarget->getArea() && iDistance <= CAMPAIGN_UNIT_RANGE;
		if(!bJoin)
			continue;
		kState.m_aiUnits.push_back(pUnit->GetID());
		Log(kPlayer, "campaign join", CvString::format("%s at %d:%d", pUnit->getUnitInfo().GetType(), pUnit->getX(), pUnit->getY()), (int)kState.m_aiUnits.size());
	}
}

CvCity* BlockingCity(CvPlayer& kPlayer, const CvHumanizedWarState& kState, int& iUnits)
{
	CvCity* pBlocker = NULL;
	iUnits = 0;
	const int iPlayers = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_CS_BLOCKER", kPlayer.GetID()) ? MAX_CIV_PLAYERS : MAX_MAJOR_CIVS;
	for(int iPlayer = 0; iPlayer < iPlayers; iPlayer++)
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
				if(pUnit && plotDistance(pUnit->getX(), pUnit->getY(), pOther->getX(), pOther->getY()) <= STAGE_RANGE)
					iNear++;
			}
			if(iNear > iUnits)
			{
				iUnits = iNear;
				pBlocker = pOther;
			}
		}
	}
	return pBlocker;
}

CvCity* CityAt(int iPlot)
{
	const CvPlot* pPlot = PlotAt(iPlot);
	return pPlot ? pPlot->getPlotCity() : NULL;
}

CvCity* CoveringCity(const CvPlayer& kPlayer, const CvPlot* pPlot, int iRange, const CvCity* pPrefer)
{
	CvCity* pFound = NULL;
	for(int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for(int iDY = -iRange; iDY <= iRange; iDY++)
		{
			CvPlot* pNear = plotXYWithRangeCheck(pPlot->getX(), pPlot->getY(), iDX, iDY, iRange);
			CvCity* pCity = pNear ? pNear->getPlotCity() : NULL;
			if(pCity == NULL || !pNear->isRevealed(kPlayer.getTeam()) || !IsEnemy(kPlayer, pCity->getOwner()))
				continue;
			if(pCity == pPrefer)
				return pCity;
			if(pFound == NULL)
				pFound = pCity;
		}
	}
	return pFound;
}

CvCity* FirstCityMet(CvPlayer& kPlayer, CvCity* pFrom, CvCity* pTarget)
{
	CvStepPathFinder& kFinder = GC.getStepFinder();
	if(!kFinder.DoesPathExist(kPlayer.GetID(), pTarget->getOwner(), pFrom->plot(), pTarget->plot()))
		return pTarget;
	const int iRange = GC.getCITY_ATTACK_RANGE();
	CvCity* pFirst = pTarget;
	for(const CvAStarNode* pNode = kFinder.GetLastNode(); pNode != NULL; pNode = pNode->m_pParent)
	{
		CvCity* pCover = CoveringCity(kPlayer, GC.getMap().plotUnchecked(pNode->m_iX, pNode->m_iY), iRange, pTarget);
		if(pCover)
			pFirst = pCover;
	}
	return pFirst;
}

CvString SiegeText(const HumanizedSiege& kSiege)
{
	return CvString::format("volley %d heal %d hp %d incoming %d guards %d pool %d fall %d hold %d capture %d units %d missing %d field %d strike %d approach %d positions %d access %d", kSiege.iVolley, kSiege.iHeal, kSiege.iCityHP, kSiege.iIncoming, (int)kSiege.aiGuardHP.size(), kSiege.iPool, kSiege.iFallTurns == MAX_INT ? -1 : kSiege.iFallTurns, kSiege.iHoldTurns == MAX_INT ? -1 : kSiege.iHoldTurns, kSiege.iCapture, (int)kSiege.aiUnits.size(), (int)kSiege.aeMissing.size(), kSiege.iFieldVolley, kSiege.iStrike, kSiege.iApproach, kSiege.iPositions < 0 ? -1 : kSiege.iPositions / 2, kSiege.iAccess);
}

CvString UnitsText(CvPlayer& kPlayer, const HumanizedSiege& kSiege)
{
	CvString strText;
	for(size_t i = 0; i < kSiege.aiUnits.size(); i++)
	{
		const CvUnit* pUnit = kPlayer.getUnit(kSiege.aiUnits[i]);
		if(pUnit == NULL || pUnit->isDelayedDeath())
			continue;
		strText += CvString::format("%s%s hp %d dist %d volley %d", strText.empty() ? "" : "; ", pUnit->getUnitInfo().GetType(), pUnit->GetCurrHitPoints(), plotDistance(pUnit->getX(), pUnit->getY(), kSiege.pTarget->getX(), kSiege.pTarget->getY()), CityVolley(pUnit, kSiege.pTarget));
	}
	return strText;
}
}

void HumanizedWar::SiegeTargets(CvPlayer& kPlayer, bool bMotiveOnly, std::vector<CvCity*>& apTargets)
{
	apTargets.clear();
	const bool bShips = CanBuildShips(kPlayer, false);
	std::vector<LaunchOption> aOptions;
	for(int iPlayer = 0; iPlayer < MAX_MAJOR_CIVS; iPlayer++)
	{
		CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || !IsEnemy(kPlayer, kOther.GetID()))
			continue;
		if(bMotiveOnly && Motive(kPlayer, kOther) == 0)
			continue;
		int iLoop = 0;
		for(CvCity* pCity = kOther.firstCity(&iLoop); pCity != NULL; pCity = kOther.nextCity(&iLoop))
		{
			if(!pCity->plot()->isRevealed(kPlayer.getTeam()))
				continue;
			int iLandDistance = 0;
			CvCity* pRally = NearestOwnCity(kPlayer, pCity->plot(), iLandDistance);
			if(pRally && !LandPathShort(kPlayer, pRally, pCity))
				pRally = NULL;
			int iSeaDistance = 0;
			CvCity* pSeaRally = bShips && IsSeaTarget(kPlayer, pCity, NULL) ? NearestSeaCity(kPlayer, pCity->plot(), iSeaDistance) : NULL;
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
	for(size_t i = 0; i < aOptions.size() && (int)apTargets.size() < LAUNCH_CHECKS; i++)
	{
		CvCity* pCity = aOptions[i].pRally ? FirstCityMet(kPlayer, aOptions[i].pRally, aOptions[i].pCity) : aOptions[i].pCity;
		if(std::find(apTargets.begin(), apTargets.end(), pCity) == apTargets.end())
			apTargets.push_back(pCity);
	}
}

CvString HumanizedWar::TargetGaps(CvPlayer& kPlayer)
{
	CvString strGaps;
	for(int iPlayer = 0; iPlayer < MAX_MAJOR_CIVS; iPlayer++)
	{
		CvPlayer& kOther = GET_PLAYER((PlayerTypes)iPlayer);
		if(!kOther.isAlive() || iPlayer == kPlayer.GetID())
			continue;
		int iCities = 0;
		int iSeen = 0;
		int iNear = 0;
		int iLoop = 0;
		for(CvCity* pCity = kOther.firstCity(&iLoop); pCity != NULL; pCity = kOther.nextCity(&iLoop))
		{
			iCities++;
			if(!pCity->plot()->isRevealed(kPlayer.getTeam()))
				continue;
			iSeen++;
			int iDistance = 0;
			CvCity* pRally = NearestOwnCity(kPlayer, pCity->plot(), iDistance);
			if(pRally && LandPathShort(kPlayer, pRally, pCity))
				iNear++;
		}
		strGaps += CvString::format(" p%d war %d cities %d seen %d near %d", iPlayer, IsEnemy(kPlayer, kOther.GetID()) ? 1 : 0, iCities, iSeen, iNear);
	}
	return strGaps;
}

bool HumanizedWar::PrepareSiege(CvPlayer& kPlayer, CvCity* pTarget, HumanizedSiege& kSiege)
{
	kSiege.pTarget = pTarget;
	kSiege.pRally = NULL;
	kSiege.pSeaRally = NULL;
	kSiege.bSea = false;
	kSiege.bFeasible = false;
	kSiege.bReadyNow = false;
	kSiege.iApproach = 0;
	kSiege.iVolley = 0;
	kSiege.iHeal = 0;
	kSiege.iCityHP = 0;
	kSiege.iIncoming = 0;
	kSiege.iStrike = 0;
	kSiege.iFieldVolley = 0;
	kSiege.aiShots.clear();
	kSiege.iPositions = -1;
	kSiege.iAccess = -1;
	kSiege.aiGuardHP.clear();
	kSiege.aiGuardHit.clear();
	kSiege.iPool = 0;
	kSiege.iCapture = 0;
	kSiege.iFallTurns = MAX_INT;
	kSiege.iHoldTurns = MAX_INT;
	kSiege.iTravel = 0;
	kSiege.aiUnits.clear();
	kSiege.aeMissing.clear();
	const CvHumanizedWarState& kState = kPlayer.GetHumanizedWar();
	const bool bCampaign = kState.m_iStage > 0 && kState.m_iTargetPlot == pTarget->plot()->GetPlotIndex();
	int iLandDistance = 0;
	CvCity* pRally = NearestOwnCity(kPlayer, pTarget->plot(), iLandDistance);
	if(pRally && !bCampaign && !LandPathShort(kPlayer, pRally, pTarget))
		pRally = NULL;
	int iSeaDistance = 0;
	CvCity* pSeaRally = CanBuildShips(kPlayer, false) && IsSeaTarget(kPlayer, pTarget, NULL) ? NearestSeaCity(kPlayer, pTarget->plot(), iSeaDistance) : NULL;
	if(pRally == NULL && pSeaRally == NULL)
		return false;
	kSiege.pRally = pRally;
	kSiege.pSeaRally = pSeaRally;
	kSiege.bSea = pRally == NULL;
	if(bCampaign)
		CampaignForce(kPlayer, kState, kSiege);
	else
		FreeForce(kPlayer, kSiege);
	SiegeFacts(kPlayer, kSiege, true);
	return true;
}

bool HumanizedWar::SuppliesNow(const CvCity* pCity, const HumanizedSiege& kSiege)
{
	const UnitTypes eUnit = pCity->getProductionUnit();
	return eUnit != NO_UNIT && ServesSiege(pCity, kSiege, GC.getUnitInfo(eUnit));
}

int HumanizedWar::SupplyTurns(CvCity* pCity, const HumanizedSiege& kSiege, UnitTypes eUnit, int& iTravel)
{
	const CvUnitEntry* pkUnit = GC.getUnitInfo(eUnit);
	iTravel = 0;
	if(!ServesSiege(pCity, kSiege, pkUnit) || !pCity->canTrain(eUnit))
		return -1;
	const CvCity* pRally = IsShip(pkUnit) ? kSiege.pSeaRally : kSiege.pRally;
	const int iMoves = std::max(1, pkUnit->GetMoves());
	if(pRally)
		iTravel = (plotDistance(pCity->getX(), pCity->getY(), pRally->getX(), pRally->getY()) + plotDistance(pRally->getX(), pRally->getY(), kSiege.pTarget->getX(), kSiege.pTarget->getY()) + iMoves - 1) / iMoves;
	return std::max(1, pCity->getProductionTurnsLeft(eUnit, 0));
}

int HumanizedWar::TargetValue(const CvCity* pCity)
{
	return CityValue(pCity);
}

void HumanizedWar::Launch(CvPlayer& kPlayer, const HumanizedSiege& kSiege)
{
	CvHumanizedWarState& kState = kPlayer.GetHumanizedWar();
	const CvCity* pRally = kSiege.bSea ? kSiege.pSeaRally : kSiege.pRally;
	const int iTurn = GC.getGame().getGameTurn();
	kState.m_iTargetPlot = kSiege.pTarget->plot()->GetPlotIndex();
	kState.m_iEnemy = kSiege.pTarget->getOwner();
	kState.m_iStage = 1;
	kState.m_iRallyPlot = pRally->plot()->GetPlotIndex();
	kState.m_iSeaRallyPlot = kSiege.pSeaRally ? kSiege.pSeaRally->plot()->GetPlotIndex() : -1;
	kState.m_iStartTurn = iTurn;
	kState.m_iStageTurn = iTurn;
	kState.m_iLastDistance = MAX_INT;
	kState.m_aiUnits = kSiege.aiUnits;
	Log(kPlayer, "campaign launched", CvString::format("%s at %d:%d rally %s aggression %d sea %d motive %d, %s", kSiege.pTarget->getNameKey(), kSiege.pTarget->getX(), kSiege.pTarget->getY(), pRally->getNameKey(), Aggression(kPlayer), kSiege.bSea ? 1 : 0, Motive(kPlayer, GET_PLAYER(kSiege.pTarget->getOwner())), SiegeText(kSiege).c_str()), (int)kSiege.aiUnits.size());
}

void HumanizedWar::AbortCampaign(CvPlayer& kPlayer, const char* szWhy)
{
	CvHumanizedWarState& kState = kPlayer.GetHumanizedWar();
	if(kState.m_iStage > 0)
		EndCampaign(kPlayer, kState, szWhy, false);
}

int HumanizedWar::Aggression(CvPlayer& kPlayer)
{
	if(CivIn(kPlayer, WARLIKE_CIVS, sizeof(WARLIKE_CIVS) / sizeof(WARLIKE_CIVS[0])))
		return 2;
	return WindowState(kPlayer) > 0 ? 2 : 1;
}

TechTypes HumanizedWar::BeelineTech(CvPlayer& kPlayer)
{
	if(GC.getGame().isOption(GAMEOPTION_ALWAYS_PEACE))
		return NO_TECH;
	const TechTypes eNext = UniqueTech(kPlayer, false);
	if(eNext == NO_TECH || HumanizedEconomy::ResearchLeft(kPlayer, eNext) > (long long)std::max(1, kPlayer.GetScience()) * WINDOW_BEELINE_TURNS)
		return NO_TECH;
	return eNext;
}

void HumanizedWar::DoTurn(CvPlayer& kPlayer)
{
	KillStockOperations(kPlayer);
	CvHumanizedWarState& kState = kPlayer.GetHumanizedWar();
	const int iTurn = GC.getGame().getGameTurn();
	const TechTypes eWindow = UniqueTech(kPlayer, true);
	if(eWindow != NO_TECH && eWindow != kState.m_iWindowTech)
	{
		kState.m_iWindowTech = eWindow;
		kState.m_iWindowTurn = iTurn;
		Log(kPlayer, "unique unit window", GC.getTechInfo(eWindow)->GetType(), iTurn);
	}
	if(SeaScouts(kPlayer) > 0)
		kState.m_iScoutTurn = iTurn;
	if(!GC.getGame().isOption(GAMEOPTION_ALWAYS_PEACE))
	{
		if(EnemyUnknown(kPlayer))
			AssignSeaScout(kPlayer, kState);
		else
			ReleaseSeaScouts(kPlayer);
	}
	std::vector<int> aiAlive;
	for(size_t i = 0; i < kState.m_aiUnits.size(); i++)
	{
		const CvUnit* pUnit = kPlayer.getUnit(kState.m_aiUnits[i]);
		if(pUnit && !pUnit->isDelayedDeath())
			aiAlive.push_back(kState.m_aiUnits[i]);
	}
	kState.m_aiUnits = aiAlive;
	if(kState.m_iStage == 0)
		return;
	const CvPlot* pTarget = PlotAt(kState.m_iTargetPlot);
	CvCity* pCity = pTarget ? pTarget->getPlotCity() : NULL;
	if(pCity == NULL || pCity->getOwner() == kPlayer.GetID())
	{
		bool bRazedByUs = false;
		for(int iU = 0; pCity == NULL && pTarget && iU < pTarget->getNumUnits() && HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_RAZE_WON", kPlayer.GetID()); iU++)
		{
			const CvUnit* pOn = pTarget->getUnitByIndex(iU);
			bRazedByUs = bRazedByUs || (pOn && pOn->getOwner() == kPlayer.GetID() && pOn->IsCombatUnit());
		}
		EndCampaign(kPlayer, kState, pCity ? "captured" : (bRazedByUs ? "captured and burned" : "target gone"), pCity != NULL || bRazedByUs);
		return;
	}
	if(pCity->getOwner() != kState.m_iEnemy || !IsEnemy(kPlayer, pCity->getOwner()))
	{
		EndCampaign(kPlayer, kState, "owner changed", false);
		return;
	}
	UpdateSeen(kPlayer, kState, pCity);
	JoinCampaign(kPlayer, kState, pCity);
	HumanizedSiege kNear;
	kNear.pTarget = pCity;
	kNear.pSeaRally = CityAt(kState.m_iSeaRallyPlot);
	kNear.bSea = kNear.pSeaRally != NULL && CampaignBySea(kPlayer, kState, pCity);
	kNear.pRally = kNear.bSea ? NULL : CityAt(kState.m_iRallyPlot);
	kNear.iTravel = 0;
	const int iZone = HumanizedWar::CityZone(pCity, kPlayer.getTeam());
	const int iRange = kState.m_iStage == 1 ? GATHER_RANGE : iZone + (HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_ZONE_EDGE", kPlayer.GetID()) ? 1 : 2);
	int iDistance = 0;
	for(size_t i = 0; i < kState.m_aiUnits.size(); i++)
	{
		const CvUnit* pUnit = kPlayer.getUnit(kState.m_aiUnits[i]);
		const CvPlot* pGoal = kState.m_iStage == 1 ? RallyFor(kState, pUnit) : pTarget;
		const int iThis = pGoal ? plotDistance(pUnit->getX(), pUnit->getY(), pGoal->getX(), pGoal->getY()) : 0;
		iDistance += iThis;
		if(iThis <= iRange)
			kNear.aiUnits.push_back(kState.m_aiUnits[i]);
	}
	SiegeFacts(kPlayer, kNear, false);
	bool bReady = kNear.bReadyNow;
	const bool bWave = kState.m_iStage >= 2 && HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_RAM_WAVE", kPlayer.GetID()) && kNear.iCapture > 0 && HumanizedWar::AccessFallTurns(kPlayer, pCity, iZone + 1) <= 2;
	if(!bReady && kState.m_iStage == 2 && bWave)
	{
		bReady = true;
		Log(kPlayer, "campaign wave", CvString::format("falls in %d with units in %d, %s", HumanizedWar::AccessFallTurns(kPlayer, pCity, iZone + 1), iZone + 1, SiegeText(kNear).c_str()), CampaignPower(kPlayer, kState));
	}
	HumanizedSiege kReal = kNear;
	const bool bSameReady = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_SAME_READY", kPlayer.GetID());
	if(kState.m_iStage == 3 && bSameReady)
	{
		bReady = kNear.bReadyNow || bWave;
		if(!bReady && HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_REGROUP_SOON", kPlayer.GetID()))
		{
			HumanizedSiege kSoon = kNear;
			for(size_t i = 0; i < kState.m_aiUnits.size(); i++)
			{
				CvUnit* pUnit = kPlayer.getUnit(kState.m_aiUnits[i]);
				if(pUnit == NULL || std::find(kSoon.aiUnits.begin(), kSoon.aiUnits.end(), kState.m_aiUnits[i]) != kSoon.aiUnits.end())
					continue;
				if(HumanizedWar::PathTurns(pUnit, pTarget, NULL) <= 3)
					kSoon.aiUnits.push_back(kState.m_aiUnits[i]);
			}
			SiegeFacts(kPlayer, kSoon, false);
			bReady = kSoon.bReadyNow;
			if(bReady)
				Log(kPlayer, "campaign holds", CvString::format("with units 3 turns away, %d of %d, %s", (int)kSoon.aiUnits.size(), (int)kState.m_aiUnits.size(), SiegeText(kSoon).c_str()), CampaignPower(kPlayer, kState));
		}
		if(!bReady && HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_REGROUP_ENROUTE", kPlayer.GetID()))
		{
			HumanizedSiege kAll = kNear;
			kAll.aiUnits = kState.m_aiUnits;
			SiegeFacts(kPlayer, kAll, false);
			bReady = kAll.bReadyNow;
			if(bReady)
				Log(kPlayer, "campaign holds", CvString::format("with units en route, %s", SiegeText(kAll).c_str()), CampaignPower(kPlayer, kState));
		}
	}
	else if(kState.m_iStage == 3)
	{
		HumanizedSiege kAll = kNear;
		kAll.aiUnits = kState.m_aiUnits;
		const bool bSupply = HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_REGROUP_SUPPLY", kPlayer.GetID());
		SiegeFacts(kPlayer, kAll, bSupply, &kReal);
		bReady = kAll.bWithSupply;
		kNear = kAll;
	}
	const bool bStuck = iDistance >= kState.m_iLastDistance;
	kState.m_iLastDistance = iDistance;
	if(kState.m_iStage == 1 && bReady)
	{
		kState.m_iStage = 2;
		kState.m_iStageTurn = iTurn;
		kState.m_iLastDistance = MAX_INT;
		Log(kPlayer, "campaign stage", CvString::format("gathered %d of %d, %s", (int)kNear.aiUnits.size(), (int)kState.m_aiUnits.size(), SiegeText(kNear).c_str()), CampaignPower(kPlayer, kState));
	}
	else if(kState.m_iStage == 2 && bReady)
	{
		kState.m_iStage = 3;
		kState.m_iStageTurn = iTurn;
		Log(kPlayer, "campaign assault", CvString::format("staged %d of %d zone %d, %s, %s", (int)kNear.aiUnits.size(), (int)kState.m_aiUnits.size(), iZone, SiegeText(kNear).c_str(), UnitsText(kPlayer, kNear).c_str()), CampaignPower(kPlayer, kState));
	}
	else if(kState.m_iStage == 2 && bStuck)
	{
		int iBlockerUnits = 0;
		CvCity* pBlocker = BlockingCity(kPlayer, kState, iBlockerUnits);
		if(pBlocker && pBlocker != pCity && iBlockerUnits * 100 >= (int)kState.m_aiUnits.size() * RETARGET_PERCENT)
		{
			Log(kPlayer, GET_PLAYER(pBlocker->getOwner()).isMinorCiv() ? "campaign retarget minor" : "campaign retarget", CvString::format("%s at %d:%d blocks %d:%d, units near %d of %d", pBlocker->getNameKey(), pBlocker->getX(), pBlocker->getY(), pTarget->getX(), pTarget->getY(), iBlockerUnits, (int)kState.m_aiUnits.size()), CampaignPower(kPlayer, kState));
			kState.m_iTargetPlot = pBlocker->plot()->GetPlotIndex();
			kState.m_iEnemy = pBlocker->getOwner();
			kState.m_iStageTurn = iTurn;
			kState.m_iLastDistance = MAX_INT;
		}
	}
	else if(kState.m_iStage == 3 && !bReady)
	{
		kState.m_iStage = 2;
		kState.m_iStageTurn = iTurn;
		Log(kPlayer, "campaign regroup", CvString::format("%s, %s", SiegeText(kReal).c_str(), UnitsText(kPlayer, kReal).c_str()), CampaignPower(kPlayer, kState));
	}
	else if(kState.m_iStage == 3)
		Log(kPlayer, "campaign siege", CvString::format("%s, %s", SiegeText(kReal).c_str(), UnitsText(kPlayer, kReal).c_str()), CampaignPower(kPlayer, kState));
}

const CvPlot* HumanizedWar::CampaignGoal(const CvPlayer& kPlayer, const CvUnit* pUnit)
{
	const CvHumanizedWarState& kState = const_cast<CvPlayer&>(kPlayer).GetHumanizedWar();
	if(kState.m_iStage == 0 || std::find(kState.m_aiUnits.begin(), kState.m_aiUnits.end(), pUnit->GetID()) == kState.m_aiUnits.end())
		return NULL;
	return kState.m_iStage == 1 ? RallyFor(kState, pUnit) : PlotAt(kState.m_iTargetPlot);
}

const CvPlot* HumanizedWar::CampaignTargetPlot(const CvPlayer& kPlayer)
{
	const CvHumanizedWarState& kState = const_cast<CvPlayer&>(kPlayer).GetHumanizedWar();
	return kState.m_iStage >= 2 ? PlotAt(kState.m_iTargetPlot) : NULL;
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

namespace
{
bool RingPlot(const CvPlot* pCityPlot, const CvPlot* pPlot)
{
	if(pPlot == NULL || pPlot->isWater() || pPlot->isImpassable() || pPlot->isMountain() || pPlot->isCity())
		return false;
	const int iDistance = plotDistance(pPlot->getX(), pPlot->getY(), pCityPlot->getX(), pCityPlot->getY());
	return iDistance >= 1 && iDistance <= SIEGE_RING;
}
}

void HumanizedWar::EntryRing(const CvCity* pCity, const CvPlot* pFrom, std::vector<int>& aiRing)
{
	aiRing.clear();
	if(pCity == NULL || pFrom == NULL)
		return;
	const CvPlot* pCityPlot = pCity->plot();
	const CvPlot* pEntry = NULL;
	int iBest = MAX_INT;
	for(int iDX = -SIEGE_RING; iDX <= SIEGE_RING; iDX++)
	{
		for(int iDY = -SIEGE_RING; iDY <= SIEGE_RING; iDY++)
		{
			const CvPlot* pPlot = plotXYWithRangeCheck(pCity->getX(), pCity->getY(), iDX, iDY, SIEGE_RING);
			if(!RingPlot(pCityPlot, pPlot) || pPlot->getArea() != pFrom->getArea())
				continue;
			const int iDistance = plotDistance(pPlot->getX(), pPlot->getY(), pFrom->getX(), pFrom->getY());
			if(iDistance < iBest || (iDistance == iBest && pPlot->GetPlotIndex() < pEntry->GetPlotIndex()))
			{
				iBest = iDistance;
				pEntry = pPlot;
			}
		}
	}
	if(pEntry == NULL)
		return;
	std::vector<const CvPlot*> apOpen(1, pEntry);
	aiRing.push_back(pEntry->GetPlotIndex());
	while(!apOpen.empty())
	{
		const CvPlot* pAt = apOpen.back();
		apOpen.pop_back();
		for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
		{
			const CvPlot* pNext = plotDirection(pAt->getX(), pAt->getY(), (DirectionTypes)iDir);
			if(!RingPlot(pCityPlot, pNext) || std::find(aiRing.begin(), aiRing.end(), pNext->GetPlotIndex()) != aiRing.end())
				continue;
			aiRing.push_back(pNext->GetPlotIndex());
			apOpen.push_back(pNext);
		}
	}
	std::sort(aiRing.begin(), aiRing.end());
}

int HumanizedWar::FallTurns(const CvPlayer& kPlayer, const CvCity* pCity, int iRange)
{
	int iVolley = 0;
	int iLoop = 0;
	for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(!pUnit->isDelayedDeath() && pUnit->IsCombatUnit() && plotDistance(pUnit->getX(), pUnit->getY(), pCity->getX(), pCity->getY()) <= iRange)
			iVolley += CityVolley(pUnit, pCity);
	}
	const int iNet = iVolley - CityHeal(pCity);
	const int iHP = pCity->GetMaxHitPoints() - pCity->getDamage();
	return iNet > 0 ? (iHP + iNet - 1) / iNet : MAX_INT;
}

int HumanizedWar::AccessFallTurns(const CvPlayer& kPlayer, const CvCity* pCity, int iRange)
{
	if(!HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_SIEGE_ACCESS", kPlayer.GetID()))
		return FallTurns(kPlayer, pCity, iRange);
	std::vector<int> aiClose;
	std::vector<int> aiShots;
	const CvPlot* pFrom = NULL;
	int iLoop = 0;
	for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pUnit->isDelayedDeath() || !pUnit->IsCombatUnit() || plotDistance(pUnit->getX(), pUnit->getY(), pCity->getX(), pCity->getY()) > iRange)
			continue;
		if(pFrom == NULL && pUnit->getDomainType() == DOMAIN_LAND && !pUnit->isEmbarked())
			pFrom = pUnit->plot();
		const int iVolley = CityVolley(pUnit, pCity);
		if(iVolley <= 0)
			continue;
		if(pUnit->IsCanAttackRanged())
			aiShots.push_back(iVolley);
		else
			aiClose.push_back(iVolley);
	}
	std::vector<int> aiRing;
	HumanizedWar::EntryRing(pCity, pFrom, aiRing);
	int iAdjacent = 0;
	int iFar = 0;
	for(size_t i = 0; i < aiRing.size(); i++)
	{
		const CvPlot* pPlot = PlotAt(aiRing[i]);
		const int iDistance = pPlot ? plotDistance(pPlot->getX(), pPlot->getY(), pCity->getX(), pCity->getY()) : 0;
		iAdjacent += iDistance == 1 ? 1 : 0;
		iFar += iDistance == 2 ? 1 : 0;
	}
	std::sort(aiClose.begin(), aiClose.end(), std::greater<int>());
	std::sort(aiShots.begin(), aiShots.end(), std::greater<int>());
	const int iRams = std::min((int)aiClose.size(), std::max(0, iAdjacent - 1));
	const int iShooters = std::min((int)aiShots.size(), iFar + std::max(0, iAdjacent - 1 - iRams));
	int iVolley = 0;
	for(int i = 0; i < iRams; i++)
		iVolley += aiClose[i];
	for(int i = 0; i < iShooters; i++)
		iVolley += aiShots[i];
	const int iNet = iVolley - CityHeal(pCity);
	const int iHP = pCity->GetMaxHitPoints() - pCity->getDamage();
	return iAdjacent > 0 && iNet > 0 ? (iHP + iNet - 1) / iNet : MAX_INT;
}

int HumanizedWar::CityZone(const CvCity* pCity, TeamTypes eViewer)
{
	int iZone = GC.getCITY_ATTACK_RANGE();
#ifdef BUILDING_CITY_RANGE_MODIFIER
	iZone += pCity->getCityAttackRangeModifier();
#endif
	const CvPlot* pCenter = pCity->plot();
	for(int iDir = -1; iDir < NUM_DIRECTION_TYPES; iDir++)
	{
		const CvPlot* pPlot = iDir < 0 ? pCenter : plotDirection(pCenter->getX(), pCenter->getY(), (DirectionTypes)iDir);
		if(pPlot == NULL || !pPlot->isVisible(eViewer))
			continue;
		const int iDistance = iDir < 0 ? 0 : 1;
		for(int iU = 0; iU < pPlot->getNumUnits(); iU++)
		{
			const CvUnit* pUnit = pPlot->getUnitByIndex(iU);
			if(pUnit && !pUnit->isDelayedDeath() && pUnit->IsCanAttackRanged() && GET_TEAM(eViewer).isAtWar(pUnit->getTeam()))
				iZone = std::max(iZone, iDistance + pUnit->GetRange());
		}
	}
	return iZone;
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
	if(!pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()) || !NeedsSeaScout(kPlayer))
		return NO_UNIT;
	int iLoop = 0;
	for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(IsShip(&pUnit->getUnitInfo()))
			return NO_UNIT;
	}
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
	if(GC.getTechInfo(eTech)->IsAllowsEmbarking() && !GET_TEAM(kPlayer.getTeam()).canEmbark() && HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_OPTICS", kPlayer.GetID()))
	{
		int iCityLoop = 0;
		for(CvCity* pCity = kPlayer.firstCity(&iCityLoop); pCity != NULL; pCity = kPlayer.nextCity(&iCityLoop))
		{
			if(pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
			{
				iValue = std::max(iValue, TECH_MELEE_VALUE / 2);
				break;
			}
		}
	}
	return iValue;
}

bool HumanizedWar::FreeArmyUnit(const CvPlayer& kPlayer, const CvUnit* pUnit)
{
	return IsFreeArmyUnit(kPlayer, pUnit);
}
