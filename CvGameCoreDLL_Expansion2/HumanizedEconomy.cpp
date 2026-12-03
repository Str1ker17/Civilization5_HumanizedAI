#include "CvGameCoreDLLPCH.h"
#include "CvGameCoreDLLUtil.h"
#include "CvGameCoreUtils.h"
#include "CvInternalGameCoreUtils.h"
#include "CvCityAI.h"
#include "CvCityCitizens.h"
#include "CvCityStrategyAI.h"
#include "CvPolicyClasses.h"
#include "CvTechClasses.h"
#include "CvTradeClasses.h"
#include "CvTypes.h"
#include "CvMinorCivAI.h"
#include "CvAStar.h"
#include "HumanizedEconomy.h"
#include "LintFree.h"

namespace
{
const int SETTLE_RANGE = 10;
const int SETTLE_MAX_TURNS = 10;
const int SETTLE_MIN_SITE = 40;
const int WORKER_RANGE_TURNS = 8;
const int SCORE_DEFENSE = 150000;
const int SCORE_SETTLER = 100000;
const int SCORE_WORKER = 60000;
const int SCORE_WORKER_EXTRA = 15000;
const int SCORE_WORK_BOAT = 25000;
const int SCORE_ARMY = 20000;
const int SCORE_TRADE = 30000;

const int W_FOOD = 50;
const int W_PRODUCTION = 50;
const int W_GOLD = 15;
const int W_SCIENCE = 25;
const int W_CULTURE = 20;
const int W_FAITH = 12;

int YieldWeight(int iYield)
{
	switch(iYield)
	{
	case YIELD_FOOD:
		return W_FOOD;
	case YIELD_PRODUCTION:
		return W_PRODUCTION;
	case YIELD_GOLD:
		return W_GOLD;
	case YIELD_SCIENCE:
		return W_SCIENCE;
	case YIELD_CULTURE:
		return W_CULTURE;
	case YIELD_FAITH:
		return W_FAITH;
	default:
		return 0;
	}
}

void Log(const CvPlayer& kPlayer, const char* szKind, const char* szWhat, const char* szWhere, int iScore)
{
	if(!(GC.getLogging() && GC.getAILogging()))
	{
		return;
	}
	FILogFile* pLog = LOGFILEMGR.GetLog("HumanizedEconomyLog.csv", FILogFile::kDontTimeStamp);
	if(!pLog)
	{
		return;
	}
	CvString strLog;
	strLog.Format("%03d, %d, %s, %s, %s, %d", GC.getGame().getElapsedGameTurns(), (int)kPlayer.GetID(), szKind, szWhat, szWhere, iScore);
	pLog->Msg(strLog);
}

int AverageCityPopulation(CvPlayer& kPlayer)
{
	int iLoop = 0;
	int iPop = 0;
	int iCities = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		iPop += pLoopCity->getPopulation();
		iCities++;
	}
	return iCities > 0 ? iPop / iCities : 0;
}

bool EnemyNear(const CvPlayer& kPlayer, const CvPlot* pCenter, int iRange)
{
	for(int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for(int iDY = -iRange; iDY <= iRange; iDY++)
		{
			CvPlot* pPlot = plotXYWithRangeCheck(pCenter->getX(), pCenter->getY(), iDX, iDY, iRange);
			if(pPlot && pPlot->isVisibleEnemyUnit(kPlayer.GetID()))
			{
				return true;
			}
		}
	}
	return false;
}

int CombatUnitCount(CvPlayer& kPlayer, bool bLandOnly)
{
	int iCount = 0;
	int iLoop = 0;
	for(CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pLoopUnit->IsCombatUnit() && !pLoopUnit->isDelayedDeath() && (!bLandOnly || pLoopUnit->getDomainType() == DOMAIN_LAND))
		{
			iCount++;
		}
	}
	return iCount;
}

bool IsLuxury(ResourceTypes eResource)
{
	if(eResource == NO_RESOURCE)
	{
		return false;
	}
	CvResourceInfo* pkResource = GC.getResourceInfo(eResource);
	return pkResource && pkResource->getResourceUsage() == RESOURCEUSAGE_LUXURY;
}

int SiteScore(CvPlayer& kPlayer, CvPlot* pSite)
{
	int iScore = 0;
	for(int iDX = -2; iDX <= 2; iDX++)
	{
		for(int iDY = -2; iDY <= 2; iDY++)
		{
			CvPlot* pPlot = plotXYWithRangeCheck(pSite->getX(), pSite->getY(), iDX, iDY, 2);
			if(pPlot == NULL || (pPlot->getOwner() != NO_PLAYER && pPlot->getOwner() != kPlayer.GetID()))
			{
				continue;
			}
			int iRing = plotDistance(pSite->getX(), pSite->getY(), pPlot->getX(), pPlot->getY());
			int iValue = pPlot->getYield(YIELD_FOOD) * 3 + pPlot->getYield(YIELD_PRODUCTION) * 2 + pPlot->getYield(YIELD_GOLD);
			ResourceTypes eResource = pPlot->getResourceType(kPlayer.getTeam());
			if(IsLuxury(eResource))
			{
				iValue += kPlayer.getNumResourceAvailable(eResource, true) > 0 ? 8 : 40;
			}
			else if(eResource != NO_RESOURCE)
			{
				iValue += 4;
			}
			iScore += iRing <= 1 ? iValue * 10 : iValue * 6;
		}
	}
	if(pSite->isFreshWater())
	{
		iScore += 150;
	}
	if(pSite->isRiver())
	{
		iScore += 60;
	}
	if(pSite->isCoastalLand())
	{
		iScore += 40;
	}
	return iScore / 10;
}

CvPlot* BestSettleSite(CvPlayer& kPlayer, CvUnit* pUnit, const CvPlot* pFrom, int& iBestScore)
{
	CvCity* pCapital = kPlayer.getCapitalCity();
	const CvPlot* pCenter = pCapital ? pCapital->plot() : pFrom;
	CvPlot* pBest = NULL;
	iBestScore = 0;
	for(int iDX = -SETTLE_RANGE; iDX <= SETTLE_RANGE; iDX++)
	{
		for(int iDY = -SETTLE_RANGE; iDY <= SETTLE_RANGE; iDY++)
		{
			CvPlot* pPlot = plotXYWithRangeCheck(pCenter->getX(), pCenter->getY(), iDX, iDY, SETTLE_RANGE);
			if(pPlot == NULL)
			{
				continue;
			}
			if(pUnit ? !pUnit->canFound(pPlot) : !kPlayer.canFound(pPlot->getX(), pPlot->getY()))
			{
				continue;
			}
			if(pPlot->getArea() != pFrom->getArea() || kPlayer.GetPlotDanger(*pPlot) > 0 || EnemyNear(kPlayer, pPlot, 2))
			{
				continue;
			}
			int iScore = SiteScore(kPlayer, pPlot);
			int iNearest = MAX_INT;
			int iCityLoop = 0;
			for(CvCity* pLoopCity = kPlayer.firstCity(&iCityLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iCityLoop))
			{
				iNearest = std::min(iNearest, plotDistance(pLoopCity->getX(), pLoopCity->getY(), pPlot->getX(), pPlot->getY()));
			}
			if(iNearest != MAX_INT && iNearest < 5)
			{
				iScore -= (5 - iNearest) * 25;
			}
			if(iNearest != MAX_INT && iNearest > 7)
			{
				iScore -= (iNearest - 7) * 10;
			}
			iScore -= plotDistance(pFrom->getX(), pFrom->getY(), pPlot->getX(), pPlot->getY()) * 3;
			if(iScore > iBestScore)
			{
				iBestScore = iScore;
				pBest = pPlot;
			}
		}
	}
	return pBest;
}

int BuildingValue(CvCity* pCity, CvBuildingEntry* pkBuilding)
{
	CvPlayer& kPlayer = GET_PLAYER(pCity->getOwner());
	CvCityCitizens* pCitizens = pCity->GetCityCitizens();
	int iSeaPlots = 0;
	int iRiverPlots = 0;
	int iLakePlots = 0;
	for(int iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pPlot = pCitizens->GetCityPlotFromIndex(iI);
		if(pPlot == NULL || pPlot->getOwner() != kPlayer.GetID())
		{
			continue;
		}
		if(pPlot->isWater() && !pPlot->isLake())
		{
			iSeaPlots++;
		}
		if(pPlot->isLake())
		{
			iLakePlots++;
		}
		if(pPlot->isRiver() && pCitizens->IsWorkingPlot(pPlot))
		{
			iRiverPlots++;
		}
	}
	iSeaPlots = std::min(iSeaPlots, std::max(1, pCity->getPopulation() / 2));

	int iValue = 0;
	for(int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
	{
		int iChange = pkBuilding->GetYieldChange(iYield) * 100;
		iChange += pkBuilding->GetSeaPlotYieldChange(iYield) * iSeaPlots * 100;
		iChange += pkBuilding->GetRiverPlotYieldChange(iYield) * iRiverPlots * 100;
		iChange += pkBuilding->GetLakePlotYieldChange(iYield) * iLakePlots * 100;
		iChange += pkBuilding->GetYieldModifier(iYield) * pCity->getYieldRate((YieldTypes)iYield, false);
		iChange += pkBuilding->GetYieldChangePerPop(iYield) * pCity->getPopulation();
		if(pkBuilding->GetYieldForEachBuildingInEmpire(iYield) > 0)
		{
			iChange += std::min(4, kPlayer.getNumCities()) * pkBuilding->GetYieldForEachBuildingInEmpire(iYield) * 100;
		}
		int iWeight = YieldWeight(iYield);
		if(iYield == YIELD_FOOD && pCity->getPopulation() <= 6)
		{
			iWeight = iWeight * 3 / 2;
		}
		iValue += iChange * iWeight / 100;
	}
	iValue += pkBuilding->GetFoodKept() * W_FOOD / 25;

	int iHappiness = pkBuilding->GetHappiness() + pkBuilding->GetUnmoddedHappiness();
	if(iHappiness > 0)
	{
		int iExcess = kPlayer.GetExcessHappiness();
		int iWeight = iExcess < 0 ? 400 : (iExcess < 4 ? 200 : 60);
		iValue += iHappiness * iWeight;
	}
	iValue += pkBuilding->GetSpecialistCount() * 20 + pkBuilding->GetGreatWorkCount() * 15;
	iValue -= pkBuilding->GetGoldMaintenance() * W_GOLD * (kPlayer.calculateGoldRate() < 3 ? 2 : 1) / 2;
	return iValue;
}

bool IsGrowthWonder(CvBuildingEntry* pkBuilding)
{
	if(pkBuilding->GetYieldChange(YIELD_FOOD) > 0 || pkBuilding->GetYieldModifier(YIELD_FOOD) > 0 || pkBuilding->GetGlobalYieldModifier(YIELD_FOOD) > 0)
	{
		return true;
	}
	return pkBuilding->GetHappiness() + pkBuilding->GetUnmoddedHappiness() > 0;
}

bool SettlerWanted(CvPlayer& kPlayer, CvCity* pCity)
{
	int iSettlers = kPlayer.GetNumUnitsWithUnitAI(UNITAI_SETTLE, true);
	int iTraining = iSettlers - kPlayer.GetNumUnitsWithUnitAI(UNITAI_SETTLE, false);
	int iTarget = std::max(4, GC.getMap().getWorldInfo().getTargetNumCities());
	if(iTraining > 0 || kPlayer.getNumCities() + iSettlers >= iTarget)
	{
		return false;
	}
	int iNeed = kPlayer.getNumCities() < 3 ? 1 : GC.getUNHAPPINESS_PER_CITY() + GC.getUNHAPPINESS_PER_POPULATION();
	if(kPlayer.GetExcessHappiness() < iNeed)
	{
		return false;
	}
	if(pCity)
	{
		if(pCity->getPopulation() < (pCity->isCapital() ? 3 : 4) || pCity->foodDifference() < 2)
		{
			return false;
		}
	}
	int iScore = 0;
	CvCity* pFrom = pCity ? pCity : kPlayer.getCapitalCity();
	if(pFrom == NULL)
	{
		return false;
	}
	return BestSettleSite(kPlayer, NULL, pFrom->plot(), iScore) != NULL && iScore >= SETTLE_MIN_SITE;
}

int UnimprovedWorkedPlots(CvPlayer& kPlayer)
{
	int iCount = 0;
	int iLoop = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		CvCityCitizens* pCitizens = pLoopCity->GetCityCitizens();
		for(int iI = 1; iI < NUM_CITY_PLOTS; iI++)
		{
			CvPlot* pPlot = pCitizens->GetCityPlotFromIndex(iI);
			if(pPlot && !pPlot->isWater() && pCitizens->IsWorkingPlot(pPlot) && pPlot->getImprovementType() == NO_IMPROVEMENT)
			{
				iCount++;
			}
		}
	}
	return iCount;
}

int UnimprovedSeaResources(CvCity* pCity)
{
	CvPlayer& kPlayer = GET_PLAYER(pCity->getOwner());
	int iCount = 0;
	for(int iI = 1; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pPlot = pCity->GetCityCitizens()->GetCityPlotFromIndex(iI);
		if(pPlot && pPlot->isWater() && pPlot->getOwner() == kPlayer.GetID() && pPlot->getImprovementType() == NO_IMPROVEMENT && pPlot->getResourceType(kPlayer.getTeam()) != NO_RESOURCE)
		{
			iCount++;
		}
	}
	return iCount;
}

UnitTypes BestCombatUnit(CvCity* pCity)
{
	UnitTypes eBest = NO_UNIT;
	int iBest = 0;
	for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		CvUnitEntry* pkUnit = GC.getUnitInfo((UnitTypes)iI);
		if(pkUnit == NULL || pkUnit->GetCombat() <= 0 || pkUnit->GetDomainType() != DOMAIN_LAND || !pCity->canTrain((UnitTypes)iI))
		{
			continue;
		}
		int iStrength = std::max(pkUnit->GetCombat(), pkUnit->GetRangedCombat());
		int iScore = iStrength * iStrength * 100 / std::max(1, pkUnit->GetProductionCost());
		if(iScore > iBest)
		{
			iBest = iScore;
			eBest = (UnitTypes)iI;
		}
	}
	return eBest;
}

UnitTypes UnitWithAI(CvCity* pCity, UnitAITypes eUnitAI, int iDomain = NO_DOMAIN)
{
	for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		CvUnitEntry* pkUnit = GC.getUnitInfo((UnitTypes)iI);
		if(pkUnit && pkUnit->GetDefaultUnitAIType() == eUnitAI && (iDomain == NO_DOMAIN || pkUnit->GetDomainType() == iDomain) && pCity->canTrain((UnitTypes)iI))
		{
			return (UnitTypes)iI;
		}
	}
	return NO_UNIT;
}

struct Choice
{
	CvCityBuildable m_kBuildable;
	int m_iScore;
};

void Consider(Choice& kBest, CityBuildableType eType, int iIndex, int iScore)
{
	if(iIndex >= 0 && iScore > kBest.m_iScore)
	{
		kBest.m_kBuildable.m_eBuildableType = eType;
		kBest.m_kBuildable.m_iIndex = iIndex;
		kBest.m_iScore = iScore;
	}
}

int CitizenFoodWeight(CvCity* pCity)
{
	CvPlayer& kPlayer = GET_PLAYER(pCity->getOwner());
	int iSurplus = pCity->foodDifference();
	int iExcess = kPlayer.GetExcessHappiness();
	if(iExcess <= 0)
	{
		return iSurplus < 0 ? 60 : 0;
	}
	int iAverage = AverageCityPopulation(kPlayer);
	int iWeight = 45;
	if(pCity->getPopulation() > iAverage + 2)
	{
		iWeight = 28;
	}
	else if(pCity->getPopulation() < iAverage)
	{
		iWeight = 60;
	}
	if(iSurplus < 2)
	{
		iWeight += 30;
	}
	if(iExcess < 3)
	{
		iWeight = iWeight / 2;
	}
	return iWeight;
}

int CitizenPlotScore(const CvPlot* pPlot, int iFoodWeight)
{
	int iScore = pPlot->getYield(YIELD_FOOD) * iFoodWeight;
	for(int iYield = YIELD_PRODUCTION; iYield < NUM_YIELD_TYPES; iYield++)
	{
		iScore += pPlot->getYield((YieldTypes)iYield) * YieldWeight(iYield);
	}
	return iScore;
}

int BuildScore(CvUnit* pUnit, CvPlot* pPlot, BuildTypes eBuild)
{
	CvBuildInfo* pkBuild = GC.getBuildInfo(eBuild);
	if(pkBuild == NULL || pkBuild->getRoute() != NO_ROUTE || pkBuild->isRepair() || pkBuild->isKill())
	{
		return 0;
	}
	PlayerTypes eOwner = pUnit->getOwner();
	int iScore = 0;
	for(int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
	{
		iScore += (pPlot->getYieldWithBuild(eBuild, (YieldTypes)iYield, false, eOwner) - pPlot->getYield((YieldTypes)iYield)) * YieldWeight(iYield);
	}
	ResourceTypes eResource = pPlot->getResourceType(GET_PLAYER(eOwner).getTeam());
	if(pkBuild->getImprovement() != NO_IMPROVEMENT && IsLuxury(eResource))
	{
		iScore += GET_PLAYER(eOwner).getNumResourceAvailable(eResource, true) > 0 ? 60 : 250;
	}
	CvCity* pCity = pPlot->getWorkingCity();
	if(pCity && pCity->GetCityCitizens()->IsWorkingPlot(pPlot))
	{
		iScore *= 2;
	}
	return iScore;
}

BuildTypes BestBuild(CvUnit* pUnit, CvPlot* pPlot, int& iBestScore)
{
	BuildTypes eBest = NO_BUILD;
	iBestScore = 0;
	for(int iI = 0; iI < GC.getNumBuildInfos(); iI++)
	{
		BuildTypes eBuild = (BuildTypes)iI;
		if(!pUnit->canBuild(pPlot, eBuild))
		{
			continue;
		}
		int iScore = BuildScore(pUnit, pPlot, eBuild);
		if(iScore > iBestScore)
		{
			iBestScore = iScore;
			eBest = eBuild;
		}
	}
	return eBest;
}

int TechValue(CvPlayer& kPlayer, TechTypes eTech)
{
	int iValue = 0;
	int iCities = std::max(1, std::min(4, kPlayer.getNumCities()));
	CvCity* pCapital = kPlayer.getCapitalCity();
	const CvCivilizationInfo& kCiv = kPlayer.getCivilizationInfo();
	for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		CvBuildingEntry* pkBuilding = GC.getBuildingInfo((BuildingTypes)iI);
		if(pkBuilding == NULL || pkBuilding->GetPrereqAndTech() != eTech || kCiv.getCivilizationBuildings(pkBuilding->GetBuildingClassType()) != iI)
		{
			continue;
		}
		CvBuildingClassInfo* pkClass = GC.getBuildingClassInfo((BuildingClassTypes)pkBuilding->GetBuildingClassType());
		if(pkClass && isWorldWonderClass(*pkClass))
		{
			continue;
		}
		if(pCapital)
		{
			iValue += std::max(0, BuildingValue(pCapital, pkBuilding)) * iCities;
		}
	}

	int iLoop = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		for(int iI = 1; iI < NUM_CITY_PLOTS; iI++)
		{
			CvPlot* pPlot = pLoopCity->GetCityCitizens()->GetCityPlotFromIndex(iI);
			if(pPlot == NULL || pPlot->getOwner() != kPlayer.GetID())
			{
				continue;
			}
			ResourceTypes eResource = pPlot->getResourceType(kPlayer.getTeam());
			CvResourceInfo* pkResource = eResource != NO_RESOURCE ? GC.getResourceInfo(eResource) : NULL;
			if(pkResource && pkResource->getTechCityTrade() == eTech && pPlot->getImprovementType() == NO_IMPROVEMENT)
			{
				iValue += IsLuxury(eResource) ? (kPlayer.getNumResourceAvailable(eResource, true) > 0 ? 120 : 400) : 100;
			}
		}
	}
	return iValue;
}

int TechScore(CvPlayer& kPlayer, TechTypes eTech)
{
	int iValue = TechValue(kPlayer, eTech) * 2;
	int iBestNext = 0;
	for(int iI = 0; iI < GC.getNumTechInfos(); iI++)
	{
		CvTechEntry* pkTech = GC.getTechInfo((TechTypes)iI);
		if(pkTech == NULL || GET_TEAM(kPlayer.getTeam()).GetTeamTechs()->HasTech((TechTypes)iI))
		{
			continue;
		}
		bool bLeadsTo = false;
		for(int iJ = 0; iJ < GC.getNUM_AND_TECH_PREREQS(); iJ++)
		{
			bLeadsTo |= pkTech->GetPrereqAndTechs(iJ) == eTech;
		}
		for(int iJ = 0; iJ < GC.getNUM_OR_TECH_PREREQS(); iJ++)
		{
			bLeadsTo |= pkTech->GetPrereqOrTechs(iJ) == eTech;
		}
		if(bLeadsTo)
		{
			iBestNext = std::max(iBestNext, TechValue(kPlayer, (TechTypes)iI));
		}
	}
	iValue += iBestNext;
	int iCost = std::max(1, kPlayer.GetPlayerTechs()->GetResearchCost(eTech));
	return (int)((long long)(iValue + 50) * 10000 / iCost);
}

int ListRank(const char* szType, const char* const* aszList, int iSize)
{
	for(int iI = 0; iI < iSize; iI++)
	{
		if(strcmp(szType, aszList[iI]) == 0)
		{
			return iI;
		}
	}
	return -1;
}

const char* const POLICY_ORDER[] =
{
	"POLICY_ARISTOCRACY",
	"POLICY_LEGALISM",
	"POLICY_MONARCHY",
	"POLICY_LANDED_ELITE",
	"POLICY_OLIGARCHY"
};

const char* const TECH_ORDER[] =
{
	"TECH_ANIMAL_HUSBANDRY",
	"TECH_POTTERY",
	"TECH_SAILING",
	"TECH_OPTICS",
	"TECH_MINING",
	"TECH_CALENDAR",
	"TECH_ARCHERY",
	"TECH_TRAPPING",
	"TECH_BRONZE_WORKING",
	"TECH_THE_WHEEL",
	"TECH_MASONRY",
	"TECH_CONSTRUCTION",
	"TECH_MATHEMATICS",
	"TECH_WRITING",
	"TECH_CURRENCY",
	"TECH_PHILOSOPHY",
	"TECH_CIVIL_SERVICE"
};

const char* const WONDER_LIST[] =
{
	"BUILDING_TEMPLE_ARTEMIS",
	"BUILDING_HANGING_GARDEN",
	"BUILDING_PETRA",
	"BUILDING_COLOSSUS",
	"BUILDING_MAUSOLEUM_HALICARNASSUS",
	"BUILDING_GREAT_LIBRARY",
	"BUILDING_CHICHEN_ITZA"
};

int BranchRank(const char* szType)
{
	const char* aszOrder[] =
	{
		"POLICY_BRANCH_TRADITION",
		"POLICY_BRANCH_AESTHETICS",
		"POLICY_BRANCH_RATIONALISM",
		"POLICY_BRANCH_COMMERCE",
		"POLICY_BRANCH_PATRONAGE",
		"POLICY_BRANCH_LIBERTY",
		"POLICY_BRANCH_EXPLORATION",
		"POLICY_BRANCH_PIETY",
		"POLICY_BRANCH_HONOR"
	};
	for(int iI = 0; iI < (int)(sizeof(aszOrder) / sizeof(aszOrder[0])); iI++)
	{
		if(strcmp(szType, aszOrder[iI]) == 0)
		{
			return iI;
		}
	}
	return 100;
}

bool MoveToward(CvUnit* pUnit, CvPlot* pTarget, MissionAITypes eMissionAI)
{
	if(pTarget == pUnit->plot())
	{
		return true;
	}
	pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), pTarget->getX(), pTarget->getY(), 0, false, false, eMissionAI, pTarget);
	return pUnit->plot() == pTarget;
}

BuildTypes RouteBuild(RouteTypes eRoute)
{
	for(int iI = 0; iI < GC.getNumBuildInfos(); iI++)
	{
		CvBuildInfo* pkBuild = GC.getBuildInfo((BuildTypes)iI);
		if(pkBuild && pkBuild->getRoute() == eRoute)
		{
			return (BuildTypes)iI;
		}
	}
	return NO_BUILD;
}

CvPlot* RoadTarget(CvPlayer& kPlayer, CvUnit* pUnit, BuildTypes& eBuild, int& iScore)
{
	iScore = 0;
	eBuild = NO_BUILD;
	CvCity* pCapital = kPlayer.getCapitalCity();
	RouteTypes eRoute = kPlayer.getBestRoute();
	CvRouteInfo* pkRoute = eRoute != NO_ROUTE ? GC.getRouteInfo(eRoute) : NULL;
	BuildTypes eRouteBuild = RouteBuild(eRoute);
	if(pCapital == NULL || pkRoute == NULL || eRouteBuild == NO_BUILD)
	{
		return NULL;
	}
	CvPlot* pBest = NULL;
	int iLoop = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		if(pLoopCity == pCapital || pLoopCity->getArea() != pCapital->getArea() || kPlayer.IsCapitalConnectedToCity(pLoopCity, eRoute))
		{
			continue;
		}
		int iFlags = kPlayer.GetID() | ((eRoute + 1) << 8);
		if(!GC.GetBuildRouteFinder().GeneratePath(pCapital->getX(), pCapital->getY(), pLoopCity->getX(), pLoopCity->getY(), iFlags))
		{
			continue;
		}
		CvPlot* pFirst = NULL;
		int iNeeded = 0;
		for(CvAStarNode* pNode = GC.GetBuildRouteFinder().GetLastNode(); pNode != NULL; pNode = pNode->m_pParent)
		{
			CvPlot* pPlot = GC.getMap().plotCheckInvalid(pNode->m_iX, pNode->m_iY);
			if(pPlot == NULL || pPlot->isCity() || pPlot->getRouteType() >= eRoute)
			{
				continue;
			}
			iNeeded++;
			if(pFirst == NULL && pUnit->canBuild(pPlot, eRouteBuild) && kPlayer.GetPlotDanger(*pPlot) == 0 && (pPlot == pUnit->GetMissionAIPlot() || kPlayer.AI_plotTargetMissionAIs(pPlot, MISSIONAI_BUILD) == 0))
			{
				pFirst = pPlot;
			}
		}
		if(pFirst == NULL || iNeeded == 0)
		{
			continue;
		}
		int iNetGold = kPlayer.GetTreasury()->GetCityConnectionRouteGoldTimes100(pLoopCity) / 100 - iNeeded * pkRoute->GetGoldMaintenance();
		int iCityScore = iNetGold * W_GOLD * 4;
		if(iCityScore > iScore)
		{
			iScore = iCityScore;
			pBest = pFirst;
			eBuild = eRouteBuild;
		}
	}
	return pBest;
}

CvCity* BoatCity(CvPlayer& kPlayer, const CvPlot* pPlot)
{
	CvCity* pWorking = pPlot->getWorkingCity();
	if(pWorking && pWorking->getOwner() == kPlayer.GetID() && pWorking->plot()->isAdjacentToArea(pPlot->getArea()))
	{
		return pWorking;
	}
	CvCity* pBest = NULL;
	int iBest = MAX_INT;
	int iLoop = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		const int iDistance = plotDistance(pLoopCity->getX(), pLoopCity->getY(), pPlot->getX(), pPlot->getY());
		if(iDistance < iBest && pLoopCity->plot()->isAdjacentToArea(pPlot->getArea()))
		{
			iBest = iDistance;
			pBest = pLoopCity;
		}
	}
	return pBest;
}

CvCity* NearestCity(CvPlayer& kPlayer, const CvPlot* pFrom)
{
	CvCity* pBest = NULL;
	int iBest = MAX_INT;
	int iLoop = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		int iDistance = plotDistance(pFrom->getX(), pFrom->getY(), pLoopCity->getX(), pLoopCity->getY());
		if(iDistance < iBest)
		{
			iBest = iDistance;
			pBest = pLoopCity;
		}
	}
	return pBest;
}
}

bool HumanizedEconomy::IsActive(const CvPlayer& kPlayer)
{
	return !kPlayer.isHuman() && !kPlayer.isMinorCiv() && !kPlayer.isBarbarian();
}

void HumanizedEconomy::ChooseProduction(CvCity* pCity)
{
	CvPlayer& kPlayer = GET_PLAYER(pCity->getOwner());
	Choice kBest;
	kBest.m_kBuildable.m_iTurnsToConstruct = 0;
	kBest.m_kBuildable.m_iIndex = -1;
	kBest.m_iScore = 0;

	bool bEnemyNear = EnemyNear(kPlayer, pCity->plot(), 4);
	if(pCity->isCapital() && GC.getGame().getElapsedGameTurns() < 10 && kPlayer.GetNumUnitsWithUnitAI(UNITAI_EXPLORE, true) == 0)
	{
		Consider(kBest, CITY_BUILDABLE_UNIT, UnitWithAI(pCity, UNITAI_EXPLORE, DOMAIN_LAND), SCORE_DEFENSE);
	}
	if(bEnemyNear && pCity->plot()->getNumDefenders(kPlayer.GetID()) == 0)
	{
		Consider(kBest, CITY_BUILDABLE_UNIT, BestCombatUnit(pCity), SCORE_DEFENSE);
	}

	if(SettlerWanted(kPlayer, pCity))
	{
		Consider(kBest, CITY_BUILDABLE_UNIT, UnitWithAI(pCity, UNITAI_SETTLE), SCORE_SETTLER);
	}

	int iWorkers = kPlayer.GetNumUnitsWithUnitAI(UNITAI_WORKER, true, false);
	if(iWorkers < kPlayer.getNumCities())
	{
		Consider(kBest, CITY_BUILDABLE_UNIT, UnitWithAI(pCity, UNITAI_WORKER), SCORE_WORKER);
	}
	else if(iWorkers < kPlayer.getNumCities() + 1 + kPlayer.getNumCities() / 3 && UnimprovedWorkedPlots(kPlayer) > 2)
	{
		Consider(kBest, CITY_BUILDABLE_UNIT, UnitWithAI(pCity, UNITAI_WORKER), SCORE_WORKER_EXTRA);
	}

	if(UnimprovedSeaResources(pCity) > 0 && kPlayer.GetNumUnitsWithUnitAI(UNITAI_WORKER_SEA, true) < 1)
	{
		Consider(kBest, CITY_BUILDABLE_UNIT, UnitWithAI(pCity, UNITAI_WORKER_SEA), SCORE_WORK_BOAT);
	}

	if((int)kPlayer.GetTrade()->GetNumTradeRoutesPossible() > kPlayer.GetTrade()->GetNumTradeRoutesUsed(true))
	{
		UnitTypes eTrade = pCity->isCoastal() ? UnitWithAI(pCity, UNITAI_TRADE_UNIT, DOMAIN_SEA) : NO_UNIT;
		if(eTrade == NO_UNIT)
		{
			eTrade = UnitWithAI(pCity, UNITAI_TRADE_UNIT, DOMAIN_LAND);
		}
		Consider(kBest, CITY_BUILDABLE_UNIT, eTrade, SCORE_TRADE);
	}

	bool bThreat = bEnemyNear || GET_TEAM(kPlayer.getTeam()).getAtWarCount(true) > 0 || !GC.getGame().isOption(GAMEOPTION_NO_BARBARIANS);
	int iArmyTarget = bThreat ? kPlayer.getNumCities() + (bEnemyNear ? 2 : 1) : std::max(1, kPlayer.getNumCities() / 2);
	if(CombatUnitCount(kPlayer, false) < iArmyTarget)
	{
		Consider(kBest, CITY_BUILDABLE_UNIT, BestCombatUnit(pCity), bEnemyNear ? SCORE_ARMY * 3 : SCORE_ARMY);
	}

	for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		BuildingTypes eBuilding = (BuildingTypes)iI;
		CvBuildingEntry* pkBuilding = GC.getBuildingInfo(eBuilding);
		if(pkBuilding == NULL || !pCity->canConstruct(eBuilding))
		{
			continue;
		}
		CvBuildingClassInfo* pkClass = GC.getBuildingClassInfo((BuildingClassTypes)pkBuilding->GetBuildingClassType());
		int iTurns = std::max(1, pCity->getProductionTurnsLeft(eBuilding, 0));
		bool bWonder = pkClass && isWorldWonderClass(*pkClass);
		bool bListed = ListRank(pkBuilding->GetType(), WONDER_LIST, sizeof(WONDER_LIST) / sizeof(WONDER_LIST[0])) >= 0;
		if(bWonder && (!pCity->isCapital() || !(bListed || IsGrowthWonder(pkBuilding)) || iTurns > 30))
		{
			continue;
		}
		int iValue = BuildingValue(pCity, pkBuilding);
		if(bWonder && bListed)
		{
			iValue += 400;
		}
		if(iValue > 0)
		{
			Consider(kBest, CITY_BUILDABLE_BUILDING, iI, iValue * 1000 / iTurns);
		}
	}

	if(kBest.m_kBuildable.m_iIndex < 0)
	{
		for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
		{
			BuildingTypes eBuilding = (BuildingTypes)iI;
			CvBuildingEntry* pkBuilding = GC.getBuildingInfo(eBuilding);
			if(pkBuilding == NULL || !pCity->canConstruct(eBuilding))
			{
				continue;
			}
			CvBuildingClassInfo* pkClass = GC.getBuildingClassInfo((BuildingClassTypes)pkBuilding->GetBuildingClassType());
			int iTurns = std::max(1, pCity->getProductionTurnsLeft(eBuilding, 0));
			if(pkClass && isWorldWonderClass(*pkClass) && iTurns <= 40)
			{
				Consider(kBest, CITY_BUILDABLE_BUILDING, iI, 10000 / iTurns + 10);
			}
		}
	}
	if(kBest.m_kBuildable.m_iIndex < 0)
	{
		for(int iI = 0; iI < GC.getNumProcessInfos(); iI++)
		{
			if(pCity->canMaintain((ProcessTypes)iI))
			{
				CvProcessInfo* pkProcess = GC.getProcessInfo((ProcessTypes)iI);
				Consider(kBest, CITY_BUILDABLE_PROCESS, iI, pkProcess && strcmp(pkProcess->GetType(), "PROCESS_RESEARCH") == 0 ? 2 : 1);
			}
		}
	}
	if(kBest.m_kBuildable.m_iIndex < 0)
	{
		return;
	}

	pCity->GetCityStrategyAI()->LogCityProduction(kBest.m_kBuildable, false);
	switch(kBest.m_kBuildable.m_eBuildableType)
	{
	case CITY_BUILDABLE_UNIT:
	{
		CvUnitEntry* pkUnitInfo = GC.getUnitInfo((UnitTypes)kBest.m_kBuildable.m_iIndex);
		if(pkUnitInfo)
		{
			pCity->pushOrder(ORDER_TRAIN, kBest.m_kBuildable.m_iIndex, pkUnitInfo->GetDefaultUnitAIType(), false, true, false, false);
		}
		break;
	}
	case CITY_BUILDABLE_BUILDING:
		pCity->pushOrder(ORDER_CONSTRUCT, kBest.m_kBuildable.m_iIndex, -1, false, true, false, false);
		break;
	case CITY_BUILDABLE_PROCESS:
		pCity->pushOrder(ORDER_MAINTAIN, kBest.m_kBuildable.m_iIndex, -1, false, true, false, false);
		break;
	default:
		break;
	}
}

TechTypes HumanizedEconomy::ChooseResearch(CvPlayer& kPlayer, bool bFreeTech)
{
	TechTypes eBest = NO_TECH;
	int iBest = -1;
	CvCity* pCapital = kPlayer.getCapitalCity();
	bool bCoastal = pCapital && pCapital->isCoastal();
	int iBestRank = MAX_INT;
	for(int iI = 0; iI < GC.getNumTechInfos(); iI++)
	{
		TechTypes eTech = (TechTypes)iI;
		if(!(bFreeTech ? kPlayer.GetPlayerTechs()->CanResearchForFree(eTech) : kPlayer.GetPlayerTechs()->CanResearch(eTech)))
		{
			continue;
		}
		const char* szType = GC.getTechInfo(eTech)->GetType();
		int iRank = ListRank(szType, TECH_ORDER, sizeof(TECH_ORDER) / sizeof(TECH_ORDER[0]));
		if(iRank < 0 || (!bCoastal && (strcmp(szType, "TECH_SAILING") == 0 || strcmp(szType, "TECH_OPTICS") == 0)))
		{
			continue;
		}
		if(iRank < iBestRank)
		{
			iBestRank = iRank;
			eBest = eTech;
		}
	}
	if(eBest != NO_TECH)
	{
		Log(kPlayer, bFreeTech ? "free tech" : "tech", GC.getTechInfo(eBest)->GetType(), "opening", iBestRank);
		return eBest;
	}
	for(int iI = 0; iI < GC.getNumTechInfos(); iI++)
	{
		TechTypes eTech = (TechTypes)iI;
		if(!(bFreeTech ? kPlayer.GetPlayerTechs()->CanResearchForFree(eTech) : kPlayer.GetPlayerTechs()->CanResearch(eTech)))
		{
			continue;
		}
		int iScore = TechScore(kPlayer, eTech);
		if(iScore > iBest)
		{
			iBest = iScore;
			eBest = eTech;
		}
	}
	if(eBest != NO_TECH)
	{
		Log(kPlayer, bFreeTech ? "free tech" : "tech", GC.getTechInfo(eBest)->GetType(), "", iBest);
	}
	return eBest;
}

int HumanizedEconomy::ChoosePolicy(CvPlayer& kPlayer)
{
	CvPlayerPolicies* pPolicies = kPlayer.GetPlayerPolicies();
	int iNumBranches = GC.getNumPolicyBranchInfos();
	bool bMustChooseTenet = kPlayer.GetNumFreeTenets() > 0;
	int iBestChoice = NO_POLICY;
	int iBestRank = MAX_INT;
	for(int iI = 0; iI < GC.getNumPolicyInfos(); iI++)
	{
		CvPolicyEntry* pkPolicy = GC.getPolicyInfo((PolicyTypes)iI);
		if(pkPolicy == NULL || !pPolicies->CanAdoptPolicy((PolicyTypes)iI) || (bMustChooseTenet && pkPolicy->GetLevel() <= 0))
		{
			continue;
		}
		int iListed = ListRank(pkPolicy->GetType(), POLICY_ORDER, sizeof(POLICY_ORDER) / sizeof(POLICY_ORDER[0]));
		int iRank = iListed >= 0 ? iListed - 100 : pkPolicy->GetLevel() * 1000;
		PolicyBranchTypes eBranch = (PolicyBranchTypes)pkPolicy->GetPolicyBranchType();
		if(eBranch != NO_POLICY_BRANCH_TYPE)
		{
			iRank += BranchRank(GC.getPolicyBranchInfo(eBranch)->GetType()) * 10;
		}
		if(iRank < iBestRank)
		{
			iBestRank = iRank;
			iBestChoice = iNumBranches + iI;
		}
	}
	if(iBestChoice == NO_POLICY && !bMustChooseTenet)
	{
		for(int iI = 0; iI < iNumBranches; iI++)
		{
			PolicyBranchTypes eBranch = (PolicyBranchTypes)iI;
			if(!pPolicies->CanUnlockPolicyBranch(eBranch) || pPolicies->IsPolicyBranchUnlocked(eBranch))
			{
				continue;
			}
			int iRank = BranchRank(GC.getPolicyBranchInfo(eBranch)->GetType());
			if(iRank < iBestRank)
			{
				iBestRank = iRank;
				iBestChoice = iI;
			}
		}
	}
	if(iBestChoice == NO_POLICY)
	{
		return NO_POLICY;
	}

	if(iBestChoice < iNumBranches)
	{
		Log(kPlayer, "branch", GC.getPolicyBranchInfo((PolicyBranchTypes)iBestChoice)->GetType(), "", iBestRank);
	}
	else
	{
		Log(kPlayer, "policy", GC.getPolicyInfo((PolicyTypes)(iBestChoice - iNumBranches))->GetType(), "", iBestRank);
	}
	return iBestChoice;
}

void HumanizedEconomy::ChooseIdeology(CvPlayer& kPlayer)
{
	PolicyBranchTypes eBranch = (PolicyBranchTypes)GC.getPOLICY_BRANCH_ORDER();
	if(eBranch == NO_POLICY_BRANCH_TYPE)
	{
		return;
	}
	kPlayer.GetPlayerPolicies()->SetPolicyBranchUnlocked(eBranch, true, false);
	Log(kPlayer, "ideology", GC.getPolicyBranchInfo(eBranch)->GetType(), "", 0);
}

void HumanizedEconomy::DoCityTurn(CvCity* pCity)
{
	CvPlayer& kPlayer = GET_PLAYER(pCity->getOwner());
	int iExcess = kPlayer.GetExcessHappiness();
	bool bAvoid = iExcess < 0 || (iExcess <= 1 && pCity->getPopulation() > AverageCityPopulation(kPlayer));
	if(!bAvoid && iExcess <= 3 && kPlayer.getNumCities() < 3 && !pCity->isCapital())
	{
		bAvoid = SettlerWanted(kPlayer, NULL);
	}
	pCity->GetCityCitizens()->SetForcedAvoidGrowth(bAvoid);
	pCity->GetCityCitizens()->DoReallocateCitizens();
}

bool HumanizedEconomy::AddCitizen(CvCity* pCity)
{
	CvCityCitizens* pCitizens = pCity->GetCityCitizens();
	if(pCitizens->GetNumUnassignedCitizens() == 0)
	{
		return false;
	}

	int iFoodWeight = CitizenFoodWeight(pCity);
	CvPlot* pBest = NULL;
	int iBest = 0;
	for(int iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pPlot = pCitizens->GetCityPlotFromIndex(iI);
		if(pPlot == NULL || pCitizens->IsWorkingPlot(pPlot) || !pCitizens->IsCanWork(pPlot))
		{
			continue;
		}
		int iScore = CitizenPlotScore(pPlot, iFoodWeight);
		if(iScore > iBest)
		{
			iBest = iScore;
			pBest = pPlot;
		}
	}

	if(pBest && iBest >= W_FOOD + W_PRODUCTION)
	{
		pCitizens->SetWorkingPlot(pBest, true);
		return true;
	}
	for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		BuildingTypes eBuilding = (BuildingTypes)iI;
		if(pCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0 && pCitizens->IsCanAddSpecialistToBuilding(eBuilding))
		{
			pCitizens->DoAddSpecialistToBuilding(eBuilding, false);
			return true;
		}
	}
	if(pBest)
	{
		pCitizens->SetWorkingPlot(pBest, true);
		return true;
	}
	pCitizens->ChangeNumDefaultSpecialists(1);
	return false;
}

bool HumanizedEconomy::RemoveCitizen(CvCity* pCity, bool bRemoveForcedStatus, SpecialistTypes eDontChangeSpecialist, int iCurrentCityPopulation)
{
	CvCityCitizens* pCitizens = pCity->GetCityCitizens();
	if(iCurrentCityPopulation == -1)
	{
		iCurrentCityPopulation = pCity->getPopulation();
	}
	if(pCitizens->GetNumUnassignedCitizens() == pCity->getPopulation())
	{
		return false;
	}

	if(pCitizens->GetNumDefaultSpecialists() > 0)
	{
		if(pCitizens->GetNumDefaultSpecialists() > pCitizens->GetNumForcedDefaultSpecialists())
		{
			pCitizens->ChangeNumDefaultSpecialists(-1);
			return true;
		}
		if(pCitizens->GetNumDefaultSpecialists() > iCurrentCityPopulation)
		{
			pCitizens->ChangeNumForcedDefaultSpecialists(-1);
			pCitizens->ChangeNumDefaultSpecialists(-1);
			return true;
		}
	}

	int iFoodWeight = CitizenFoodWeight(pCity);
	CvPlot* pWorst = NULL;
	int iWorst = MAX_INT;
	for(int iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pPlot = pCitizens->GetCityPlotFromIndex(iI);
		if(pPlot == NULL || pPlot == pCity->plot() || !pCitizens->IsWorkingPlot(pPlot))
		{
			continue;
		}
		int iScore = CitizenPlotScore(pPlot, iFoodWeight);
		if(iScore < iWorst)
		{
			iWorst = iScore;
			pWorst = pPlot;
		}
	}
	if(pWorst)
	{
		pCitizens->SetWorkingPlot(pWorst, false);
		if(bRemoveForcedStatus && pCitizens->IsForcedWorkingPlot(pWorst))
		{
			pCitizens->SetForcedWorkingPlot(pWorst, false);
		}
		return true;
	}

	return pCitizens->DoRemoveWorstSpecialist(eDontChangeSpecialist);
}

bool HumanizedEconomy::MoveWorker(CvUnit* pUnit)
{
	CvPlayer& kPlayer = GET_PLAYER(pUnit->getOwner());
	CvPlot* pHere = pUnit->plot();
	if(kPlayer.GetPlotDanger(*pHere) > 0 || EnemyNear(kPlayer, pHere, 1))
	{
		CvCity* pSafe = pUnit->getDomainType() == DOMAIN_SEA && pHere->isWater() ? BoatCity(kPlayer, pHere) : NearestCity(kPlayer, pHere);
		if(pSafe && pSafe->plot() != pHere)
		{
			MoveToward(pUnit, pSafe->plot(), NO_MISSIONAI);
			return true;
		}
		pUnit->PushMission(CvTypes::getMISSION_SKIP());
		pUnit->finishMoves();
		return true;
	}

	CvPlot* pBest = NULL;
	BuildTypes eBestBuild = NO_BUILD;
	int iBest = 0;
	int iLoop = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		for(int iI = 0; iI < NUM_CITY_PLOTS; iI++)
		{
			CvPlot* pPlot = pLoopCity->GetCityCitizens()->GetCityPlotFromIndex(iI);
			if(pPlot == NULL || pPlot->getOwner() != kPlayer.GetID() || pPlot->isCity())
			{
				continue;
			}
			if(pPlot != pUnit->GetMissionAIPlot() && kPlayer.AI_plotTargetMissionAIs(pPlot, MISSIONAI_BUILD) > 0)
			{
				continue;
			}
			if(kPlayer.GetPlotDanger(*pPlot) > 0)
			{
				continue;
			}
			int iBuildScore = 0;
			BuildTypes eBuild = BestBuild(pUnit, pPlot, iBuildScore);
			if(eBuild == NO_BUILD)
			{
				continue;
			}
			int iDistance = plotDistance(pHere->getX(), pHere->getY(), pPlot->getX(), pPlot->getY());
			int iScore = iBuildScore * 100 / (2 + iDistance);
			if(iScore > iBest)
			{
				iBest = iScore;
				pBest = pPlot;
				eBestBuild = eBuild;
			}
		}
	}

	int iRoadScore = 0;
	BuildTypes eRoadBuild = NO_BUILD;
	CvPlot* pRoad = RoadTarget(kPlayer, pUnit, eRoadBuild, iRoadScore);
	if(pRoad && iRoadScore * 100 / (2 + plotDistance(pHere->getX(), pHere->getY(), pRoad->getX(), pRoad->getY())) > iBest)
	{
		pBest = pRoad;
		eBestBuild = eRoadBuild;
	}

	if(pBest == NULL)
	{
		pUnit->PushMission(CvTypes::getMISSION_SKIP());
		pUnit->finishMoves();
		return true;
	}
	if(pBest != pHere)
	{
		int iTurns = 0;
		if(!pUnit->GeneratePath(pBest, 0, false, &iTurns) || iTurns > WORKER_RANGE_TURNS)
		{
			pUnit->PushMission(CvTypes::getMISSION_SKIP());
			pUnit->finishMoves();
			return true;
		}
	}
	if(MoveToward(pUnit, pBest, MISSIONAI_BUILD) && pUnit->canMove())
	{
		pUnit->PushMission(CvTypes::getMISSION_BUILD(), eBestBuild, -1, 0, false, false, MISSIONAI_BUILD, pBest);
	}
	return true;
}

bool HumanizedEconomy::MoveSettler(CvUnit* pUnit)
{
	CvPlayer& kPlayer = GET_PLAYER(pUnit->getOwner());
	if(kPlayer.getNumCities() == 0 && pUnit->canFound(pUnit->plot()))
	{
		pUnit->PushMission(CvTypes::getMISSION_FOUND());
		return true;
	}

	int iScore = 0;
	CvPlot* pTarget = BestSettleSite(kPlayer, pUnit, pUnit->plot(), iScore);
	int iTurns = 0;
	if(pTarget && pTarget != pUnit->plot() && (!pUnit->GeneratePath(pTarget, 0, false, &iTurns) || iTurns > SETTLE_MAX_TURNS))
	{
		pTarget = NULL;
	}
	if(pTarget == NULL)
	{
		pUnit->PushMission(CvTypes::getMISSION_SKIP());
		pUnit->finishMoves();
		return true;
	}
	if(MoveToward(pUnit, pTarget, MISSIONAI_FOUND) && pUnit->canMove() && pUnit->canFound(pTarget))
	{
		Log(kPlayer, "found", "", CvString::format("%d:%d", pTarget->getX(), pTarget->getY()).c_str(), iScore);
		pUnit->PushMission(CvTypes::getMISSION_FOUND());
	}
	return true;
}

bool HumanizedEconomy::ChooseTradeRoute(CvUnit* pUnit, int& iOriginPlotIndex, int& iDestPlotIndex, TradeConnectionType& eConnectionType)
{
	CvPlayer& kPlayer = GET_PLAYER(pUnit->getOwner());
	CvCity* pCapital = kPlayer.getCapitalCity();
	CvCity* pHome = pUnit->plot()->getPlotCity();
	if(pCapital == NULL || pHome == NULL)
	{
		return false;
	}
	CvCity* pSmallest = NULL;
	int iLoop = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		if(pLoopCity != pCapital && (pSmallest == NULL || pLoopCity->getPopulation() < pSmallest->getPopulation()))
		{
			pSmallest = pLoopCity;
		}
	}
	if(pSmallest == NULL || pSmallest->getPopulation() * 10 >= pCapital->getPopulation() * 8)
	{
		return false;
	}
	CvCity* apOrigins[2] = { pHome, pCapital };
	for(int iI = 0; iI < 2; iI++)
	{
		CvCity* pOrigin = apOrigins[iI];
		if(pOrigin == pSmallest || pOrigin->getPopulation() <= pSmallest->getPopulation())
		{
			continue;
		}
		if(pUnit->canMakeTradeRouteAt(pOrigin->plot(), pSmallest->getX(), pSmallest->getY(), TRADE_CONNECTION_FOOD))
		{
			iOriginPlotIndex = pOrigin->plot()->GetPlotIndex();
			iDestPlotIndex = pSmallest->plot()->GetPlotIndex();
			eConnectionType = TRADE_CONNECTION_FOOD;
			Log(kPlayer, "food route", pOrigin->getName().c_str(), pSmallest->getName().c_str(), pSmallest->getPopulation());
			return true;
		}
	}
	return false;
}

void HumanizedEconomy::DoPurchases(CvPlayer& kPlayer)
{
	int iCities = kPlayer.getNumCities();
	if(iCities == 0)
	{
		return;
	}
	int iGold = kPlayer.GetTreasury()->GetGold();
	int iReserve = 60 + 20 * iCities;

	CvCity* pSmallest = NULL;
	int iLoop = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		if(pLoopCity->IsPuppet())
		{
			continue;
		}
		if(pSmallest == NULL || pLoopCity->getPopulation() < pSmallest->getPopulation())
		{
			pSmallest = pLoopCity;
		}
	}
	if(pSmallest == NULL)
	{
		return;
	}

	if(kPlayer.GetNumUnitsWithUnitAI(UNITAI_WORKER, true, false) < iCities)
	{
		UnitTypes eWorker = UnitWithAI(pSmallest, UNITAI_WORKER);
		if(eWorker != NO_UNIT && pSmallest->IsCanPurchase(true, true, eWorker, NO_BUILDING, NO_PROJECT, YIELD_GOLD) && iGold - pSmallest->GetPurchaseCost(eWorker) >= iReserve)
		{
			Log(kPlayer, "buy unit", GC.getUnitInfo(eWorker)->GetType(), pSmallest->getName().c_str(), iGold);
			pSmallest->Purchase(eWorker, NO_BUILDING, NO_PROJECT, YIELD_GOLD);
			return;
		}
	}

	const int iGift = 400;
	if(GC.getGame().getElapsedGameTurns() >= 100 && iGold - iGift >= iReserve)
	{
		PlayerTypes eBestMinor = NO_PLAYER;
		int iBestFriendship = -MAX_INT;
		for(int iMinor = MAX_MAJOR_CIVS; iMinor < MAX_CIV_PLAYERS; iMinor++)
		{
			CvPlayer& kMinor = GET_PLAYER((PlayerTypes)iMinor);
			if(!kMinor.isAlive() || !kMinor.isMinorCiv() || !GET_TEAM(kPlayer.getTeam()).isHasMet(kMinor.getTeam()) || GET_TEAM(kPlayer.getTeam()).isAtWar(kMinor.getTeam()))
			{
				continue;
			}
			CvMinorCivAI* pMinorAI = kMinor.GetMinorCivAI();
			MinorCivTraitTypes eTrait = pMinorAI->GetTrait();
			if((eTrait != MINOR_CIV_TRAIT_MARITIME && eTrait != MINOR_CIV_TRAIT_MERCANTILE) || pMinorAI->IsAllies(kPlayer.GetID()))
			{
				continue;
			}
			int iFriendship = pMinorAI->GetEffectiveFriendshipWithMajor(kPlayer.GetID()) + (eTrait == MINOR_CIV_TRAIT_MARITIME ? 1000 : 0);
			if(iFriendship > iBestFriendship)
			{
				iBestFriendship = iFriendship;
				eBestMinor = (PlayerTypes)iMinor;
			}
		}
		if(eBestMinor != NO_PLAYER)
		{
			Log(kPlayer, "gift", GET_PLAYER(eBestMinor).getCivilizationShortDescription(), "", iGift);
			GET_PLAYER(eBestMinor).GetMinorCivAI()->DoGoldGiftFromMajor(kPlayer.GetID(), iGift);
			return;
		}
	}

	BuildingTypes eBest = NO_BUILDING;
	int iBest = 0;
	for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		BuildingTypes eBuilding = (BuildingTypes)iI;
		CvBuildingEntry* pkBuilding = GC.getBuildingInfo(eBuilding);
		if(pkBuilding == NULL || !pSmallest->IsCanPurchase(true, true, NO_UNIT, eBuilding, NO_PROJECT, YIELD_GOLD))
		{
			continue;
		}
		int iCost = pSmallest->GetPurchaseCost(eBuilding);
		if(iGold - iCost < iReserve)
		{
			continue;
		}
		int iScore = BuildingValue(pSmallest, pkBuilding) * 1000 / std::max(1, iCost);
		if(iScore > iBest)
		{
			iBest = iScore;
			eBest = eBuilding;
		}
	}
	if(eBest != NO_BUILDING)
	{
		Log(kPlayer, "buy building", GC.getBuildingInfo(eBest)->GetType(), pSmallest->getName().c_str(), iGold);
		pSmallest->Purchase(NO_UNIT, eBest, NO_PROJECT, YIELD_GOLD);
		return;
	}

	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		for(int iI = 1; iI < NUM_CITY_PLOTS; iI++)
		{
			CvPlot* pPlot = pLoopCity->GetCityCitizens()->GetCityPlotFromIndex(iI);
			if(pPlot == NULL || pPlot->getOwner() != NO_PLAYER || !IsLuxury(pPlot->getResourceType(kPlayer.getTeam())))
			{
				continue;
			}
			if(kPlayer.getNumResourceAvailable(pPlot->getResourceType(kPlayer.getTeam()), true) > 0)
			{
				continue;
			}
			if(pLoopCity->CanBuyPlot(pPlot->getX(), pPlot->getY()) && iGold - pLoopCity->GetBuyPlotCost(pPlot->getX(), pPlot->getY()) >= iReserve)
			{
				Log(kPlayer, "buy plot", "", CvString::format("%s %d:%d", pLoopCity->getName().c_str(), pPlot->getX(), pPlot->getY()).c_str(), iGold);
				pLoopCity->BuyPlot(pPlot->getX(), pPlot->getY());
				return;
			}
		}
	}
}
