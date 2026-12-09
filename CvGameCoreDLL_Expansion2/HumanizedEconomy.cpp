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
#include "CvProjectClasses.h"
#include "CvReligionClasses.h"
#include "CvBeliefClasses.h"
#include "CvDiplomacyAI.h"
#include "HumanizedEconomy.h"
#include "HumanizedJournal.h"
#include "HumanizedPlan.h"
#include "LintFree.h"

namespace
{
const int SETTLE_RANGE = 10;
const int SETTLE_MAX_TURNS = 10;
const int SETTLE_MIN_SITE = 40;
const int SETTLE_HERE_PERCENT = 80;
const int WORKER_RANGE_TURNS = 8;
const int PROPHET_LIMIT = 3;
const int SEA_WORKER_RANGE_TURNS = 30;
const int SCORE_DEFENSE = 150000;
const int SCORE_SETTLER = 100000;
const int SCORE_WORKER = 60000;
const int SCORE_WORKER_EXTRA = 15000;
const int SCORE_WORK_BOAT = 25000;
const int SCORE_ARMY = 20000;
const int SCORE_TRADE = 30000;
const int SCORE_SPACE = 120000;

const int W_FOOD = 50;
const int W_PRODUCTION = 50;
const int W_GOLD = 15;
const int W_SCIENCE = 40;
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
	bool bFile = GC.getLogging() && GC.getAILogging();
	if(!bFile && !HumanizedJournal::IsEnabled())
	{
		return;
	}
	CvString strEntry;
	strEntry.Format("%s, %s, %s, %d", szKind, szWhat, szWhere, iScore);
	HumanizedJournal::AiLog(kPlayer.GetID(), strEntry.c_str());
	FILogFile* pLog = bFile ? LOGFILEMGR.GetLog("HumanizedEconomyLog.csv", FILogFile::kDontTimeStamp) : NULL;
	if(!pLog)
	{
		return;
	}
	CvString strLog;
	strLog.Format("%03d, %d, %s", GC.getGame().getElapsedGameTurns(), (int)kPlayer.GetID(), strEntry.c_str());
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

int CombatUnitsInProduction(CvPlayer& kPlayer, bool bLandOnly)
{
	int iCount = 0;
	int iLoop = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		const UnitTypes eUnit = pLoopCity->getProductionUnit();
		if(eUnit != NO_UNIT && GC.getUnitInfo(eUnit)->GetCombat() > 0 && (!bLandOnly || GC.getUnitInfo(eUnit)->GetDomainType() == DOMAIN_LAND))
		{
			iCount++;
		}
	}
	return iCount;
}

int PeaceArmyTarget(CvPlayer& kPlayer)
{
	return GC.getGame().isOption(GAMEOPTION_NO_BARBARIANS) ? std::max(1, kPlayer.getNumCities() / 2) : kPlayer.getNumCities() + 1;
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

bool IsSpaceResource(ResourceTypes eResource)
{
	static std::vector<bool> s_abSpace;
	if(s_abSpace.empty())
	{
		s_abSpace.resize(GC.getNumResourceInfos() + 1, false);
		for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
		{
			CvUnitEntry* pkUnit = GC.getUnitInfo((UnitTypes)iI);
			for(int iR = 0; pkUnit && pkUnit->GetSpaceshipProject() != NO_PROJECT && iR < GC.getNumResourceInfos(); iR++)
			{
				s_abSpace[iR] = s_abSpace[iR] || pkUnit->GetResourceQuantityRequirement(iR) > 0;
			}
		}
	}
	return eResource >= 0 && eResource < GC.getNumResourceInfos() && s_abSpace[eResource];
}

bool SpaceResourceWanted(CvPlayer& kPlayer, ResourceTypes eResource, int iNeed = 2)
{
	return eResource != NO_RESOURCE && kPlayer.getNumResourceAvailable(eResource, true) < iNeed && IsSpaceResource(eResource);
}

bool AllyAllowed()
{
#ifdef NO_AI_ALLYING_CS
	return !GC.getGame().isOption("GAMEOPTION_AI_TWEAKS");
#else
	return true;
#endif
}

bool MinorUsable(CvPlayer& kPlayer, CvPlayer& kMinor)
{
	return kMinor.isAlive() && kMinor.isMinorCiv() && GET_TEAM(kPlayer.getTeam()).isHasMet(kMinor.getTeam()) && !GET_TEAM(kPlayer.getTeam()).isAtWar(kMinor.getTeam());
}

int MinorRank(CvPlayer& kPlayer, CvPlayer& kMinor)
{
	const bool bAllied = kMinor.GetMinorCivAI()->IsAllies(kPlayer.GetID());
	int iBonus = 0;
	for(int iR = 0; iR < GC.getNumResourceInfos(); iR++)
	{
		const ResourceTypes eResource = (ResourceTypes)iR;
		if(kMinor.getNumResourceTotal(eResource, false) + kMinor.getResourceExport(eResource) <= 0)
		{
			continue;
		}
		if(SpaceResourceWanted(kPlayer, eResource, 2 + (bAllied ? kMinor.getResourceExport(eResource) : 0)))
		{
			iBonus = std::max(iBonus, 20);
		}
		else if(IsLuxury(eResource) && kPlayer.getNumResourceTotal(eResource, false) == 0 && (kPlayer.getNumResourceAvailable(eResource, true) == 0 || bAllied))
		{
			iBonus = std::max(iBonus, 10);
		}
	}
	const MinorCivTraitTypes eTrait = kMinor.GetMinorCivAI()->GetTrait();
	int iType = 1;
	if(eTrait == MINOR_CIV_TRAIT_MERCANTILE)
	{
		iType = 6;
	}
	else if(eTrait == MINOR_CIV_TRAIT_SCIENTIFIC)
	{
		iType = 5;
	}
	else if(eTrait == MINOR_CIV_TRAIT_MARITIME)
	{
		iType = 4;
	}
	else if(eTrait == MINOR_CIV_TRAIT_MANUFACTORY)
	{
		iType = 3;
	}
	else if(eTrait == MINOR_CIV_TRAIT_CULTURED)
	{
		iType = 2;
	}
	return iBonus + iType;
}

int QuestRank(CvPlayer& kPlayer, MinorCivQuestTypes eQuest, int iData1, int iTurnsNeeded = 0)
{
	int iBest = 0;
	for(int iMinor = MAX_MAJOR_CIVS; iMinor < MAX_CIV_PLAYERS; iMinor++)
	{
		CvPlayer& kMinor = GET_PLAYER((PlayerTypes)iMinor);
		if(MinorUsable(kPlayer, kMinor) && kMinor.GetMinorCivAI()->IsActiveQuestForPlayer(kPlayer.GetID(), eQuest) && kMinor.GetMinorCivAI()->GetQuestData1(kPlayer.GetID(), eQuest) == iData1 && (iTurnsNeeded <= 0 || kMinor.GetMinorCivAI()->GetQuestTurnsRemaining(kPlayer.GetID(), eQuest, GC.getGame().getGameTurn()) >= iTurnsNeeded))
		{
			iBest = std::max(iBest, MinorRank(kPlayer, kMinor));
		}
	}
	return iBest;
}

bool QuestResourceWanted(CvPlayer& kPlayer, ResourceTypes eResource)
{
	CvResourceInfo* pkResource = eResource != NO_RESOURCE ? GC.getResourceInfo(eResource) : NULL;
	return pkResource && pkResource->getResourceUsage() != RESOURCEUSAGE_BONUS && kPlayer.getNumResourceTotal(eResource, true) == 0 && QuestRank(kPlayer, MINOR_CIV_QUEST_CONNECT_RESOURCE, eResource) >= 2;
}

int RivalInfluence(PlayerTypes eMe, CvMinorCivAI* pMinorAI)
{
	int iBest = 0;
	for(int iMajor = 0; iMajor < MAX_MAJOR_CIVS; iMajor++)
	{
		if(iMajor != (int)eMe && GET_PLAYER((PlayerTypes)iMajor).isAlive())
		{
			iBest = std::max(iBest, pMinorAI->GetEffectiveFriendshipWithMajor((PlayerTypes)iMajor));
		}
	}
	return iBest;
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

int SiteValue(CvPlayer& kPlayer, CvPlot* pPlot)
{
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
	return iScore;
}

bool PathSafe(CvPlayer& kPlayer, const CvUnit* pUnit);

CvPlot* BestSettleSite(CvPlayer& kPlayer, CvUnit* pUnit, const CvPlot* pFrom, int& iBestScore, bool bReachable = false, bool bIgnoreDanger = false, bool bSafePath = false)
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
			if(pPlot->getArea() != pFrom->getArea() || (!bIgnoreDanger && (kPlayer.GetPlotDanger(*pPlot) > 0 || EnemyNear(kPlayer, pPlot, 2))))
			{
				continue;
			}
			int iScore = SiteValue(kPlayer, pPlot);
			iScore -= plotDistance(pFrom->getX(), pFrom->getY(), pPlot->getX(), pPlot->getY()) * 3;
			if(iScore > iBestScore)
			{
				int iTurns = 0;
				if(bReachable && pUnit && pPlot != pUnit->plot() && (!pUnit->GeneratePath(pPlot, 0, false, &iTurns) || iTurns > SETTLE_MAX_TURNS || (bSafePath && !PathSafe(kPlayer, pUnit))))
				{
					continue;
				}
				if(pUnit == NULL && GC.getStepFinder().GetStepDistanceBetweenPoints(kPlayer.GetID(), NO_PLAYER, const_cast<CvPlot*>(pFrom), pPlot) < 0)
				{
					continue;
				}
				iBestScore = iScore;
				pBest = pPlot;
			}
		}
	}
	return pBest;
}

bool IsFaithOnly(CvBuildingEntry* pkBuilding)
{
	if(pkBuilding->GetYieldChange(YIELD_FAITH) <= 0 || pkBuilding->GetHappiness() + pkBuilding->GetUnmoddedHappiness() > 0)
	{
		return false;
	}
	for(int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
	{
		if(iYield != YIELD_FAITH && (pkBuilding->GetYieldChange(iYield) > 0 || pkBuilding->GetYieldModifier(iYield) > 0))
		{
			return false;
		}
	}
	return true;
}

int BuildingValue(CvCity* pCity, CvBuildingEntry* pkBuilding)
{
	CvPlayer& kPlayer = GET_PLAYER(pCity->getOwner());
	if(pkBuilding->GetMutuallyExclusiveGroup() != -1)
	{
		for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
		{
			CvBuildingEntry* pkOther = GC.getBuildingInfo((BuildingTypes)iI);
			if(pkOther && pkOther != pkBuilding && pkOther->GetMutuallyExclusiveGroup() == pkBuilding->GetMutuallyExclusiveGroup() && pkOther->GetYieldForEachBuildingInEmpire(YIELD_FOOD) > 0 && pkBuilding->GetYieldForEachBuildingInEmpire(YIELD_FOOD) == 0)
			{
				int iMax = pkOther->GetMaxYieldForEachBuildingInEmpire(YIELD_FOOD) > 0 ? pkOther->GetMaxYieldForEachBuildingInEmpire(YIELD_FOOD) : 4;
				if(kPlayer.getBuildingClassCount((BuildingClassTypes)pkOther->GetBuildingClassType()) < iMax)
				{
					return -1000;
				}
			}
		}
	}
	if(strcmp(pkBuilding->GetType(), "BUILDING_MONUMENT") == 0 && kPlayer.getNumCities() <= 4)
	{
		PolicyTypes eLegalism = (PolicyTypes)GC.getInfoTypeForString("POLICY_LEGALISM", true);
		if(eLegalism != NO_POLICY && !kPlayer.GetPlayerPolicies()->HasPolicy(eLegalism))
		{
			return -1000;
		}
	}
	if(IsFaithOnly(pkBuilding) && GC.getGame().getElapsedGameTurns() < 150)
	{
		return -1000;
	}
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
		if(pkBuilding->GetGlobalYieldModifier(iYield) > 0)
		{
			int iEmpire = 0;
			int iCityLoop = 0;
			for(CvCity* pLoopCity = kPlayer.firstCity(&iCityLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iCityLoop))
			{
				iEmpire += pLoopCity->getYieldRate((YieldTypes)iYield, false);
			}
			iChange += pkBuilding->GetGlobalYieldModifier(iYield) * iEmpire;
		}
		iChange += pkBuilding->GetYieldChangePerPop(iYield) * pCity->getPopulation();
		if(pkBuilding->GetYieldForEachBuildingInEmpire(iYield) > 0)
		{
			int iMax = pkBuilding->GetMaxYieldForEachBuildingInEmpire(iYield) > 0 ? pkBuilding->GetMaxYieldForEachBuildingInEmpire(iYield) : 4;
			if(kPlayer.getBuildingClassCount((BuildingClassTypes)pkBuilding->GetBuildingClassType()) < iMax)
			{
				iChange += iMax * pkBuilding->GetYieldForEachBuildingInEmpire(iYield) * 100;
			}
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
		int iWeight = iExcess < 0 ? 400 : (iExcess < 4 ? 300 : (iExcess < 8 ? 150 : 60));
		iValue += iHappiness * iWeight;
	}
	iValue += pkBuilding->GetSpecialistCount() * 20 + pkBuilding->GetGreatWorkCount() * 15;
	for(int iR = 0; iR < GC.getNumResourceInfos(); iR++)
	{
		if(pkBuilding->GetResourceQuantity(iR) > 0 && SpaceResourceWanted(kPlayer, (ResourceTypes)iR, 6))
		{
			iValue += pkBuilding->GetResourceQuantity(iR) * 300;
		}
	}
	iValue -= pkBuilding->GetGoldMaintenance() * W_GOLD * (kPlayer.calculateGoldRate() < 3 ? 2 : 1) / 2;
	return iValue;
}

int UnlockValue(CvCity* pCity, CvBuildingEntry* pkBuilding)
{
	CvPlayer& kPlayer = GET_PLAYER(pCity->getOwner());
	CvCity* pCapital = kPlayer.getCapitalCity();
	if(pCapital == NULL)
	{
		return 0;
	}
	const BuildingClassTypes eClass = (BuildingClassTypes)pkBuilding->GetBuildingClassType();
	const CvCivilizationInfo& kCiv = kPlayer.getCivilizationInfo();
	CvTeamTechs* pTechs = GET_TEAM(kPlayer.getTeam()).GetTeamTechs();
	int iBest = 0;
	for(int iI = 0; iI < GC.getNumBuildingClassInfos(); iI++)
	{
		CvBuildingClassInfo* pkClass = GC.getBuildingClassInfo((BuildingClassTypes)iI);
		const BuildingTypes eWonder = (BuildingTypes)kCiv.getCivilizationBuildings(iI);
		CvBuildingEntry* pkWonder = eWonder != NO_BUILDING ? GC.getBuildingInfo(eWonder) : NULL;
		if(pkClass == NULL || pkWonder == NULL || !isNationalWonderClass(*pkClass) || pkWonder->GetPrereqNumOfBuildingClass(eClass) != -1 || kPlayer.getBuildingClassCount((BuildingClassTypes)iI) > 0)
		{
			continue;
		}
		if(pkWonder->GetPrereqAndTech() != NO_TECH && !pTechs->HasTech((TechTypes)pkWonder->GetPrereqAndTech()))
		{
			continue;
		}
		iBest = std::max(iBest, BuildingValue(pCapital, pkWonder));
	}
	if(iBest <= 0)
	{
		return 0;
	}
	int iCities = 0;
	int iLoop = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		if(!pLoopCity->IsPuppet())
		{
			iCities++;
		}
	}
	return iBest / std::max(1, iCities - kPlayer.getBuildingClassCount(eClass));
}

bool IsGrowthWonder(CvBuildingEntry* pkBuilding)
{
	if(pkBuilding->GetYieldChange(YIELD_FOOD) > 0 || pkBuilding->GetYieldModifier(YIELD_FOOD) > 0 || pkBuilding->GetGlobalYieldModifier(YIELD_FOOD) > 0)
	{
		return true;
	}
	return pkBuilding->GetHappiness() + pkBuilding->GetUnmoddedHappiness() > 0;
}

bool ExpansionAllowed(CvPlayer& kPlayer, int iSettlers)
{
	const int iTarget = std::max(4, GC.getMap().getWorldInfo().getTargetNumCities());
	if(kPlayer.getNumCities() + iSettlers >= iTarget)
		return false;
	const int iNeed = kPlayer.getNumCities() < 2 ? 2 : std::max(4, GC.getUNHAPPINESS_PER_CITY() + GC.getUNHAPPINESS_PER_POPULATION());
	return kPlayer.GetExcessHappiness() >= iNeed;
}

bool CitySettlerReady(CvCity* pCity)
{
	return pCity->getPopulation() >= (pCity->isCapital() ? 3 : 4) && pCity->foodDifference() >= 2;
}

bool SettlerWanted(CvPlayer& kPlayer, CvCity* pCity)
{
	int iSettlers = kPlayer.GetNumUnitsWithUnitAI(UNITAI_SETTLE, true);
	int iTraining = iSettlers - kPlayer.GetNumUnitsWithUnitAI(UNITAI_SETTLE, false);
	if(iTraining > 0 || !ExpansionAllowed(kPlayer, iSettlers))
	{
		return false;
	}
	if(pCity)
	{
		if(!CitySettlerReady(pCity))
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

bool SeaPlotWanted(CvPlayer& kPlayer, const CvPlot* pPlot)
{
	if(!pPlot->isWater() || pPlot->getOwner() != kPlayer.GetID() || pPlot->getImprovementType() != NO_IMPROVEMENT)
	{
		return false;
	}
	const ResourceTypes eResource = pPlot->getResourceType(kPlayer.getTeam());
	if(eResource == NO_RESOURCE)
	{
		return false;
	}
	if(pPlot->getWorkingCity() == NULL && !(IsLuxury(eResource) && kPlayer.getNumResourceAvailable(eResource, true) == 0))
	{
		return false;
	}
	for(int iB = 0; iB < GC.getNumBuildInfos(); iB++)
	{
		CvBuildInfo* pkBuild = GC.getBuildInfo((BuildTypes)iB);
		CvImprovementEntry* pkMade = pkBuild && pkBuild->getImprovement() != NO_IMPROVEMENT ? GC.getImprovementInfo((ImprovementTypes)pkBuild->getImprovement()) : NULL;
		if(pkMade && pkMade->IsImprovementResourceMakesValid(eResource) && kPlayer.canBuild(pPlot, (BuildTypes)iB))
		{
			return true;
		}
	}
	return false;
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

bool CityMakesBoat(const CvCity* pCity)
{
	const UnitTypes eUnit = pCity->getProductionUnit();
	return pCity->isProductionUnit() && eUnit != NO_UNIT && GC.getUnitInfo(eUnit)->GetDefaultUnitAIType() == UNITAI_WORKER_SEA;
}

bool BoatCanCross(CvPlayer& kPlayer, CvUnitEntry* pkBoat, const CvPlot* pPlot)
{
	if(pPlot->isCity())
	{
		return pPlot->getOwner() == kPlayer.GetID();
	}
	if(pPlot->isImpassable())
	{
		return false;
	}
	const TeamTypes eTeam = kPlayer.getTeam();
	if(!pPlot->isWater() || !pPlot->isRevealed(eTeam))
	{
		return false;
	}
	const TeamTypes ePlotTeam = pPlot->getTeam();
	if(ePlotTeam == eTeam)
	{
		return true;
	}
	if(ePlotTeam != NO_TEAM && !GET_TEAM(ePlotTeam).isMinorCiv() && !GET_TEAM(ePlotTeam).IsAllowsOpenBordersToTeam(eTeam))
	{
		return false;
	}
	for(int iP = 0; iP < GC.getNumPromotionInfos(); iP++)
	{
		CvPromotionEntry* pkPromotion = GC.getPromotionInfo((PromotionTypes)iP);
		if(pkPromotion == NULL || !pkBoat->GetFreePromotions(iP) || !pkPromotion->GetTerrainImpassable(pPlot->getTerrainType()))
		{
			continue;
		}
		const TechTypes eTech = (TechTypes)pkPromotion->GetTerrainPassableTech(pPlot->getTerrainType());
		if(eTech == NO_TECH || !GET_TEAM(eTeam).GetTeamTechs()->HasTech(eTech))
		{
			return false;
		}
	}
	return true;
}

void BoatReach(CvPlayer& kPlayer, CvPlot* pStart, std::vector<bool>& abReach)
{
	abReach.assign(GC.getMap().numPlots(), false);
	const UnitTypes eBoat = (UnitTypes)GC.getInfoTypeForString("UNIT_WORKBOAT", true);
	CvUnitEntry* pkBoat = eBoat != NO_UNIT ? GC.getUnitInfo(eBoat) : NULL;
	if(pkBoat == NULL)
	{
		return;
	}
	const int iMaxSteps = SEA_WORKER_RANGE_TURNS * std::max(1, pkBoat->GetMoves());
	std::vector<int> aiFront(1, pStart->GetPlotIndex());
	abReach[pStart->GetPlotIndex()] = true;
	for(int iStep = 0; iStep < iMaxSteps && !aiFront.empty(); iStep++)
	{
		std::vector<int> aiNext;
		for(size_t i = 0; i < aiFront.size(); i++)
		{
			CvPlot* pPlot = GC.getMap().plotByIndexUnchecked(aiFront[i]);
			for(int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
			{
				CvPlot* pNext = plotDirection(pPlot->getX(), pPlot->getY(), (DirectionTypes)iDir);
				if(pNext && !abReach[pNext->GetPlotIndex()] && BoatCanCross(kPlayer, pkBoat, pNext))
				{
					abReach[pNext->GetPlotIndex()] = true;
					aiNext.push_back(pNext->GetPlotIndex());
				}
			}
		}
		aiFront.swap(aiNext);
	}
}

bool BoatHasWork(CvPlayer& kPlayer, CvUnit* pUnit)
{
	std::vector<bool> abReach;
	BoatReach(kPlayer, pUnit->plot(), abReach);
	CvPlotsVector& aiPlots = kPlayer.GetPlots();
	for(uint ui = 0; ui < aiPlots.size() && aiPlots[ui] != -1; ui++)
	{
		CvPlot* pPlot = GC.getMap().plotByIndex(aiPlots[ui]);
		if(pPlot && abReach[pPlot->GetPlotIndex()] && SeaPlotWanted(kPlayer, pPlot))
		{
			return true;
		}
	}
	return false;
}

int BoatsMissing(CvPlayer& kPlayer, CvCity* pCity, bool& bLuxury)
{
	bLuxury = false;
	if(!pCity->plot()->isCoastalLand(0))
	{
		return 0;
	}
	std::vector<bool> abOutside(GC.getNumResourceInfos(), false);
	std::vector<bool> abReach;
	int iWanted = 0;
	CvPlotsVector& aiPlots = kPlayer.GetPlots();
	for(uint ui = 0; ui < aiPlots.size() && aiPlots[ui] != -1; ui++)
	{
		CvPlot* pPlot = GC.getMap().plotByIndex(aiPlots[ui]);
		if(pPlot == NULL || !SeaPlotWanted(kPlayer, pPlot))
		{
			continue;
		}
		const ResourceTypes eResource = pPlot->getResourceType(kPlayer.getTeam());
		const bool bOutside = pPlot->getWorkingCity() == NULL;
		if((bOutside && abOutside[eResource]) || BoatCity(kPlayer, pPlot) != pCity)
		{
			continue;
		}
		if(abReach.empty())
		{
			BoatReach(kPlayer, pCity->plot(), abReach);
		}
		if(!abReach[pPlot->GetPlotIndex()])
		{
			continue;
		}
		abOutside[eResource] = abOutside[eResource] || bOutside;
		iWanted++;
		bLuxury = bLuxury || (IsLuxury(eResource) && kPlayer.getNumResourceAvailable(eResource, true) == 0 && kPlayer.AI_plotTargetMissionAIs(pPlot, MISSIONAI_BUILD) == 0);
	}
	if(iWanted == 0)
	{
		return 0;
	}
	int iHave = CityMakesBoat(pCity) && pCity->getProductionTurnsLeft() <= 5 ? 1 : 0;
	int iLoop = 0;
	for(CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pLoopUnit->AI_getUnitAIType() != UNITAI_WORKER_SEA || pLoopUnit->isDelayedDeath())
		{
			continue;
		}
		const CvPlot* pTarget = pLoopUnit->GetMissionAIPlot();
		CvPlot* pHere = pLoopUnit->plot();
		const CvCity* pOwner = pTarget && SeaPlotWanted(kPlayer, pTarget) ? BoatCity(kPlayer, pTarget) : (pHere->isCity() ? pHere->getPlotCity() : BoatCity(kPlayer, pHere));
		if(pOwner == pCity)
		{
			iHave++;
		}
	}
	return std::max(0, iWanted - iHave);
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

int LandScouts(CvPlayer& kPlayer)
{
	int iCount = 0;
	int iLoop = 0;
	for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pUnit->getDomainType() == DOMAIN_LAND && pUnit->AI_getUnitAIType() == UNITAI_EXPLORE && pUnit->getUnitInfo().GetDefaultUnitAIType() == UNITAI_EXPLORE)
			iCount++;
	}
	for(const CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		if(pCity->getProductionUnit() != NO_UNIT && pCity->getProductionUnitAI() == UNITAI_EXPLORE)
			iCount++;
	}
	return iCount;
}

bool SeaRouteCity(CvPlayer& kPlayer, CvCity* pOnly)
{
	int iLoop = 0;
	for(CvCity* pOrigin = kPlayer.firstCity(&iLoop); pOrigin != NULL; pOrigin = kPlayer.nextCity(&iLoop))
	{
		if((pOnly && pOrigin != pOnly) || !pOrigin->isCoastal() || UnitWithAI(pOrigin, UNITAI_TRADE_UNIT, DOMAIN_SEA) == NO_UNIT)
		{
			continue;
		}
		int iDestLoop = 0;
		for(CvCity* pDest = kPlayer.firstCity(&iDestLoop); pDest != NULL; pDest = kPlayer.nextCity(&iDestLoop))
		{
			if(pDest != pOrigin && pDest->isCoastal() && GC.getGame().GetGameTrade()->IsValidTradeRoutePath(pOrigin, pDest, DOMAIN_SEA))
			{
				return true;
			}
		}
	}
	return false;
}

struct Choice
{
	CvCityBuildable m_kBuildable;
	int m_iScore;
	UnitAITypes m_eUnitAI;
};

const char* BuildableName(const CvCityBuildable& kBuildable)
{
	const char* szName = NULL;
	switch(kBuildable.m_eBuildableType)
	{
	case CITY_BUILDABLE_UNIT:
		szName = GC.getUnitInfo((UnitTypes)kBuildable.m_iIndex) ? GC.getUnitInfo((UnitTypes)kBuildable.m_iIndex)->GetType() : NULL;
		break;
	case CITY_BUILDABLE_BUILDING:
		szName = GC.getBuildingInfo((BuildingTypes)kBuildable.m_iIndex) ? GC.getBuildingInfo((BuildingTypes)kBuildable.m_iIndex)->GetType() : NULL;
		break;
	case CITY_BUILDABLE_PROCESS:
		szName = GC.getProcessInfo((ProcessTypes)kBuildable.m_iIndex) ? GC.getProcessInfo((ProcessTypes)kBuildable.m_iIndex)->GetType() : NULL;
		break;
	case CITY_BUILDABLE_PROJECT:
		szName = GC.getProjectInfo((ProjectTypes)kBuildable.m_iIndex) ? GC.getProjectInfo((ProjectTypes)kBuildable.m_iIndex)->GetType() : NULL;
		break;
	default:
		break;
	}
	return szName ? szName : "?";
}

CvString CityState(CvCity* pCity)
{
	return CvString::format("%s pop %d food %d stored %d/%d prod %d sci %d gold %d specialists %d excess %d", pCity->getNameKey(), pCity->getPopulation(), pCity->foodDifference(), pCity->getFood(), pCity->growthThreshold(), pCity->getYieldRate(YIELD_PRODUCTION, false), pCity->getYieldRate(YIELD_SCIENCE, false), pCity->getYieldRate(YIELD_GOLD, false), pCity->GetCityCitizens()->GetTotalSpecialistCount(), GET_PLAYER(pCity->getOwner()).GetExcessHappiness());
}

CvString PlotYields(const CvPlot* pPlot)
{
	return CvString::format("%d:%d f%d p%d g%d s%d c%d", pPlot->getX(), pPlot->getY(), pPlot->getYield(YIELD_FOOD), pPlot->getYield(YIELD_PRODUCTION), pPlot->getYield(YIELD_GOLD), pPlot->getYield(YIELD_SCIENCE), pPlot->getYield(YIELD_CULTURE));
}

void Consider(Choice& kBest, CityBuildableType eType, int iIndex, int iScore, UnitAITypes eUnitAI = NO_UNITAI)
{
	if(iIndex >= 0 && iScore > kBest.m_iScore)
	{
		kBest.m_kBuildable.m_eBuildableType = eType;
		kBest.m_kBuildable.m_iIndex = iIndex;
		kBest.m_iScore = iScore;
		kBest.m_eUnitAI = eUnitAI;
	}
}

int CitizenFoodWeight(CvCity* pCity)
{
	CvPlayer& kPlayer = GET_PLAYER(pCity->getOwner());
	int iSurplus = pCity->foodDifference();
	int iExcess = kPlayer.GetExcessHappiness();
	if(iExcess < 0)
	{
		return iSurplus < 0 ? 60 : 10;
	}
	int iAverage = AverageCityPopulation(kPlayer);
	int iWeight = 45;
	if(pCity->isCapital())
	{
		iWeight = 60;
	}
	else if(pCity->getPopulation() > iAverage + 2)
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

bool CivilianSpaceFree(const CvPlot* pPlot, const CvUnit* pUnit)
{
	for(int iI = 0; iI < pPlot->getNumUnits(); iI++)
	{
		CvUnit* pLoopUnit = pPlot->getUnitByIndex(iI);
		if(pLoopUnit && pLoopUnit != pUnit && pLoopUnit->getOwner() == pUnit->getOwner() && !pLoopUnit->IsCombatUnit() && !pLoopUnit->isTrade() && !pLoopUnit->isCargo())
		{
			return false;
		}
	}
	return true;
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
	if(pkBuild == NULL || pkBuild->getRoute() != NO_ROUTE || (pkBuild->isRepair() && !pPlot->IsImprovementPillaged()) || (pkBuild->isKill() && pUnit->getDomainType() != DOMAIN_SEA))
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
	const ImprovementTypes eMade = pkBuild->isRepair() ? pPlot->getImprovementType() : (ImprovementTypes)pkBuild->getImprovement();
	CvImprovementEntry* pkMade = eMade != NO_IMPROVEMENT ? GC.getImprovementInfo(eMade) : NULL;
	bool bConnects = pkMade && eResource != NO_RESOURCE && pkMade->IsImprovementResourceTrade(eResource);
	if(bConnects && IsLuxury(eResource))
	{
		iScore += GET_PLAYER(eOwner).getNumResourceAvailable(eResource, true) > 0 ? 60 : 250;
	}
	else if(bConnects && SpaceResourceWanted(GET_PLAYER(eOwner), eResource))
	{
		iScore += 250;
	}
	else if(bConnects && QuestResourceWanted(GET_PLAYER(eOwner), eResource))
	{
		iScore += 250;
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
		CvCityCitizens* pCitizens = pLoopCity->GetCityCitizens();
		for(int iI = 1; iI < NUM_CITY_PLOTS; iI++)
		{
			CvPlot* pPlot = pCitizens->GetCityPlotFromIndex(iI);
			if(pPlot == NULL || (pPlot->getOwner() != kPlayer.GetID() && pPlot->getOwner() != NO_PLAYER))
			{
				continue;
			}
			bool bOwned = pPlot->getOwner() == kPlayer.GetID();
			ResourceTypes eResource = pPlot->getResourceType(kPlayer.getTeam());
			CvResourceInfo* pkResource = eResource != NO_RESOURCE ? GC.getResourceInfo(eResource) : NULL;
			if(pkResource && pPlot->getImprovementType() == NO_IMPROVEMENT)
			{
				bool bUnlocks = pkResource->getTechCityTrade() == eTech;
				FeatureTypes eCover = pPlot->getFeatureType();
				if(!bUnlocks && eCover != NO_FEATURE)
				{
					for(int iB = 0; iB < GC.getNumBuildInfos(); iB++)
					{
						CvBuildInfo* pkBuild = GC.getBuildInfo((BuildTypes)iB);
						CvImprovementEntry* pkMade = pkBuild && pkBuild->getImprovement() != NO_IMPROVEMENT ? GC.getImprovementInfo((ImprovementTypes)pkBuild->getImprovement()) : NULL;
						if(pkMade && pkMade->IsImprovementResourceTrade(eResource) && pkBuild->isFeatureRemove(eCover) && pkBuild->getFeatureTech(eCover) == eTech)
						{
							bUnlocks = true;
							break;
						}
					}
				}
				if(bUnlocks)
				{
					int iResource = IsLuxury(eResource) ? (kPlayer.getNumResourceAvailable(eResource, true) > 0 ? 120 : 400) : 100;
					iValue += bOwned ? iResource : iResource * 2 / 3;
				}
			}
			if(!bOwned)
			{
				continue;
			}
			FeatureTypes eFeature = pPlot->getFeatureType();
			if(eFeature != NO_FEATURE && eResource == NO_RESOURCE && pPlot->getImprovementType() == NO_IMPROVEMENT)
			{
				for(int iB = 0; iB < GC.getNumBuildInfos(); iB++)
				{
					CvBuildInfo* pkBuild = GC.getBuildInfo((BuildTypes)iB);
					if(pkBuild && pkBuild->isFeatureRemove(eFeature) && pkBuild->getFeatureTech(eFeature) == eTech)
					{
						iValue += 30;
						break;
					}
				}
			}
			ImprovementTypes eImprovement = pPlot->getImprovementType();
			CvImprovementEntry* pkImprovement = eImprovement != NO_IMPROVEMENT ? GC.getImprovementInfo(eImprovement) : NULL;
			if(pkImprovement)
			{
				for(int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
				{
					int iChange = pkImprovement->GetTechYieldChanges(eTech, iYield) + (pPlot->isFreshWater() ? pkImprovement->GetTechFreshWaterYieldChanges(eTech, iYield) : pkImprovement->GetTechNoFreshWaterYieldChanges(eTech, iYield));
					iValue += iChange * YieldWeight(iYield) * (pCitizens->IsWorkingPlot(pPlot) ? 2 : 1);
				}
			}
		}
	}
	return iValue;
}

int SpacePartsNeeded(CvPlayer& kPlayer, UnitTypes eUnit)
{
	CvUnitEntry* pkUnit = GC.getUnitInfo(eUnit);
	CvProjectEntry* pkProject = pkUnit ? GC.getProjectInfo((ProjectTypes)pkUnit->GetSpaceshipProject()) : NULL;
	if(pkProject == NULL)
	{
		return 0;
	}
	int iThreshold = 0;
	for(int iV = 0; iV < GC.getNumVictoryInfos(); iV++)
	{
		iThreshold = std::max(iThreshold, pkProject->GetVictoryThreshold(iV));
	}
	int iHave = GET_TEAM(kPlayer.getTeam()).getProjectCount((ProjectTypes)pkUnit->GetSpaceshipProject()) + kPlayer.getUnitClassCountPlusMaking((UnitClassTypes)pkUnit->GetUnitClassType());
	return std::max(0, iThreshold - iHave);
}

void AddTechWithPrereqs(TechTypes eTech, std::vector<bool>& abTechs)
{
	if(eTech == NO_TECH || abTechs[eTech])
	{
		return;
	}
	abTechs[eTech] = true;
	CvTechEntry* pkTech = GC.getTechInfo(eTech);
	for(int iJ = 0; iJ < GC.getNUM_AND_TECH_PREREQS(); iJ++)
	{
		AddTechWithPrereqs((TechTypes)pkTech->GetPrereqAndTechs(iJ), abTechs);
	}
	for(int iJ = 0; iJ < GC.getNUM_OR_TECH_PREREQS(); iJ++)
	{
		AddTechWithPrereqs((TechTypes)pkTech->GetPrereqOrTechs(iJ), abTechs);
	}
}

bool IsSpaceTech(TechTypes eTech)
{
	static std::vector<bool> s_abTechs;
	if(s_abTechs.empty())
	{
		s_abTechs.resize(GC.getNumTechInfos(), false);
		for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
		{
			CvUnitEntry* pkUnit = GC.getUnitInfo((UnitTypes)iI);
			if(pkUnit && pkUnit->GetSpaceshipProject() != NO_PROJECT)
			{
				AddTechWithPrereqs((TechTypes)pkUnit->GetPrereqAndTech(), s_abTechs);
			}
		}
		for(int iI = 0; iI < GC.getNumProjectInfos(); iI++)
		{
			CvProjectEntry* pkProject = GC.getProjectInfo((ProjectTypes)iI);
			if(pkProject && pkProject->GetVictoryPrereq() != NO_VICTORY && !pkProject->IsSpaceship())
			{
				AddTechWithPrereqs((TechTypes)pkProject->GetTechPrereq(), s_abTechs);
			}
		}
		for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
		{
			CvBuildingEntry* pkBuilding = GC.getBuildingInfo((BuildingTypes)iI);
			if(pkBuilding == NULL)
			{
				continue;
			}
			for(int iU = 0; iU < GC.getNumUnitInfos(); iU++)
			{
				CvUnitEntry* pkUnit = GC.getUnitInfo((UnitTypes)iU);
				if(pkUnit == NULL || pkUnit->GetSpaceshipProject() == NO_PROJECT)
				{
					continue;
				}
				for(int iR = 0; iR < GC.getNumResourceInfos(); iR++)
				{
					if(pkUnit->GetResourceQuantityRequirement(iR) > 0 && pkBuilding->GetResourceQuantity(iR) > 0)
					{
						AddTechWithPrereqs((TechTypes)pkBuilding->GetPrereqAndTech(), s_abTechs);
					}
				}
			}
		}
	}
	return eTech >= 0 && eTech < (int)s_abTechs.size() && s_abTechs[eTech];
}

long long SpaceResearchLeft(CvPlayer& kPlayer)
{
	CvTeamTechs* pTeamTechs = GET_TEAM(kPlayer.getTeam()).GetTeamTechs();
	long long iLeft = 0;
	for(int iI = 0; iI < GC.getNumTechInfos(); iI++)
	{
		TechTypes eTech = (TechTypes)iI;
		if(IsSpaceTech(eTech) && !pTeamTechs->HasTech(eTech))
		{
			iLeft += std::max(0, kPlayer.GetPlayerTechs()->GetResearchCost(eTech) - pTeamTechs->GetResearchProgress(eTech));
		}
	}
	return iLeft;
}

TechTypes NextPartTech(CvPlayer& kPlayer)
{
	CvTeamTechs* pTeamTechs = GET_TEAM(kPlayer.getTeam()).GetTeamTechs();
	std::vector<TechTypes> aeTargets;
	for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		CvUnitEntry* pkUnit = GC.getUnitInfo((UnitTypes)iI);
		if(pkUnit && pkUnit->GetSpaceshipProject() != NO_PROJECT && pkUnit->GetPrereqAndTech() != NO_TECH)
		{
			aeTargets.push_back((TechTypes)pkUnit->GetPrereqAndTech());
		}
	}
	for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		CvBuildingEntry* pkBuilding = GC.getBuildingInfo((BuildingTypes)iI);
		if(pkBuilding && pkBuilding->GetSpaceProductionModifier() > 0 && pkBuilding->GetPrereqAndTech() != NO_TECH)
		{
			aeTargets.push_back((TechTypes)pkBuilding->GetPrereqAndTech());
		}
	}
	TechTypes eBest = NO_TECH;
	long long iBestLeft = 0;
	for(size_t iT = 0; iT < aeTargets.size(); iT++)
	{
		if(pTeamTechs->HasTech(aeTargets[iT]))
		{
			continue;
		}
		std::vector<bool> abPath(GC.getNumTechInfos(), false);
		AddTechWithPrereqs(aeTargets[iT], abPath);
		long long iLeft = 0;
		for(int iI = 0; iI < GC.getNumTechInfos(); iI++)
		{
			if(abPath[iI] && !pTeamTechs->HasTech((TechTypes)iI))
			{
				iLeft += std::max(0, kPlayer.GetPlayerTechs()->GetResearchCost((TechTypes)iI) - pTeamTechs->GetResearchProgress((TechTypes)iI));
			}
		}
		if(eBest == NO_TECH || iLeft < iBestLeft)
		{
			eBest = aeTargets[iT];
			iBestLeft = iLeft;
		}
	}
	return eBest;
}

int EraIndex(const char* szEra)
{
	return GC.getInfoTypeForString(szEra, true);
}

int ListRank(const char* szType, const char* const* aszList, int iSize);

int TechScore(CvPlayer& kPlayer, TechTypes eTech)
{
	int iValue = TechValue(kPlayer, eTech) * 2;
	if(HumanizedWar::IsActive(kPlayer))
	{
		iValue += HumanizedWar::TechWarValue(kPlayer, eTech);
	}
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
	int iScore = (int)((long long)(iValue + 50) * 10000 / iCost);
	if(IsSpaceTech(eTech) && kPlayer.GetCurrentEra() >= EraIndex("ERA_INDUSTRIAL"))
	{
		iScore = iScore * 3 / 2;
	}
	const char* aszPreferred[] = {"TECH_CIVIL_SERVICE", "TECH_METAL_CASTING", "TECH_PHYSICS", "TECH_PRINTING_PRESS", "TECH_EDUCATION", "TECH_SCIENTIFIC_THEORY", "TECH_ECONOMICS", "TECH_INDUSTRIALIZATION"};
	if(ListRank(GC.getTechInfo(eTech)->GetType(), aszPreferred, sizeof(aszPreferred) / sizeof(aszPreferred[0])) >= 0)
	{
		iScore = iScore * 3 / 2;
	}
	return iScore;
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
	"POLICY_OLIGARCHY",
	"POLICY_FINE_ARTS",
	"POLICY_ARTISTIC_GENIUS",
	"POLICY_CULTURAL_CENTERS",
	"POLICY_FLOURISHING_OF_ARTS"
};

const char* const IDEOLOGY = "POLICY_BRANCH_FREEDOM";

const char* const TENET_ORDER[] =
{
	"POLICY_PARTY_LEADERSHIP",
	"POLICY_HERO_OF_THE_PEOPLE",
	"POLICY_SKYSCRAPERS",
	"POLICY_IRON_CURTAIN",
	"POLICY_WORKERS_FACULTIES",
	"POLICY_FIVE_YEAR_PLAN",
	"POLICY_SPACEFLIGHT_PIONEERS",
	"POLICY_ACADEMY_SCIENCES",
	"POLICY_YOUNG_PIONEERS",
	"POLICY_UNIVERSAL_HEALTHCARE_O",
	"POLICY_SOCIALIST_REALISM",
	"POLICY_OPEN_SOCIETY",
	"POLICY_CIVIL_SOCIETY",
	"POLICY_ECONOMIC_UNION",
	"POLICY_URBANIZATION",
	"POLICY_UNIVERSAL_SUFFRAGE",
	"POLICY_NEW_DEAL",
	"POLICY_SPACE_PROCUREMENTS",
	"POLICY_UNIVERSAL_HEALTHCARE_F",
	"POLICY_CAPITALISM"
};

const char* const WONDER_LIST[] =
{
	"BUILDING_TEMPLE_ARTEMIS",
	"BUILDING_HANGING_GARDEN",
	"BUILDING_PETRA",
	"BUILDING_COLOSSUS",
	"BUILDING_MAUSOLEUM_HALICARNASSUS",
	"BUILDING_GREAT_LIBRARY",
	"BUILDING_CHICHEN_ITZA",
	"BUILDING_PORCELAIN_TOWER",
	"BUILDING_HUBBLE",
	"BUILDING_KREMLIN"
};

const char* const BRANCH_ORDER[] =
{
	"POLICY_BRANCH_TRADITION",
	"POLICY_BRANCH_RATIONALISM",
	"POLICY_BRANCH_AESTHETICS",
	"POLICY_BRANCH_COMMERCE",
	"POLICY_BRANCH_PATRONAGE",
	"POLICY_BRANCH_LIBERTY",
	"POLICY_BRANCH_EXPLORATION",
	"POLICY_BRANCH_PIETY",
	"POLICY_BRANCH_HONOR"
};

int BranchRank(const char* szType)
{
	const int iRank = ListRank(szType, BRANCH_ORDER, sizeof(BRANCH_ORDER) / sizeof(BRANCH_ORDER[0]));
	return iRank >= 0 ? iRank : 100;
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

bool BarbarianReaches(const CvPlayer& kPlayer, const CvPlot* pPlot)
{
	if(pPlot->isCity() || pPlot->getNumDefenders(kPlayer.GetID()) > 0)
		return false;
	const int iRange = 4;
	for(int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for(int iDY = -iRange; iDY <= iRange; iDY++)
		{
			const CvPlot* pLoop = plotXYWithRangeCheck(pPlot->getX(), pPlot->getY(), iDX, iDY, iRange);
			if(pLoop == NULL || !pLoop->isVisible(kPlayer.getTeam()))
				continue;
			for(int iUnit = 0; iUnit < pLoop->getNumUnits(); iUnit++)
			{
				const CvUnit* pEnemy = pLoop->getUnitByIndex(iUnit);
				if(pEnemy == NULL || !pEnemy->isBarbarian() || !pEnemy->IsCombatUnit() || pEnemy->getDomainType() != DOMAIN_LAND || pEnemy->getArea() != pPlot->getArea() || pEnemy->isInvisible(kPlayer.getTeam(), false))
					continue;
				if(plotDistance(pLoop->getX(), pLoop->getY(), pPlot->getX(), pPlot->getY()) <= pEnemy->baseMoves())
					return true;
			}
		}
	}
	return false;
}

bool SettlerUnsafe(CvPlayer& kPlayer, CvPlot* pPlot)
{
	const bool bHostile = GET_TEAM(kPlayer.getTeam()).getAtWarCount(false) > 0 || !GC.getGame().isOption(GAMEOPTION_NO_BARBARIANS);
	return !pPlot->isCity() && pPlot->getNumDefenders(kPlayer.GetID()) == 0 && ((bHostile && kPlayer.GetPlotDanger(*pPlot) > 0) || EnemyNear(kPlayer, pPlot, 1));
}

CvPlot* SafeStep(CvPlayer& kPlayer, CvUnit* pUnit, const CvPlot* pTarget)
{
	CvPlot* pBest = NULL;
	int iBest = MAX_INT;
	const int iRange = std::max(1, pUnit->baseMoves());
	for(int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for(int iDY = -iRange; iDY <= iRange; iDY++)
		{
			CvPlot* pLoop = plotXYWithRangeCheck(pUnit->getX(), pUnit->getY(), iDX, iDY, iRange);
			if(pLoop == NULL || pLoop->isWater() || pLoop->getArea() != pUnit->getArea())
				continue;
			const int iDistance = plotDistance(pLoop->getX(), pLoop->getY(), pTarget->getX(), pTarget->getY());
			if(iDistance >= iBest || BarbarianReaches(kPlayer, pLoop) || SettlerUnsafe(kPlayer, pLoop))
				continue;
			if(pLoop != pUnit->plot() && (!pUnit->canMoveInto(*pLoop) || !pUnit->GeneratePath(pLoop) || pUnit->GetPathEndTurnPlot() != pLoop))
				continue;
			iBest = iDistance;
			pBest = pLoop;
		}
	}
	return pBest;
}

bool PathSafe(CvPlayer& kPlayer, const CvUnit* pUnit)
{
	const CvPathNodeArray& kPath = pUnit->GetPathNodeArray();
	for(uint i = 0; i + 1 < kPath.size(); i++)
	{
		if(i > 0 && kPath[i].m_iData2 == kPath[i - 1].m_iData2)
			continue;
		CvPlot* pPlot = GC.getMap().plotCheckInvalid(kPath[i].m_iX, kPath[i].m_iY);
		if(pPlot && (BarbarianReaches(kPlayer, pPlot) || SettlerUnsafe(kPlayer, pPlot)))
			return false;
	}
	return true;
}

CvPlot* SafeSettleSite(CvPlayer& kPlayer, CvUnit* pUnit, int& iScore)
{
	CvPlot* pSafe = BestSettleSite(kPlayer, pUnit, pUnit->plot(), iScore, true, false, true);
	return pSafe && iScore >= SETTLE_MIN_SITE ? pSafe : NULL;
}
}

bool HumanizedEconomy::IsSlotOption(const char* szOption, PlayerTypes ePlayer)
{
	if(ePlayer < 0 || ePlayer >= 32)
		return false;
	int iMask = 0;
	if(CvPreGame::GetGameOption((GameOptionTypes)FString::Hash(szOption), iMask))
		return ((iMask >> ePlayer) & 1) != 0;
	int iExplicit = 0;
	if(CvPreGame::GetGameOption((GameOptionTypes)FString::Hash("GAMEOPTION_HUMANIZED_EXPLICIT"), iExplicit))
		return false;
	static const char* const aszDefaultOn[] =
	{
		"GAMEOPTION_HUMANIZED_NO_TRADE", "GAMEOPTION_HUMANIZED_RING_RISK", "GAMEOPTION_HUMANIZED_RING_TARGETS", "GAMEOPTION_HUMANIZED_HOLD_WALL",
		"GAMEOPTION_HUMANIZED_PILLAGE", "GAMEOPTION_HUMANIZED_CHAIN", "GAMEOPTION_HUMANIZED_FOG_PATH", "GAMEOPTION_HUMANIZED_LAND_STEP",
		"GAMEOPTION_HUMANIZED_NO_ABORT_AT_WALL", "GAMEOPTION_HUMANIZED_FIRE_POSITIONS", "GAMEOPTION_HUMANIZED_AVOID_CS", "GAMEOPTION_HUMANIZED_ROTATE_WOUNDED",
		"GAMEOPTION_HUMANIZED_RAM_WAVE", "GAMEOPTION_HUMANIZED_RANGED_REACH", "GAMEOPTION_HUMANIZED_RAZE_WON", "GAMEOPTION_HUMANIZED_ROOM_SAFE",
		"GAMEOPTION_HUMANIZED_HOLD_WALL_SHOOT", "GAMEOPTION_HUMANIZED_DEFENDER_FIRST", "GAMEOPTION_HUMANIZED_CAPTURE_CIVILIANS", "GAMEOPTION_HUMANIZED_OPTICS",
		"GAMEOPTION_HUMANIZED_CITY_TARGETS", "GAMEOPTION_HUMANIZED_MASS_ATTACK", "GAMEOPTION_HUMANIZED_FOG_SHOT", "GAMEOPTION_HUMANIZED_HEAL_FIRST",
		"GAMEOPTION_HUMANIZED_RESERVE_WALL", "GAMEOPTION_HUMANIZED_HEAL_CAPTURER", "GAMEOPTION_HUMANIZED_ROTATE", "GAMEOPTION_HUMANIZED_STEP_ASIDE",
		"GAMEOPTION_HUMANIZED_FORMATION", "GAMEOPTION_HUMANIZED_SAME_READY", "GAMEOPTION_HUMANIZED_REGROUP_SOON", "GAMEOPTION_HUMANIZED_CAPTURE_STEP",
		"GAMEOPTION_HUMANIZED_GIFT_FRIEND", "GAMEOPTION_HUMANIZED_MIXED_ARMY", "GAMEOPTION_HUMANIZED_FOCUS_THREAT", "GAMEOPTION_HUMANIZED_AVOID_HOSTILE_CS",
		"GAMEOPTION_HUMANIZED_CS_BLOCKER", "GAMEOPTION_HUMANIZED_CS_LUX_PILLAGE", "GAMEOPTION_HUMANIZED_SAFE_PILLAGE", "GAMEOPTION_HUMANIZED_SCOUT_SAFE",
		"GAMEOPTION_HUMANIZED_SIEGE_ACCESS", "GAMEOPTION_HUMANIZED_ALL_CITY_STRIKES", "GAMEOPTION_HUMANIZED_EXIT_BUDGET", "GAMEOPTION_HUMANIZED_CS_PROTECT", "GAMEOPTION_HUMANIZED_GARRISON_SORTIE",
		"GAMEOPTION_HUMANIZED_HIDDEN_GARRISON", "GAMEOPTION_HUMANIZED_WOUNDED_HEAL", "GAMEOPTION_HUMANIZED_ASSAULT_TIMING", "GAMEOPTION_HUMANIZED_TARGET_MEMORY"
	};
	for(size_t i = 0; i < sizeof(aszDefaultOn) / sizeof(aszDefaultOn[0]); i++)
	{
		if(strcmp(szOption, aszDefaultOn[i]) == 0)
			return true;
	}
	return false;
}

bool HumanizedEconomy::HasSettleSite(CvPlayer& kPlayer)
{
	CvCity* pCapital = kPlayer.getCapitalCity();
	if(pCapital == NULL || !ExpansionAllowed(kPlayer, kPlayer.GetNumUnitsWithUnitAI(UNITAI_SETTLE, true)))
	{
		return false;
	}
	int iScore = 0;
	return BestSettleSite(kPlayer, NULL, pCapital->plot(), iScore) != NULL && iScore >= SETTLE_MIN_SITE;
}

bool HumanizedEconomy::InSpaceRace(CvPlayer& kPlayer)
{
	CvCity* pCapital = kPlayer.getCapitalCity();
	if(pCapital == NULL)
	{
		return false;
	}
	for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		const UnitTypes eUnit = (UnitTypes)iI;
		CvUnitEntry* pkUnit = GC.getUnitInfo(eUnit);
		if(pkUnit && pkUnit->GetSpaceshipProject() != NO_PROJECT && SpacePartsNeeded(kPlayer, eUnit) > 0 && pCapital->canTrain(eUnit, false, true))
		{
			return true;
		}
	}
	return false;
}

bool HumanizedEconomy::IsActive(const CvPlayer& kPlayer)
{
	return !kPlayer.isHuman() && !kPlayer.isMinorCiv() && !kPlayer.isBarbarian() && !IsSlotOption("GAMEOPTION_HUMANIZED_STOCK_AI", kPlayer.GetID());
}

void HumanizedEconomy::ChooseProduction(CvCity* pCity)
{
	CvPlayer& kPlayer = GET_PLAYER(pCity->getOwner());
	Choice kBest;
	kBest.m_kBuildable.m_iTurnsToConstruct = 0;
	kBest.m_kBuildable.m_iIndex = -1;
	kBest.m_iScore = 0;
	kBest.m_eUnitAI = NO_UNITAI;

	bool bEnemyNear = EnemyNear(kPlayer, pCity->plot(), 4);
	const bool bEmergency = bEnemyNear && HumanizedWar::LandDefenders(pCity->plot(), kPlayer.GetID()) == 0;
	const UnitTypes ePlanUnit = HumanizedPlan::IsActive(kPlayer) && !bEmergency && !kPlayer.IsEmpireUnhappy() ? HumanizedPlan::CityOrder(kPlayer, pCity) : NO_UNIT;
	if(pCity->isProduction() && !pCity->isProductionProcess() && !bEmergency && ePlanUnit == NO_UNIT)
	{
		return;
	}
	if(ePlanUnit != NO_UNIT)
	{
		const CvUnitEntry* pkPlanUnit = GC.getUnitInfo(ePlanUnit);
		Consider(kBest, CITY_BUILDABLE_UNIT, ePlanUnit, MAX_INT, pkPlanUnit->GetDomainType() == DOMAIN_SEA ? (pkPlanUnit->GetRangedCombat() > 0 ? UNITAI_ASSAULT_SEA : UNITAI_ATTACK_SEA) : NO_UNITAI);
	}
	if(pCity->isCapital() && (GC.getGame().getElapsedGameTurns() < 10 || HumanizedWar::NeedsLandScout(kPlayer)) && LandScouts(kPlayer) == 0)
	{
		Consider(kBest, CITY_BUILDABLE_UNIT, UnitWithAI(pCity, UNITAI_EXPLORE, DOMAIN_LAND), SCORE_DEFENSE);
	}
	if(bEnemyNear && HumanizedWar::LandDefenders(pCity->plot(), kPlayer.GetID()) == 0)
	{
		UnitTypes eDefender = HumanizedWar::IsActive(kPlayer) ? HumanizedWar::BestUnitForRole(pCity, ARMY_ROLE_RANGED) : NO_UNIT;
		Consider(kBest, CITY_BUILDABLE_UNIT, eDefender != NO_UNIT ? eDefender : BestCombatUnit(pCity), SCORE_DEFENSE + (IsSlotOption("GAMEOPTION_HUMANIZED_DEFENDER_FIRST", pCity->getOwner()) ? 1 : 0));
	}

	if(SettlerWanted(kPlayer, pCity))
	{
		Consider(kBest, CITY_BUILDABLE_UNIT, UnitWithAI(pCity, UNITAI_SETTLE), SCORE_SETTLER);
	}

	int iWorkers = kPlayer.GetNumUnitsWithUnitAI(UNITAI_WORKER, true, false);
	bool bWorkerCity = pCity->isCapital() || pCity->getPopulation() >= 4;
	if(bWorkerCity && iWorkers < kPlayer.getNumCities())
	{
		Consider(kBest, CITY_BUILDABLE_UNIT, UnitWithAI(pCity, UNITAI_WORKER), SCORE_WORKER);
	}
	else if(bWorkerCity && iWorkers < kPlayer.getNumCities() + 1 && UnimprovedWorkedPlots(kPlayer) > kPlayer.getNumCities())
	{
		Consider(kBest, CITY_BUILDABLE_UNIT, UnitWithAI(pCity, UNITAI_WORKER), SCORE_WORKER_EXTRA);
	}

	bool bSeaLuxury = false;
	if(BoatsMissing(kPlayer, pCity, bSeaLuxury) > 0 && !CityMakesBoat(pCity))
	{
		Consider(kBest, CITY_BUILDABLE_UNIT, UnitWithAI(pCity, UNITAI_WORKER_SEA), bSeaLuxury ? SCORE_WORKER : SCORE_WORK_BOAT);
	}

	const int iFreeRoutes = (int)kPlayer.GetTrade()->GetNumTradeRoutesPossible() - kPlayer.GetTrade()->GetNumTradeRoutesUsed(true);
	if(iFreeRoutes > 0)
	{
		UnitTypes eTrade = SeaRouteCity(kPlayer, pCity) ? UnitWithAI(pCity, UNITAI_TRADE_UNIT, DOMAIN_SEA) : NO_UNIT;
		if(eTrade == NO_UNIT && (iFreeRoutes > 1 || !SeaRouteCity(kPlayer, NULL)))
		{
			eTrade = UnitWithAI(pCity, UNITAI_TRADE_UNIT, DOMAIN_LAND);
		}
		Consider(kBest, CITY_BUILDABLE_UNIT, eTrade, SCORE_TRADE);
	}

	if(HumanizedWar::IsActive(kPlayer))
	{
		const HumanizedArmyPlan kPlan = HumanizedWar::GetArmyPlan(kPlayer);
		const int iArmyTarget = bEnemyNear ? std::max(kPlan.iTarget, kPlayer.getNumCities() + 2) : kPlan.iTarget;
		if(CombatUnitCount(kPlayer, true) + CombatUnitsInProduction(kPlayer, true) < iArmyTarget && (bEnemyNear || kPlan.iUpkeepPercent < kPlan.iUpkeepCap))
		{
			UnitTypes eUnit = HumanizedWar::BestUnitForRole(pCity, kPlan.eRole);
			Consider(kBest, CITY_BUILDABLE_UNIT, eUnit != NO_UNIT ? eUnit : BestCombatUnit(pCity), bEnemyNear ? SCORE_ARMY * 3 : (kPlan.iThreat > kPlan.iPower ? SCORE_ARMY * 2 : SCORE_ARMY));
		}
		const UnitTypes eShip = kPlan.iUpkeepPercent < kPlan.iUpkeepCap ? HumanizedWar::ShipToBuild(kPlayer, pCity, kPlan) : NO_UNIT;
		if(eShip != NO_UNIT)
		{
			Consider(kBest, CITY_BUILDABLE_UNIT, eShip, SCORE_ARMY, GC.getUnitInfo(eShip)->GetRangedCombat() > 0 ? UNITAI_ASSAULT_SEA : UNITAI_ATTACK_SEA);
		}
		Consider(kBest, CITY_BUILDABLE_UNIT, HumanizedWar::SeaScoutToBuild(kPlayer, pCity), SCORE_ARMY * 2, UNITAI_EXPLORE_SEA);
	}
	else
	{
		const int iArmyTarget = bEnemyNear ? kPlayer.getNumCities() + 2 : (GET_TEAM(kPlayer.getTeam()).getAtWarCount(true) > 0 ? kPlayer.getNumCities() + 1 : PeaceArmyTarget(kPlayer));
		if(CombatUnitCount(kPlayer, false) + CombatUnitsInProduction(kPlayer, false) < iArmyTarget)
		{
			Consider(kBest, CITY_BUILDABLE_UNIT, BestCombatUnit(pCity), bEnemyNear ? SCORE_ARMY * 3 : SCORE_ARMY);
		}
	}

	for(int iI = 0; iI < GC.getNumProjectInfos(); iI++)
	{
		ProjectTypes eProject = (ProjectTypes)iI;
		CvProjectEntry* pkProject = GC.getProjectInfo(eProject);
		if(pkProject == NULL || pkProject->IsAllowsNukes() || pkProject->IsSpaceship() || pkProject->GetVictoryPrereq() == NO_VICTORY || !pCity->canCreate(eProject))
		{
			continue;
		}
		if(GET_TEAM(kPlayer.getTeam()).getProjectMaking(eProject) > 0)
		{
			continue;
		}
		Consider(kBest, CITY_BUILDABLE_PROJECT, iI, SCORE_SPACE * 20 / std::max(1, pCity->getProductionTurnsLeft(eProject, 0)));
	}
	for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		UnitTypes eUnit = (UnitTypes)iI;
		CvUnitEntry* pkUnit = GC.getUnitInfo(eUnit);
		if(pkUnit == NULL || pkUnit->GetSpaceshipProject() == NO_PROJECT || SpacePartsNeeded(kPlayer, eUnit) <= 0)
		{
			continue;
		}
		if(!pCity->canTrain(eUnit))
		{
			if(pCity->isCapital() && pCity->canTrain(eUnit, false, true))
			{
				for(int iR = 0; iR < GC.getNumResourceInfos(); iR++)
				{
					if(pkUnit->GetResourceQuantityRequirement(iR) > 0)
					{
						Log(kPlayer, "space blocked", pkUnit->GetType(), CvString::format("%s %d/%d", GC.getResourceInfo((ResourceTypes)iR)->GetType(), kPlayer.getNumResourceTotal((ResourceTypes)iR, true), kPlayer.getNumResourceAvailable((ResourceTypes)iR, true)).c_str(), 0);
						for(int iP = 0; iP < GC.getMap().numPlots(); iP++)
						{
							CvPlot* pPlot = GC.getMap().plotByIndexUnchecked(iP);
							if(pPlot->getResourceType(kPlayer.getTeam()) == (ResourceTypes)iR)
							{
								Log(kPlayer, "space plot", CvString::format("%d:%d", pPlot->getX(), pPlot->getY()).c_str(), CvString::format("owner %d imp %d worked %d", (int)pPlot->getOwner(), (int)pPlot->getImprovementType(), pPlot->isBeingWorked() ? 1 : 0).c_str(), pPlot->getNumResource());
							}
						}
					}
				}
			}
			continue;
		}
		Consider(kBest, CITY_BUILDABLE_UNIT, iI, SCORE_SPACE * 20 / std::max(1, pCity->getProductionTurnsLeft(eUnit, 0)));
	}

	const bool bWonderTime = pCity->isCapital() && (GC.getGame().getElapsedGameTurns() >= 60 || (kPlayer.getNumCities() >= 3 && !SettlerWanted(kPlayer, NULL)));
	for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		BuildingTypes eBuilding = (BuildingTypes)iI;
		CvBuildingEntry* pkBuilding = GC.getBuildingInfo(eBuilding);
		if(pkBuilding == NULL || !pCity->canConstruct(eBuilding, eBuilding == pCity->getProductionBuilding()))
		{
			continue;
		}
		CvBuildingClassInfo* pkClass = GC.getBuildingClassInfo((BuildingClassTypes)pkBuilding->GetBuildingClassType());
		int iTurns = std::max(1, pCity->getProductionTurnsLeft(eBuilding, 0));
		bool bWonder = pkClass && isWorldWonderClass(*pkClass);
		if(pkClass && pkClass->getMaxPlayerInstances() == 1 && !pCity->isCapital())
		{
			continue;
		}
		bool bListed = bWonder && pCity->isCapital() && (ListRank(pkBuilding->GetType(), WONDER_LIST, sizeof(WONDER_LIST) / sizeof(WONDER_LIST[0])) >= 0 || QuestRank(kPlayer, MINOR_CIV_QUEST_CONSTRUCT_WONDER, iI, iTurns) >= 2);
		if(bWonder && (!bWonderTime || !(bListed || IsGrowthWonder(pkBuilding)) || iTurns > 30))
		{
			continue;
		}
		int iValue = BuildingValue(pCity, pkBuilding);
		if(!bWonder)
		{
			iValue += UnlockValue(pCity, pkBuilding);
		}
		if(HumanizedWar::IsActive(kPlayer))
		{
			iValue += HumanizedWar::BuildingWarValue(pCity, pkBuilding);
		}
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
			if(pkBuilding == NULL || !pCity->canConstruct(eBuilding, eBuilding == pCity->getProductionBuilding()))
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
		const bool bResearchDone = SpaceResearchLeft(kPlayer) == 0;
		for(int iI = 0; iI < GC.getNumProcessInfos(); iI++)
		{
			if(pCity->canMaintain((ProcessTypes)iI))
			{
				CvProcessInfo* pkProcess = GC.getProcessInfo((ProcessTypes)iI);
				Consider(kBest, CITY_BUILDABLE_PROCESS, iI, pkProcess && strcmp(pkProcess->GetType(), bResearchDone ? "PROCESS_WEALTH" : "PROCESS_RESEARCH") == 0 ? 2 : 1);
			}
		}
	}
	if(kBest.m_kBuildable.m_iIndex < 0)
	{
		return;
	}

	pCity->GetCityStrategyAI()->LogCityProduction(kBest.m_kBuildable, false);
	Log(kPlayer, "production", BuildableName(kBest.m_kBuildable), CityState(pCity).c_str(), kBest.m_iScore);
	switch(kBest.m_kBuildable.m_eBuildableType)
	{
	case CITY_BUILDABLE_UNIT:
	{
		CvUnitEntry* pkUnitInfo = GC.getUnitInfo((UnitTypes)kBest.m_kBuildable.m_iIndex);
		if(pkUnitInfo)
		{
			pCity->pushOrder(ORDER_TRAIN, kBest.m_kBuildable.m_iIndex, kBest.m_eUnitAI != NO_UNITAI ? kBest.m_eUnitAI : pkUnitInfo->GetDefaultUnitAIType(), false, true, false, false);
		}
		break;
	}
	case CITY_BUILDABLE_BUILDING:
		pCity->pushOrder(ORDER_CONSTRUCT, kBest.m_kBuildable.m_iIndex, -1, false, true, false, false);
		break;
	case CITY_BUILDABLE_PROCESS:
		pCity->pushOrder(ORDER_MAINTAIN, kBest.m_kBuildable.m_iIndex, -1, false, true, false, false);
		break;
	case CITY_BUILDABLE_PROJECT:
		pCity->pushOrder(ORDER_CREATE, kBest.m_kBuildable.m_iIndex, -1, false, true, false, false);
		break;
	default:
		break;
	}
}

long long HumanizedEconomy::ResearchLeft(CvPlayer& kPlayer, TechTypes eTech)
{
	CvTeamTechs* pTeamTechs = GET_TEAM(kPlayer.getTeam()).GetTeamTechs();
	std::vector<bool> abPath(GC.getNumTechInfos(), false);
	AddTechWithPrereqs(eTech, abPath);
	long long iLeft = 0;
	for(int iI = 0; iI < GC.getNumTechInfos(); iI++)
	{
		if(abPath[iI] && !pTeamTechs->HasTech((TechTypes)iI))
		{
			iLeft += std::max(0, kPlayer.GetPlayerTechs()->GetResearchCost((TechTypes)iI) - pTeamTechs->GetResearchProgress((TechTypes)iI));
		}
	}
	return iLeft;
}

TechTypes HumanizedEconomy::ChooseResearch(CvPlayer& kPlayer, bool bFreeTech)
{
	TechTypes eBest = NO_TECH;
	int iBest = -1;
	if(kPlayer.GetCurrentEra() >= EraIndex("ERA_MODERN"))
	{
		const TechTypes ePlastic = (TechTypes)GC.getInfoTypeForString("TECH_PLASTIC", true);
		const bool bPlastic = ePlastic != NO_TECH && (bFreeTech ? kPlayer.GetPlayerTechs()->CanResearchForFree(ePlastic) : kPlayer.GetPlayerTechs()->CanResearch(ePlastic));
		const TechTypes eTarget = !bPlastic && SpaceResearchLeft(kPlayer) <= (long long)std::max(1, kPlayer.GetScience()) * 40 ? NextPartTech(kPlayer) : NO_TECH;
		std::vector<bool> abPath(GC.getNumTechInfos(), false);
		if(eTarget != NO_TECH)
		{
			AddTechWithPrereqs(eTarget, abPath);
		}
		int iCheapest = MAX_INT;
		for(int iI = 0; iI < GC.getNumTechInfos(); iI++)
		{
			TechTypes eTech = (TechTypes)iI;
			if(!IsSpaceTech(eTech) || !(bFreeTech ? kPlayer.GetPlayerTechs()->CanResearchForFree(eTech) : kPlayer.GetPlayerTechs()->CanResearch(eTech)))
			{
				continue;
			}
			if(eTarget != NO_TECH && !abPath[iI])
			{
				continue;
			}
			int iCost = kPlayer.GetPlayerTechs()->GetResearchCost(eTech);
			if(iCost < iCheapest)
			{
				iCheapest = iCost;
				eBest = eTech;
			}
		}
		if(eBest != NO_TECH)
		{
			Log(kPlayer, bFreeTech ? "free tech" : "tech", GC.getTechInfo(eBest)->GetType(), eTarget != NO_TECH ? GC.getTechInfo(eTarget)->GetType() : "space", iCheapest);
			return eBest;
		}
	}
	const TechTypes eUnique = HumanizedWar::IsActive(kPlayer) ? HumanizedWar::BeelineTech(kPlayer) : NO_TECH;
	if(eUnique != NO_TECH)
	{
		std::vector<bool> abPath(GC.getNumTechInfos(), false);
		AddTechWithPrereqs(eUnique, abPath);
		int iCheapest = MAX_INT;
		for(int iI = 0; iI < GC.getNumTechInfos(); iI++)
		{
			TechTypes eTech = (TechTypes)iI;
			if(!abPath[iI] || !(bFreeTech ? kPlayer.GetPlayerTechs()->CanResearchForFree(eTech) : kPlayer.GetPlayerTechs()->CanResearch(eTech)))
			{
				continue;
			}
			int iCost = kPlayer.GetPlayerTechs()->GetResearchCost(eTech);
			if(iCost < iCheapest)
			{
				iCheapest = iCost;
				eBest = eTech;
			}
		}
		if(eBest != NO_TECH)
		{
			Log(kPlayer, bFreeTech ? "free tech" : "tech", GC.getTechInfo(eBest)->GetType(), GC.getTechInfo(eUnique)->GetType(), iCheapest);
			return eBest;
		}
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
		int iTenet = ListRank(pkPolicy->GetType(), TENET_ORDER, sizeof(TENET_ORDER) / sizeof(TENET_ORDER[0]));
		int iRank = iListed >= 0 ? iListed - 100 : pkPolicy->GetLevel() * 1000;
		PolicyBranchTypes eBranch = (PolicyBranchTypes)pkPolicy->GetPolicyBranchType();
		if(iTenet >= 0)
		{
			iRank = iTenet - 50;
		}
		else if(eBranch != NO_POLICY_BRANCH_TYPE)
		{
			iRank += BranchRank(GC.getPolicyBranchInfo(eBranch)->GetType()) * 10;
		}
		if(iRank < iBestRank)
		{
			iBestRank = iRank;
			iBestChoice = iNumBranches + iI;
		}
	}
	if(!bMustChooseTenet)
	{
		for(int iI = 0; iI < iNumBranches; iI++)
		{
			PolicyBranchTypes eBranch = (PolicyBranchTypes)iI;
			if(!pPolicies->CanUnlockPolicyBranch(eBranch) || pPolicies->IsPolicyBranchUnlocked(eBranch))
			{
				continue;
			}
			int iRank = BranchRank(GC.getPolicyBranchInfo(eBranch)->GetType()) * 10 + 5;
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
	PolicyBranchTypes eBranch = (PolicyBranchTypes)GC.getInfoTypeForString(IDEOLOGY, true);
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
	bool bAvoid = iExcess < 0;
	if(!bAvoid && iExcess <= 3 && kPlayer.getNumCities() < 3 && !pCity->isCapital())
	{
		bAvoid = SettlerWanted(kPlayer, NULL);
	}
	pCity->GetCityCitizens()->SetForcedAvoidGrowth(bAvoid);
	pCity->GetCityCitizens()->DoReallocateCitizens();
	Log(kPlayer, "city", pCity->getProductionNameKey() ? pCity->getProductionNameKey() : "", CvString::format("%s avoid %d", CityState(pCity).c_str(), bAvoid ? 1 : 0).c_str(), pCity->GetCityCitizens()->GetNumDefaultSpecialists());
}

bool HumanizedEconomy::AddCitizen(CvCity* pCity)
{
	CvCityCitizens* pCitizens = pCity->GetCityCitizens();
	if(pCitizens->GetNumUnassignedCitizens() == 0)
	{
		return false;
	}

	int iFoodWeight = CitizenFoodWeight(pCity);
	CvPlayer& kOwner = GET_PLAYER(pCity->getOwner());
	const bool bGrowToSettler = !pCitizens->IsForcedAvoidGrowth() && !CitySettlerReady(pCity) && SettlerWanted(kOwner, NULL);
	CvPlot* pBest = NULL;
	int iBest = 0;
	int iBestFood = -1;
	for(int iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pPlot = pCitizens->GetCityPlotFromIndex(iI);
		if(pPlot == NULL || pCitizens->IsWorkingPlot(pPlot) || !pCitizens->IsCanWork(pPlot))
		{
			continue;
		}
		int iScore = CitizenPlotScore(pPlot, iFoodWeight);
		const int iFood = pPlot->getYield(YIELD_FOOD);
		if(bGrowToSettler ? (iFood > iBestFood || (iFood == iBestFood && iScore > iBest)) : iScore > iBest)
		{
			iBest = iScore;
			iBestFood = iFood;
			pBest = pPlot;
		}
	}

	BuildingTypes eSlot = NO_BUILDING;
	int iSlotRank = 0;
	for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		BuildingTypes eBuilding = (BuildingTypes)iI;
		if(pCity->GetCityBuildings()->GetNumBuilding(eBuilding) == 0 || !pCitizens->IsCanAddSpecialistToBuilding(eBuilding))
		{
			continue;
		}
		CvSpecialistInfo* pkSpecialist = GC.getSpecialistInfo((SpecialistTypes)GC.getBuildingInfo(eBuilding)->GetSpecialistType());
		const char* szType = pkSpecialist ? pkSpecialist->GetType() : "";
		int iRank = strcmp(szType, "SPECIALIST_SCIENTIST") == 0 ? 4 : strcmp(szType, "SPECIALIST_ARTIST") == 0 ? 4 : strcmp(szType, "SPECIALIST_ENGINEER") == 0 ? 3 : strcmp(szType, "SPECIALIST_MERCHANT") == 0 ? 2 : 1;
		if(iRank > iSlotRank)
		{
			iSlotRank = iRank;
			eSlot = eBuilding;
		}
	}
	int iThreshold = W_FOOD + W_PRODUCTION;
	if(iSlotRank == 4 && pCity->foodDifference() >= 2)
	{
		iThreshold += 200;
	}
	if(pBest && iBest >= iThreshold)
	{
		Log(kOwner, "citizen add", pCity->getNameKey(), PlotYields(pBest).c_str(), iBest);
		pCitizens->SetWorkingPlot(pBest, true);
		return true;
	}
	if(eSlot != NO_BUILDING)
	{
		Log(kOwner, "citizen add", pCity->getNameKey(), CvString::format("specialist %s plot %s", GC.getBuildingInfo(eSlot)->GetType(), pBest ? PlotYields(pBest).c_str() : "-").c_str(), iBest);
		pCitizens->DoAddSpecialistToBuilding(eSlot, false);
		return true;
	}
	if(pBest)
	{
		Log(kOwner, "citizen add", pCity->getNameKey(), PlotYields(pBest).c_str(), iBest);
		pCitizens->SetWorkingPlot(pBest, true);
		return true;
	}
	Log(kOwner, "citizen add", pCity->getNameKey(), "default specialist", 0);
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
		Log(GET_PLAYER(pCity->getOwner()), "citizen remove", pCity->getNameKey(), PlotYields(pWorst).c_str(), iWorst);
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
	if(kPlayer.GetPlotDanger(*pHere) > 0 || EnemyNear(kPlayer, pHere, 1) || BarbarianReaches(kPlayer, pHere))
	{
		CvCity* pSafe = pUnit->getDomainType() == DOMAIN_SEA && pHere->isWater() ? BoatCity(kPlayer, pHere) : NearestCity(kPlayer, pHere);
		Log(kPlayer, "worker flees", pUnit->getUnitInfo().GetType(), CvString::format("%d at %d:%d to %s", pUnit->GetID(), pHere->getX(), pHere->getY(), pSafe ? pSafe->getNameKey() : "-").c_str(), kPlayer.GetPlotDanger(*pHere));
		if(pSafe && pSafe->plot() != pHere)
		{
			MoveToward(pUnit, pSafe->plot(), NO_MISSIONAI);
			return true;
		}
		pUnit->PushMission(CvTypes::getMISSION_SKIP());
		pUnit->finishMoves();
		return true;
	}

	BuildTypes eDoing = pUnit->getBuildType();
	if(eDoing != NO_BUILD && pHere->getBuildProgress(eDoing) > 0 && pUnit->canBuild(pHere, eDoing) && BuildScore(pUnit, pHere, eDoing) > 0)
	{
		Log(kPlayer, "worker continues", GC.getBuildInfo(eDoing)->GetType(), CvString::format("%d at %d:%d progress %d", pUnit->GetID(), pHere->getX(), pHere->getY(), pHere->getBuildProgress(eDoing)).c_str(), 0);
		pUnit->PushMission(CvTypes::getMISSION_BUILD(), eDoing, -1, 0, false, false, MISSIONAI_BUILD, pHere);
		return true;
	}

	CvPlot* pBest = NULL;
	BuildTypes eBestBuild = NO_BUILD;
	int iBest = 0;
	int iLoop = 0;
	std::vector<CvPlot*> apCandidates;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		for(int iI = 0; iI < NUM_CITY_PLOTS; iI++)
		{
			apCandidates.push_back(pLoopCity->GetCityCitizens()->GetCityPlotFromIndex(iI));
		}
	}
	for(int iP = 0; iP < GC.getMap().numPlots(); iP++)
	{
		CvPlot* pPlot = GC.getMap().plotByIndexUnchecked(iP);
		ResourceTypes eOutside = pPlot->getOwner() == kPlayer.GetID() && pPlot->getWorkingCity() == NULL ? pPlot->getResourceType(kPlayer.getTeam()) : NO_RESOURCE;
		if(eOutside != NO_RESOURCE && (SpaceResourceWanted(kPlayer, eOutside) || (IsLuxury(eOutside) && kPlayer.getNumResourceAvailable(eOutside, true) == 0)))
		{
			apCandidates.push_back(pPlot);
		}
	}
	std::vector< std::pair<int, int> > aScored;
	std::vector<BuildTypes> aeBuilds;
	std::vector<bool> abSeen(GC.getMap().numPlots(), false);
	std::vector<bool> abTaken(GC.getMap().numPlots(), false);
	for(CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pLoopUnit->GetMissionAIPlot() && pLoopUnit->GetMissionAIType() == MISSIONAI_BUILD)
		{
			abTaken[pLoopUnit->GetMissionAIPlot()->GetPlotIndex()] = true;
		}
	}
	for(size_t iC = 0; iC < apCandidates.size(); iC++)
	{
		CvPlot* pPlot = apCandidates[iC];
		if(pPlot == NULL || pPlot->getOwner() != kPlayer.GetID() || pPlot->isCity() || abSeen[pPlot->GetPlotIndex()])
		{
			continue;
		}
		abSeen[pPlot->GetPlotIndex()] = true;
		if(pUnit->getDomainType() == DOMAIN_SEA && !(pHere->isWater() ? pPlot->getArea() == pHere->getArea() : pHere->isAdjacentToArea(pPlot->getArea())))
		{
			continue;
		}
		if(pPlot != pUnit->GetMissionAIPlot() && abTaken[pPlot->GetPlotIndex()])
		{
			continue;
		}
		if(kPlayer.GetPlotDanger(*pPlot) > 0 || BarbarianReaches(kPlayer, pPlot))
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
		aScored.push_back(std::make_pair(-iScore, (int)aeBuilds.size()));
		aeBuilds.push_back(eBuild);
		apCandidates[aeBuilds.size() - 1] = pPlot;
	}
	std::stable_sort(aScored.begin(), aScored.end());
	int iTried = 0;
	for(size_t iS = 0; iS < aScored.size() && iTried < 6; iS++)
	{
		CvPlot* pPlot = apCandidates[aScored[iS].second];
		if(pPlot != pHere)
		{
			int iTurns = 0;
			iTried++;
			if(!pUnit->GeneratePath(pPlot, 0, false, &iTurns) || iTurns > (pUnit->getDomainType() == DOMAIN_SEA ? SEA_WORKER_RANGE_TURNS : WORKER_RANGE_TURNS))
			{
				continue;
			}
		}
		iBest = -aScored[iS].first;
		pBest = pPlot;
		eBestBuild = aeBuilds[aScored[iS].second];
		break;
	}

	int iRoadScore = 0;
	BuildTypes eRoadBuild = NO_BUILD;
	CvPlot* pRoad = RoadTarget(kPlayer, pUnit, eRoadBuild, iRoadScore);
	if(pRoad && iRoadScore * 100 / (2 + plotDistance(pHere->getX(), pHere->getY(), pRoad->getX(), pRoad->getY())) > iBest)
	{
		int iTurns = 0;
		if(pRoad == pHere || (pUnit->GeneratePath(pRoad, 0, false, &iTurns) && iTurns <= WORKER_RANGE_TURNS))
		{
			pBest = pRoad;
			eBestBuild = eRoadBuild;
		}
	}

	Log(kPlayer, pBest ? "worker target" : "worker idle", pBest && eBestBuild != NO_BUILD ? GC.getBuildInfo(eBestBuild)->GetType() : "-", CvString::format("%d at %d:%d target %d:%d candidates %d", pUnit->GetID(), pHere->getX(), pHere->getY(), pBest ? pBest->getX() : -1, pBest ? pBest->getY() : -1, (int)aScored.size()).c_str(), iBest);
	if(pBest == NULL)
	{
		if(pUnit->getDomainType() == DOMAIN_SEA && pUnit->canScrap() && !BoatHasWork(kPlayer, pUnit))
		{
			Log(kPlayer, "disband", pUnit->getUnitInfo().GetType(), "no reachable work", 0);
			pUnit->scrap();
			return true;
		}
		CvCity* pCapital = kPlayer.getCapitalCity();
		if(pCapital && pCapital->plot() == pHere && kPlayer.GetNumUnitsWithUnitAI(UNITAI_SPACESHIP_PART) > 0)
		{
			CvCity* pOut = NULL;
			int iOutDistance = MAX_INT;
			for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
			{
				int iDistance = plotDistance(pHere->getX(), pHere->getY(), pLoopCity->getX(), pLoopCity->getY());
				if(pLoopCity != pCapital && iDistance < iOutDistance && CivilianSpaceFree(pLoopCity->plot(), pUnit))
				{
					iOutDistance = iDistance;
					pOut = pLoopCity;
				}
			}
			if(pOut)
			{
				MoveToward(pUnit, pOut->plot(), NO_MISSIONAI);
				return true;
			}
		}
		pUnit->PushMission(CvTypes::getMISSION_SKIP());
		pUnit->finishMoves();
		return true;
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
	CvPlot* pTarget = SafeSettleSite(kPlayer, pUnit, iScore);
	if(pTarget == NULL)
		pTarget = BestSettleSite(kPlayer, pUnit, pUnit->plot(), iScore, true);
	CvPlot* pHere = pUnit->plot();
	if(pTarget != pHere && pUnit->canMove() && pUnit->canFound(pHere))
	{
		const int iHere = SiteValue(kPlayer, pHere);
		if(iHere >= SETTLE_MIN_SITE && (pTarget == NULL || iHere * 100 >= iScore * SETTLE_HERE_PERCENT))
		{
			Log(kPlayer, "found", "here", CvString::format("%d:%d best %d", pHere->getX(), pHere->getY(), iScore).c_str(), iHere);
			pUnit->PushMission(CvTypes::getMISSION_FOUND());
			return true;
		}
	}
	if(pTarget == NULL)
	{
		int iAny = 0;
		CvCity* pWait = NearestCity(kPlayer, pHere);
		if(pWait == NULL || BestSettleSite(kPlayer, pUnit, pHere, iAny, true, true) == NULL)
		{
			Log(kPlayer, "disband", pUnit->getUnitInfo().GetType(), CvString::format("%d:%d", pUnit->getX(), pUnit->getY()).c_str(), 0);
			pUnit->kill(true);
			return true;
		}
		Log(kPlayer, "settler no safe site", pUnit->getUnitInfo().GetType(), CvString::format("%d:%d to %s", pHere->getX(), pHere->getY(), pWait->getNameKey()).c_str(), iAny);
		if(pWait->plot() != pHere)
		{
			MoveToward(pUnit, pWait->plot(), NO_MISSIONAI);
			return true;
		}
		pUnit->PushMission(CvTypes::getMISSION_SKIP());
		pUnit->finishMoves();
		return true;
	}
	CvPlot* pStop = pTarget != pUnit->plot() && pUnit->GeneratePath(pTarget) ? pUnit->GetPathEndTurnPlot() : NULL;
	Log(kPlayer, "settler target", pUnit->getUnitInfo().GetType(), CvString::format("%d at %d:%d target %d:%d stop %d:%d", pUnit->GetID(), pUnit->getX(), pUnit->getY(), pTarget->getX(), pTarget->getY(), pStop ? pStop->getX() : -1, pStop ? pStop->getY() : -1).c_str(), iScore);
	const bool bBarbarian = pStop && BarbarianReaches(kPlayer, pStop);
	if(pStop && (bBarbarian || SettlerUnsafe(kPlayer, pStop)))
	{
		CvPlot* pStep = bBarbarian || BarbarianReaches(kPlayer, pHere) ? SafeStep(kPlayer, pUnit, pTarget) : NULL;
		const bool bHereSafe = pStep != NULL || (!SettlerUnsafe(kPlayer, pHere) && !BarbarianReaches(kPlayer, pHere));
		CvCity* pSafe = bHereSafe ? NULL : NearestCity(kPlayer, pHere);
		Log(kPlayer, "settler waits", pUnit->getUnitInfo().GetType(), CvString::format("%d:%d stop %d:%d", pUnit->getX(), pUnit->getY(), pStop->getX(), pStop->getY()).c_str(), bHereSafe ? 1 : 0);
		if(pStep && pStep != pHere)
		{
			MoveToward(pUnit, pStep, NO_MISSIONAI);
			return true;
		}
		if(pSafe && pSafe->plot() != pHere)
		{
			MoveToward(pUnit, pSafe->plot(), NO_MISSIONAI);
			return true;
		}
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
	std::vector<CvCity*> cities;
	int iLoop = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		cities.push_back(pLoopCity);
	}
	if(cities.size() < 2)
	{
		return false;
	}
	CvCity* pSmallest = NULL;
	for(size_t i = 0; i < cities.size(); i++)
	{
		if(cities[i] != pCapital && (pSmallest == NULL || cities[i]->getPopulation() < pSmallest->getPopulation()))
		{
			pSmallest = cities[i];
		}
	}
	int iFoodRoutes = 0;
	int iProductionRoutes = 0;
	CvGameTrade* pTrade = GC.getGame().GetGameTrade();
	for(uint uiConnection = 0; uiConnection < pTrade->m_aTradeConnections.size(); uiConnection++)
	{
		const TradeConnection& kConnection = pTrade->m_aTradeConnections[uiConnection];
		if(pTrade->IsTradeRouteIndexEmpty(uiConnection) || kConnection.m_eOriginOwner != kPlayer.GetID())
		{
			continue;
		}
		if(kConnection.m_eConnectionType == TRADE_CONNECTION_FOOD)
		{
			iFoodRoutes++;
		}
		else if(kConnection.m_eConnectionType == TRADE_CONNECTION_PRODUCTION)
		{
			iProductionRoutes++;
		}
	}
	const bool bFoodWanted = pSmallest && pSmallest->getPopulation() * 10 < pCapital->getPopulation() * 8 && iFoodRoutes <= iProductionRoutes;
	std::vector<CvCity*> origins;
	origins.push_back(pHome);
	if(pCapital != pHome)
	{
		origins.push_back(pCapital);
	}
	for(size_t i = 0; i < cities.size(); i++)
	{
		if(cities[i] != pHome && cities[i] != pCapital)
		{
			origins.push_back(cities[i]);
		}
	}
	CvCity* pQuestCity = NULL;
	CvCity* pQuestOrigin = NULL;
	int iQuestRank = 2;
	for(int iMinor = MAX_MAJOR_CIVS; iMinor < MAX_CIV_PLAYERS; iMinor++)
	{
		CvPlayer& kMinor = GET_PLAYER((PlayerTypes)iMinor);
		CvCity* pMinorCity = kMinor.getCapitalCity();
		if(pMinorCity == NULL || !MinorUsable(kPlayer, kMinor) || !kMinor.GetMinorCivAI()->IsActiveQuestForPlayer(kPlayer.GetID(), MINOR_CIV_QUEST_TRADE_ROUTE) || pTrade->IsPlayerConnectedToPlayer(kMinor.GetID(), kPlayer.GetID()) || kMinor.GetMinorCivAI()->IsQuestOneShotReward(kPlayer.GetID(), MINOR_CIV_QUEST_TRADE_ROUTE))
		{
			continue;
		}
		const int iRank = MinorRank(kPlayer, kMinor);
		if(iRank <= iQuestRank)
		{
			continue;
		}
		for(size_t o = 0; o < origins.size(); o++)
		{
			if(pUnit->canMakeTradeRouteAt(origins[o]->plot(), pMinorCity->getX(), pMinorCity->getY(), TRADE_CONNECTION_INTERNATIONAL))
			{
				iQuestRank = iRank;
				pQuestCity = pMinorCity;
				pQuestOrigin = origins[o];
				break;
			}
		}
	}
	if(pQuestCity)
	{
		iOriginPlotIndex = pQuestOrigin->plot()->GetPlotIndex();
		iDestPlotIndex = pQuestCity->plot()->GetPlotIndex();
		eConnectionType = TRADE_CONNECTION_INTERNATIONAL;
		Log(kPlayer, "quest route", pQuestOrigin->getName().c_str(), pQuestCity->getName().c_str(), iQuestRank);
		return true;
	}
	for(int iPass = 0; iPass < 2; iPass++)
	{
		const bool bFood = (iPass == 0) == bFoodWanted;
		std::vector<std::pair<int, int> > targets;
		for(size_t i = 0; i < cities.size(); i++)
		{
			CvCity* pTarget = cities[i];
			if(pTarget == pCapital)
			{
				continue;
			}
			if(bFood && pTarget->getPopulation() * 10 >= pCapital->getPopulation() * 8)
			{
				continue;
			}
			targets.push_back(std::make_pair(bFood ? pTarget->getPopulation() : pTarget->getYieldRate(YIELD_PRODUCTION, false), (int)i));
		}
		std::stable_sort(targets.begin(), targets.end());
		const TradeConnectionType eType = bFood ? TRADE_CONNECTION_FOOD : TRADE_CONNECTION_PRODUCTION;
		for(size_t t = 0; t < targets.size(); t++)
		{
			CvCity* pTarget = cities[targets[t].second];
			for(size_t o = 0; o < origins.size(); o++)
			{
				CvCity* pOrigin = origins[o];
				if(pOrigin == pTarget || (bFood && pOrigin->getPopulation() <= pTarget->getPopulation()))
				{
					continue;
				}
				if(!pUnit->canMakeTradeRouteAt(pOrigin->plot(), pTarget->getX(), pTarget->getY(), eType))
				{
					continue;
				}
				iOriginPlotIndex = pOrigin->plot()->GetPlotIndex();
				iDestPlotIndex = pTarget->plot()->GetPlotIndex();
				eConnectionType = eType;
				Log(kPlayer, bFood ? "food route" : "production route", pOrigin->getName().c_str(), pTarget->getName().c_str(), pUnit->getDomainType() == DOMAIN_SEA ? 1 : 0);
				return true;
			}
		}
	}
	return false;
}

PlayerTypes GiftTarget(CvPlayer& kPlayer, CvUnit* pUnit)
{
	const PlayerTypes eMe = kPlayer.GetID();
	PlayerTypes eBest = NO_PLAYER;
	int iBestRank = 0;
	for(int iMinor = MAX_MAJOR_CIVS; iMinor < MAX_CIV_PLAYERS; iMinor++)
	{
		CvPlayer& kMinor = GET_PLAYER((PlayerTypes)iMinor);
		if(!MinorUsable(kPlayer, kMinor) || !pUnit->CanDistanceGift(kMinor.GetID()))
		{
			continue;
		}
		CvMinorCivAI* pMinorAI = kMinor.GetMinorCivAI();
		const int iOther = RivalInfluence(eMe, pMinorAI);
		const int iNow = pMinorAI->GetEffectiveFriendshipWithMajorTimes100(eMe);
		const int iLow = std::max(iNow + GC.getMINOR_UNIT_GIFT_TRAVEL_TURNS() * pMinorAI->GetFriendshipChangePerTurnTimes100(eMe), std::min(iNow, 100 * pMinorAI->GetFriendshipAnchorWithMajor(eMe)));
		const int iHigh = iLow + 100 * pMinorAI->GetFriendshipFromUnitGift(eMe, false, true);
		const int iFriends = 100 * GC.getFRIENDSHIP_THRESHOLD_FRIENDS();
		const int iAlly = 100 * std::max(GC.getFRIENDSHIP_THRESHOLD_ALLIES(), iOther + 1);
		if(!((iLow < iFriends && iHigh >= iFriends) || (AllyAllowed() && iLow < iAlly && iHigh >= iAlly)))
		{
			continue;
		}
		const int iRank = MinorRank(kPlayer, kMinor);
		if(iRank > iBestRank)
		{
			iBestRank = iRank;
			eBest = (PlayerTypes)iMinor;
		}
	}
	return eBest;
}

bool OperationFacts(CvPlayer& kPlayer, HumanizedSiege& kSiege, int& iTurns)
{
	const HumanizedPlanMode eMode = HumanizedPlan::Mode(kPlayer);
	const CvPlot* pTarget = HumanizedPlan::Target(kPlayer);
	CvCity* pCity = pTarget ? pTarget->getPlotCity() : NULL;
	if((eMode != PLAN_MODE_PREPARE && eMode != PLAN_MODE_CAMPAIGN) || pCity == NULL)
	{
		return false;
	}
	if(!HumanizedWar::PrepareSiege(kPlayer, pCity, kSiege) || !kSiege.bFeasible || kSiege.iFallTurns == MAX_INT)
	{
		return false;
	}
	const int iReady = eMode == PLAN_MODE_PREPARE ? std::max(kSiege.iTravel, kPlayer.GetHumanizedPlan().m_iReadyTurn - GC.getGame().getGameTurn()) : kSiege.iTravel;
	iTurns = iReady + kSiege.iFallTurns;
	return true;
}

bool DeficitCovered(CvPlayer& kPlayer)
{
	HumanizedSiege kSiege;
	int iTurns = 0;
	if(!OperationFacts(kPlayer, kSiege, iTurns))
	{
		return false;
	}
	const int iNet = kPlayer.GetTreasury()->CalculateBaseNetGold();
	if(kPlayer.GetTreasury()->GetGold() + iNet * iTurns >= 0)
	{
		return true;
	}
	return iNet > GC.getDEFICIT_UNIT_DISBANDING_THRESHOLD() && kSiege.iFallTurns < kSiege.iHoldTurns;
}

bool TreasuryLasts(CvPlayer& kPlayer)
{
	HumanizedSiege kSiege;
	int iTurns = 0;
	if(!OperationFacts(kPlayer, kSiege, iTurns))
	{
		iTurns = 1;
	}
	return kPlayer.GetTreasury()->GetGold() + kPlayer.GetTreasury()->CalculateBaseNetGold() * std::max(1, iTurns) >= 0;
}

PlayerTypes FriendGiftTarget(CvPlayer& kPlayer, CvUnit* pUnit)
{
	const PlayerTypes eMe = kPlayer.GetID();
	PlayerTypes eBest = NO_PLAYER;
	int iBestRank = 0;
	for(int iMinor = MAX_MAJOR_CIVS; iMinor < MAX_CIV_PLAYERS; iMinor++)
	{
		CvPlayer& kMinor = GET_PLAYER((PlayerTypes)iMinor);
		if(!MinorUsable(kPlayer, kMinor) || !pUnit->CanDistanceGift(kMinor.GetID()))
		{
			continue;
		}
		CvMinorCivAI* pMinorAI = kMinor.GetMinorCivAI();
		if(!pMinorAI->IsFriends(eMe) && !pMinorAI->IsAllies(eMe))
		{
			continue;
		}
		const int iRank = MinorRank(kPlayer, kMinor);
		if(eBest == NO_PLAYER || iRank > iBestRank)
		{
			iBestRank = iRank;
			eBest = (PlayerTypes)iMinor;
		}
	}
	return eBest;
}

void DisbandObsolete(CvPlayer& kPlayer)
{
	CvCity* pCapital = kPlayer.getCapitalCity();
	if(pCapital == NULL || kPlayer.GetTreasury()->CalculateBaseNetGold() >= 0)
	{
		return;
	}
	if(HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_KEEP_ARMY", kPlayer.GetID()) && DeficitCovered(kPlayer))
	{
		Log(kPlayer, "keep army", "deficit covered", CvString::format("net gold %d, treasury %d", kPlayer.GetTreasury()->CalculateBaseNetGold(), kPlayer.GetTreasury()->GetGold()).c_str(), 0);
		return;
	}
	const UnitTypes eBest = BestCombatUnit(pCapital);
	const int iBestPower = eBest != NO_UNIT ? GC.getUnitInfo(eBest)->GetPower() : 0;
	CvUnit* pWorst = NULL;
	int iLoop = 0;
	for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		if(!pUnit->IsCombatUnit() || pUnit->isDelayedDeath() || pUnit->getDomainType() != DOMAIN_LAND || !pUnit->canScrap() || pUnit->GetPower() * 2 >= iBestPower)
		{
			continue;
		}
		if(HumanizedWar::CampaignGoal(kPlayer, pUnit) != NULL || EnemyNear(kPlayer, pUnit->plot(), 2))
		{
			continue;
		}
		if(pUnit->plot()->isCity() && HumanizedWar::LandDefenders(pUnit->plot(), kPlayer.GetID()) <= 1)
		{
			continue;
		}
		if(pWorst == NULL || pUnit->GetPower() < pWorst->GetPower())
		{
			pWorst = pUnit;
		}
	}
	if(pWorst == NULL)
	{
		return;
	}
	if(HumanizedEconomy::IsSlotOption("GAMEOPTION_HUMANIZED_GIFT_FRIEND", kPlayer.GetID()) && TreasuryLasts(kPlayer))
	{
		const PlayerTypes eMinor = FriendGiftTarget(kPlayer, pWorst);
		if(eMinor != NO_PLAYER)
		{
			CvPlayer& kMinor = GET_PLAYER(eMinor);
			Log(kPlayer, "gift unit", pWorst->getUnitInfo().GetType(), kMinor.getCivilizationShortDescription(), kMinor.GetMinorCivAI()->GetEffectiveFriendshipWithMajor(kPlayer.GetID()));
			kMinor.DoDistanceGift(kPlayer.GetID(), pWorst);
			return;
		}
	}
	Log(kPlayer, "disband", pWorst->getUnitInfo().GetType(), CvString::format("obsolete, net gold %d", kPlayer.GetTreasury()->CalculateBaseNetGold()).c_str(), pWorst->GetPower());
	pWorst->scrap();
}

void TrimArmy(CvPlayer& kPlayer)
{
	if(GET_TEAM(kPlayer.getTeam()).getAtWarCount(true) > 0)
	{
		if(HumanizedWar::IsActive(kPlayer))
		{
			DisbandObsolete(kPlayer);
		}
		return;
	}
	const bool bPeace = GC.getGame().isOption(GAMEOPTION_ALWAYS_PEACE);
	std::vector< std::pair<int, int> > aiUnits;
	int iLoop = 0;
	for(CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if(pLoopUnit->IsCombatUnit() && !pLoopUnit->isDelayedDeath() && pLoopUnit->getDomainType() == DOMAIN_LAND)
		{
			aiUnits.push_back(std::make_pair(pLoopUnit->GetPower(), pLoopUnit->GetID()));
		}
	}
	const int iExcess = (int)aiUnits.size() - (HumanizedWar::IsActive(kPlayer) ? HumanizedWar::GetArmyPlan(kPlayer).iTarget : PeaceArmyTarget(kPlayer));
	if(iExcess <= 0)
	{
		return;
	}
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		if(EnemyNear(kPlayer, pLoopCity->plot(), 4))
		{
			return;
		}
	}
	std::sort(aiUnits.begin(), aiUnits.end());
	int iBestPower = 0;
	if(!bPeace && kPlayer.getCapitalCity())
	{
		const UnitTypes eBest = BestCombatUnit(kPlayer.getCapitalCity());
		iBestPower = eBest != NO_UNIT ? GC.getUnitInfo(eBest)->GetPower() : 0;
	}
	for(int i = 0; i < iExcess; i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(aiUnits[i].second);
		if(pUnit == NULL)
		{
			continue;
		}
		const bool bGiftable = pUnit->getDomainType() == DOMAIN_LAND && pUnit->getArmyID() == FFreeList::INVALID_INDEX && (bPeace || pUnit->GetPower() * 2 < iBestPower);
		const PlayerTypes eMinor = bGiftable ? GiftTarget(kPlayer, pUnit) : NO_PLAYER;
		if(eMinor != NO_PLAYER)
		{
			CvPlayer& kMinor = GET_PLAYER(eMinor);
			Log(kPlayer, "gift unit", pUnit->getUnitInfo().GetType(), kMinor.getCivilizationShortDescription(), kMinor.GetMinorCivAI()->GetEffectiveFriendshipWithMajor(kPlayer.GetID()));
			kMinor.DoDistanceGift(kPlayer.GetID(), pUnit);
		}
		else if(bPeace && pUnit->canScrap())
		{
			Log(kPlayer, "disband", pUnit->getUnitInfo().GetType(), "", i + 1);
			pUnit->scrap();
		}
	}
}

bool SpacePartsUnlocked(CvPlayer& kPlayer, bool bAll)
{
	for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		CvUnitEntry* pkUnit = GC.getUnitInfo((UnitTypes)iI);
		if(pkUnit && pkUnit->GetSpaceshipProject() != NO_PROJECT && pkUnit->GetPrereqAndTech() != NO_TECH && GET_TEAM(kPlayer.getTeam()).GetTeamTechs()->HasTech((TechTypes)pkUnit->GetPrereqAndTech()) != bAll)
		{
			return !bAll;
		}
	}
	return bAll;
}

void ReassignSpaceParts(CvPlayer& kPlayer)
{
	int iLoop = 0;
	for(CvCity* pSlow = kPlayer.firstCity(&iLoop); pSlow != NULL; pSlow = kPlayer.nextCity(&iLoop))
	{
		const UnitTypes ePart = pSlow->getProductionUnit();
		CvUnitEntry* pkPart = ePart != NO_UNIT ? GC.getUnitInfo(ePart) : NULL;
		if(pkPart == NULL || pkPart->GetSpaceshipProject() == NO_PROJECT)
		{
			continue;
		}
		const int iSlowTurns = pSlow->getProductionTurnsLeft();
		CvCity* pFast = NULL;
		int iFastTurns = iSlowTurns - 2;
		int iLoopFast = 0;
		for(CvCity* pCity = kPlayer.firstCity(&iLoopFast); pCity != NULL; pCity = kPlayer.nextCity(&iLoopFast))
		{
			if(pCity == pSlow || pCity->IsPuppet() || !pCity->isProductionProcess() || !pCity->canTrain(ePart, true))
			{
				continue;
			}
			const int iTurns = pCity->getProductionTurnsLeft(ePart, 0);
			if(iTurns < iFastTurns)
			{
				iFastTurns = iTurns;
				pFast = pCity;
			}
		}
		if(pFast == NULL)
		{
			continue;
		}
		Log(kPlayer, "space move", pkPart->GetType(), CvString::format("%s %d -> %s %d", pSlow->getName().c_str(), iSlowTurns, pFast->getName().c_str(), iFastTurns).c_str(), 0);
		pSlow->popOrder(0, false, false);
		pFast->pushOrder(ORDER_TRAIN, ePart, -1, false, false, false);
	}
}

bool BuySpacePart(CvPlayer& kPlayer, int iGold, int iReserve)
{
	CvCity* pCapital = kPlayer.getCapitalCity();
	if(pCapital == NULL || pCapital->getPopulation() < 5)
	{
		return false;
	}
	const int iScience = std::max(1, kPlayer.GetScience());
	const int iResearchTurns = (int)((SpaceResearchLeft(kPlayer) + iScience - 1) / iScience);
	CvCity* pMaker = NULL;
	UnitTypes eBestPart = NO_UNIT;
	int iBest = std::max(1, iResearchTurns);
	for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		UnitTypes ePart = (UnitTypes)iI;
		CvUnitEntry* pkUnit = GC.getUnitInfo(ePart);
		if(pkUnit == NULL || pkUnit->GetSpaceshipProject() == NO_PROJECT)
		{
			continue;
		}
		int iCost = pCapital->GetPurchaseCost(ePart);
		if(iCost <= 0 || iGold - iCost < iReserve)
		{
			continue;
		}
		if(SpacePartsNeeded(kPlayer, ePart) > 0 && pCapital->IsCanPurchase(true, true, ePart, NO_BUILDING, NO_PROJECT, YIELD_GOLD))
		{
			int iTurns = pCapital->getProductionTurnsLeft(ePart, 0) + 1;
			if(iTurns > iBest)
			{
				iBest = iTurns;
				eBestPart = ePart;
				pMaker = NULL;
			}
		}
		int iLoop = 0;
		for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			if(pCity->getProductionUnit() != ePart)
			{
				continue;
			}
			int iTurns = pCity->getProductionTurnsLeft();
			if(iTurns > iBest)
			{
				iBest = iTurns;
				eBestPart = ePart;
				pMaker = pCity;
			}
		}
	}
	if(eBestPart == NO_UNIT)
	{
		return false;
	}
	if(pMaker)
	{
		pMaker->popOrder(0, false, false);
	}
	if(!pCapital->IsCanPurchase(true, true, eBestPart, NO_BUILDING, NO_PROJECT, YIELD_GOLD))
	{
		if(pMaker)
		{
			pMaker->pushOrder(ORDER_TRAIN, eBestPart, -1, false, false, false);
		}
		return false;
	}
	Log(kPlayer, "buy part", GC.getUnitInfo(eBestPart)->GetType(), CvString::format("%s turns %d research %d", pMaker ? pMaker->getName().c_str() : "", iBest, iResearchTurns).c_str(), iGold);
	pCapital->Purchase(eBestPart, NO_BUILDING, NO_PROJECT, YIELD_GOLD);
	return true;
}

bool GiftGold(CvPlayer& kPlayer, int iGold, int iReserve, bool bIdle)
{
	const int aiGifts[3] = {GC.getMINOR_GOLD_GIFT_SMALL(), GC.getMINOR_GOLD_GIFT_MEDIUM(), GC.getMINOR_GOLD_GIFT_LARGE()};
	const int iBuffer = 3;
	const PlayerTypes eMe = kPlayer.GetID();
	const bool bUnhappy = kPlayer.GetExcessHappiness() <= 1;
	PlayerTypes eBest = NO_PLAYER;
	int iBestGift = 0;
	int iBestScore = 0;
	int iBestNeed = 0;
	int iBestRank = 0;
	bool bBestAlly = false;
	for(int iMinor = MAX_MAJOR_CIVS; iMinor < MAX_CIV_PLAYERS; iMinor++)
	{
		CvPlayer& kMinor = GET_PLAYER((PlayerTypes)iMinor);
		if(!MinorUsable(kPlayer, kMinor) || kMinor.GetIncomingUnitType(eMe) != NO_UNIT)
		{
			continue;
		}
		CvMinorCivAI* pMinorAI = kMinor.GetMinorCivAI();
		const int iHave = pMinorAI->GetEffectiveFriendshipWithMajor(eMe);
		const bool bAllies = pMinorAI->IsAllies(eMe);
		if(bAllies && iHave >= GC.getFRIENDSHIP_THRESHOLD_ALLIES() + 8)
		{
			continue;
		}
		const int iRank = MinorRank(kPlayer, kMinor);
		if(iRank < 3)
		{
			continue;
		}
		const int iOther = RivalInfluence(eMe, pMinorAI);
		const int iQuest = pMinorAI->IsActiveQuestForPlayer(eMe, MINOR_CIV_QUEST_GIVE_GOLD) ? GC.getMINOR_QUEST_FRIENDSHIP_GIVE_GOLD() : 0;
		const bool bMercantile = pMinorAI->GetTrait() == MINOR_CIV_TRAIT_MERCANTILE;
		for(int iTry = 0; iTry < 2; iTry++)
		{
			const bool bAlly = iTry == 0;
			if(bAlly && (!AllyAllowed() || (pMinorAI->GetAlly() != NO_PLAYER && pMinorAI->GetAlly() != eMe)))
			{
				continue;
			}
			if(!bAlly && !(bIdle && bUnhappy && bMercantile && iHave < GC.getFRIENDSHIP_THRESHOLD_FRIENDS() + 2))
			{
				continue;
			}
			const int iNeed = (bAlly ? std::max(GC.getFRIENDSHIP_THRESHOLD_ALLIES(), iOther + 1) : GC.getFRIENDSHIP_THRESHOLD_FRIENDS()) + iBuffer - iHave;
			if(iNeed <= 0)
			{
				continue;
			}
			int iCost = 0;
			for(int iG = 0; iG < 3 && iGold - aiGifts[iG] >= iReserve; iG++)
			{
				if(pMinorAI->GetFriendshipFromGoldGift(eMe, aiGifts[iG]) + iQuest >= iNeed)
				{
					iCost = aiGifts[iG];
					break;
				}
			}
			if(iCost == 0)
			{
				continue;
			}
			const int iScore = iRank * 100000 + (bAlly ? 50000 : 0) - iCost;
			if(iScore > iBestScore)
			{
				iBestScore = iScore;
				eBest = (PlayerTypes)iMinor;
				iBestGift = iCost;
				iBestNeed = iNeed;
				iBestRank = iRank;
				bBestAlly = bAlly;
			}
			break;
		}
	}
	if(eBest == NO_PLAYER)
	{
		return false;
	}
	CvPlayer& kBest = GET_PLAYER(eBest);
	Log(kPlayer, "gift", kBest.getCivilizationShortDescription(), CvString::format("%s rank %d need %d", bBestAlly ? "ally" : "friend", iBestRank, iBestNeed).c_str(), iBestGift);
	kBest.GetMinorCivAI()->DoGoldGiftFromMajor(eMe, iBestGift);
	return true;
}

bool BullyBlocked(CvPlayer& kPlayer, CvPlayer& kMinor)
{
	const PlayerTypes eMe = kPlayer.GetID();
	CvMinorCivAI* pMinorAI = kMinor.GetMinorCivAI();
	const MinorCivApproachTypes eApproach = kPlayer.GetDiplomacyAI()->GetMinorCivApproach(kMinor.GetID());
	return pMinorAI->IsProtectedByMajor(eMe) || pMinorAI->IsFriends(eMe) || eApproach == MINOR_CIV_APPROACH_PROTECTIVE || eApproach == MINOR_CIV_APPROACH_FRIENDLY || kMinor.GetIncomingUnitType(eMe) != NO_UNIT || pMinorAI->IsActiveQuestForPlayer(eMe, MINOR_CIV_QUEST_CONSTRUCT_WONDER) || pMinorAI->IsActiveQuestForPlayer(eMe, MINOR_CIV_QUEST_CONNECT_RESOURCE) || pMinorAI->IsActiveQuestForPlayer(eMe, MINOR_CIV_QUEST_TRADE_ROUTE);
}

bool DoBully(CvPlayer& kPlayer)
{
	const PlayerTypes eMe = kPlayer.GetID();
	const bool bWantWorker = kPlayer.GetNumUnitsWithUnitAI(UNITAI_WORKER, true, false) < kPlayer.getNumCities();
	PlayerTypes eBest = NO_PLAYER;
	bool bBestUnit = false;
	int iBestScore = 0;
	PlayerTypes eClosest = NO_PLAYER;
	int iClosest = -MAX_INT;
	bool bClosestQuest = false;
	for(int iMinor = MAX_MAJOR_CIVS; iMinor < MAX_CIV_PLAYERS; iMinor++)
	{
		CvPlayer& kMinor = GET_PLAYER((PlayerTypes)iMinor);
		if(!MinorUsable(kPlayer, kMinor) || BullyBlocked(kPlayer, kMinor))
		{
			continue;
		}
		CvMinorCivAI* pMinorAI = kMinor.GetMinorCivAI();
		const int iRank = MinorRank(kPlayer, kMinor);
		const bool bQuest = QuestRank(kPlayer, MINOR_CIV_QUEST_BULLY_CITY_STATE, iMinor) >= iRank;
		if(!bQuest && iRank > 2)
		{
			continue;
		}
		const int iScore = (bQuest ? 1000 : 0) + (8 - iRank) * 10;
		{
			const int iMetric = pMinorAI->CalculateBullyMetric(eMe, false);
			if(iMetric > iClosest)
			{
				iClosest = iMetric;
				eClosest = (PlayerTypes)iMinor;
				bClosestQuest = bQuest;
			}
		}
		if(bWantWorker && iRank == 1 && iScore + 5 > iBestScore && pMinorAI->CanMajorBullyUnit(eMe))
		{
			iBestScore = iScore + 5;
			eBest = (PlayerTypes)iMinor;
			bBestUnit = true;
		}
		else if(iScore > iBestScore && pMinorAI->CanMajorBullyGold(eMe))
		{
			iBestScore = iScore;
			eBest = (PlayerTypes)iMinor;
			bBestUnit = false;
		}
	}
	if(eClosest != NO_PLAYER)
	{
		Log(kPlayer, "status", "bully metric", CvString::format("%s quest %d army %d", GET_PLAYER(eClosest).getCivilizationShortDescription(), bClosestQuest ? 1 : 0, CombatUnitCount(kPlayer, true)).c_str(), iClosest);
	}
	if(eBest == NO_PLAYER)
	{
		return false;
	}
	CvPlayer& kTarget = GET_PLAYER(eBest);
	if(bBestUnit)
	{
		Log(kPlayer, "bully", kTarget.getCivilizationShortDescription(), "worker", iBestScore);
		GC.getGame().DoMinorBullyUnit(eMe, eBest);
	}
	else
	{
		Log(kPlayer, "bully", kTarget.getCivilizationShortDescription(), CvString::format("gold %d", kTarget.GetMinorCivAI()->GetBullyGoldAmount(eMe)).c_str(), iBestScore);
		GC.getGame().DoMinorBullyGold(eMe, eBest);
	}
	return true;
}

void LogMinors(CvPlayer& kPlayer)
{
	int iMet = 0;
	int iSum = 0;
	int iLow = 0;
	int iWar = 0;
	int iFriends = 0;
	int iAllies = 0;
	int iProtected = 0;
	for(int iMinor = MAX_MAJOR_CIVS; iMinor < MAX_CIV_PLAYERS; iMinor++)
	{
		CvPlayer& kMinor = GET_PLAYER((PlayerTypes)iMinor);
		if(!kMinor.isAlive() || !kMinor.isMinorCiv() || !GET_TEAM(kPlayer.getTeam()).isHasMet(kMinor.getTeam()))
			continue;
		CvMinorCivAI* pMinorAI = kMinor.GetMinorCivAI();
		const int iInfluence = pMinorAI->GetEffectiveFriendshipWithMajor(kPlayer.GetID());
		iMet++;
		iSum += iInfluence;
		iLow += iInfluence <= 0 ? 1 : 0;
		iWar += GET_TEAM(kPlayer.getTeam()).isAtWar(kMinor.getTeam()) ? 1 : 0;
		iFriends += pMinorAI->IsFriends(kPlayer.GetID()) ? 1 : 0;
		iAllies += pMinorAI->IsAllies(kPlayer.GetID()) ? 1 : 0;
		iProtected += pMinorAI->IsProtectedByMajor(kPlayer.GetID()) ? 1 : 0;
	}
	if(iMet > 0)
		Log(kPlayer, "status", "minors", CvString::format("met %d avg %d low %d war %d friends %d allies %d protected %d", iMet, iSum / iMet, iLow, iWar, iFriends, iAllies, iProtected).c_str(), iSum / iMet);
}

void ProtectMinors(CvPlayer& kPlayer)
{
	const CvHumanizedWarState& kWar = kPlayer.GetHumanizedWar();
	const CvPlot* pCampaign = kWar.m_iStage > 0 && kWar.m_iTargetPlot >= 0 ? GC.getMap().plotByIndex(kWar.m_iTargetPlot) : NULL;
	const CvPlot* pPlanned = HumanizedPlan::Target(kPlayer);
	for(int iMinor = MAX_MAJOR_CIVS; iMinor < MAX_CIV_PLAYERS; iMinor++)
	{
		CvPlayer& kMinor = GET_PLAYER((PlayerTypes)iMinor);
		if(!MinorUsable(kPlayer, kMinor) || (pCampaign && pCampaign->getOwner() == kMinor.GetID()) || (pPlanned && pPlanned->getOwner() == kMinor.GetID()))
			continue;
		CvMinorCivAI* pMinorAI = kMinor.GetMinorCivAI();
		if(!pMinorAI->CanMajorStartProtection(kPlayer.GetID()))
			continue;
		const int iInfluence = pMinorAI->GetEffectiveFriendshipWithMajor(kPlayer.GetID());
		GC.getGame().DoMinorPledgeProtection(kPlayer.GetID(), kMinor.GetID(), true);
		Log(kPlayer, "protect", kMinor.getCivilizationShortDescription(), CvString::format("influence %d", iInfluence).c_str(), iInfluence);
	}
}

void HumanizedEconomy::DoPurchases(CvPlayer& kPlayer)
{
	int iCities = kPlayer.getNumCities();
	if(iCities == 0)
	{
		return;
	}
	if(HumanizedWar::IsActive(kPlayer))
	{
		HumanizedWar::DoPurchases(kPlayer);
	}
	HumanizedPlan::DoPurchases(kPlayer);
	TrimArmy(kPlayer);
	if(GC.getGame().getGameTurn() % 10 == 9)
		LogMinors(kPlayer);
	if(IsSlotOption("GAMEOPTION_HUMANIZED_CS_PROTECT", kPlayer.GetID()))
		ProtectMinors(kPlayer);
	else
		DoBully(kPlayer);
	const ImprovementTypes eAcademyImp = (ImprovementTypes)GC.getInfoTypeForString("IMPROVEMENT_ACADEMY", true);
	CvCity* pAcademyCity = kPlayer.getCapitalCity();
	if(pAcademyCity && eAcademyImp != NO_IMPROVEMENT)
	{
		int iHave = 0;
		int iWorked = 0;
		for(int iI = 1; iI < NUM_CITY_PLOTS; iI++)
		{
			CvPlot* pPlot = pAcademyCity->GetCityCitizens()->GetCityPlotFromIndex(iI);
			if(pPlot && pPlot->getOwner() == kPlayer.GetID() && pPlot->getImprovementType() == eAcademyImp)
			{
				iHave++;
				if(pPlot->isBeingWorked())
				{
					iWorked++;
				}
			}
		}
		if(iWorked < iHave)
		{
			Log(kPlayer, "status", "academy idle", CvString::format("%d of %d worked pop %d specialists %d", iWorked, iHave, pAcademyCity->getPopulation(), pAcademyCity->GetCityCitizens()->GetTotalSpecialistCount()).c_str(), 0);
		}
	}
	if(GC.getGame().getElapsedGameTurns() % 25 == 0)
	{
		int iTypes = 0;
		int iOwnedIdle = 0;
		int iNearFree = 0;
		for(int iR = 0; iR < GC.getNumResourceInfos(); iR++)
		{
			if(IsLuxury((ResourceTypes)iR) && kPlayer.getNumResourceAvailable((ResourceTypes)iR, true) > 0)
			{
				iTypes++;
			}
		}
		for(int iP = 0; iP < GC.getMap().numPlots(); iP++)
		{
			CvPlot* pPlot = GC.getMap().plotByIndexUnchecked(iP);
			ResourceTypes eResource = pPlot->getResourceType(kPlayer.getTeam());
			if(!IsLuxury(eResource) || kPlayer.getNumResourceAvailable(eResource, true) > 0)
			{
				continue;
			}
			if(pPlot->getOwner() == kPlayer.GetID())
			{
				iOwnedIdle++;
				CvResourceInfo* pkIdle = GC.getResourceInfo(eResource);
				TechTypes eNeed = pkIdle ? (TechTypes)pkIdle->getTechCityTrade() : NO_TECH;
				bool bTech = eNeed == NO_TECH || GET_TEAM(kPlayer.getTeam()).GetTeamTechs()->HasTech(eNeed);
				CvUnit* pProbe = NULL;
				int iUnitLoop = 0;
				for(CvUnit* pLoopUnit = kPlayer.firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iUnitLoop))
				{
					if(pLoopUnit->AI_getUnitAIType() == (pPlot->isWater() ? UNITAI_WORKER_SEA : UNITAI_WORKER))
					{
						pProbe = pLoopUnit;
						break;
					}
				}
				int iProbeScore = 0;
				BuildTypes eProbe = pProbe ? BestBuild(pProbe, pPlot, iProbeScore) : NO_BUILD;
				for(CvUnit* pLoopUnit = kPlayer.firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iUnitLoop))
				{
					if(pLoopUnit->GetMissionAIPlot() == pPlot)
					{
						BuildTypes eDoing = pLoopUnit->getBuildType();
						Log(kPlayer, "status", "idle lux holder", CvString::format("%d:%d unit %s at %d:%d ai %d mission %d build %s progress %d moves %d", pPlot->getX(), pPlot->getY(), pLoopUnit->getUnitInfo().GetType(), pLoopUnit->getX(), pLoopUnit->getY(), (int)pLoopUnit->AI_getUnitAIType(), (int)pLoopUnit->GetMissionAIType(), eDoing != NO_BUILD ? GC.getBuildInfo(eDoing)->GetType() : "none", eDoing != NO_BUILD ? pPlot->getBuildProgress(eDoing) : -1, pLoopUnit->getMoves()).c_str(), 0);
					}
				}
				Log(kPlayer, "status", "idle lux", CvString::format("%s %d:%d tech %d water %d radius %d imp %d worked %d best %s score %d targeted %d feature %d", pkIdle ? pkIdle->GetType() : "", pPlot->getX(), pPlot->getY(), bTech ? 1 : 0, pPlot->isWater() ? 1 : 0, pPlot->getWorkingCity() ? 1 : 0, (int)pPlot->getImprovementType(), pPlot->isBeingWorked() ? 1 : 0, eProbe != NO_BUILD ? GC.getBuildInfo(eProbe)->GetType() : (pProbe ? "none" : "noworker"), iProbeScore, kPlayer.AI_plotTargetMissionAIs(pPlot, MISSIONAI_BUILD), (int)pPlot->getFeatureType()).c_str(), eNeed);
			}
			else if(pPlot->getOwner() == NO_PLAYER)
			{
				CvCity* pNear = NearestCity(kPlayer, pPlot);
				if(pNear && plotDistance(pNear->getX(), pNear->getY(), pPlot->getX(), pPlot->getY()) <= 3)
				{
					iNearFree++;
				}
			}
		}
		Log(kPlayer, "status", "happy", CvString::format("lux %d idle %d near %d res %d var %d bld %d pol %d cs %d cities %d nw %d total %d unh %d", iTypes, iOwnedIdle, iNearFree, kPlayer.GetHappinessFromResources(), kPlayer.GetHappinessFromResourceVariety(), kPlayer.GetHappinessFromBuildings(), kPlayer.GetHappinessFromPolicies(), kPlayer.GetHappinessFromMinorCivs(), kPlayer.GetHappinessFromCities(), kPlayer.GetHappinessFromNaturalWonders(), kPlayer.GetHappiness(), kPlayer.GetUnhappiness()).c_str(), kPlayer.GetExcessHappiness());
	}
	int iGold = kPlayer.GetTreasury()->GetGold();
	int iReserve = 40 + 10 * iCities;
	int iLoop = 0;

	ReassignSpaceParts(kPlayer);
	if(kPlayer.IsEnablesSSPartPurchase())
	{
		bool bBought = false;
		for(int iTry = 0; iTry < 6 && BuySpacePart(kPlayer, iGold, iReserve); iTry++)
		{
			bBought = true;
			iGold = kPlayer.GetTreasury()->GetGold();
		}
		if(bBought || SpacePartsUnlocked(kPlayer, false))
		{
			return;
		}
	}

	CvCity* pSmallest = NULL;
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

	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		bool bSeaLuxury = false;
		const int iMissing = BoatsMissing(kPlayer, pLoopCity, bSeaLuxury) - (CityMakesBoat(pLoopCity) && pLoopCity->getProductionTurnsLeft() > 5 ? 1 : 0);
		if(iMissing <= 0 || (pLoopCity->isProductionUnit() && !bSeaLuxury))
		{
			continue;
		}
		UnitTypes eBoat = UnitWithAI(pLoopCity, UNITAI_WORKER_SEA);
		if(eBoat != NO_UNIT && pLoopCity->IsCanPurchase(true, true, eBoat, NO_BUILDING, NO_PROJECT, YIELD_GOLD) && iGold - pLoopCity->GetPurchaseCost(eBoat) >= iReserve)
		{
			Log(kPlayer, "buy unit", GC.getUnitInfo(eBoat)->GetType(), pLoopCity->getName().c_str(), iGold);
			pLoopCity->Purchase(eBoat, NO_BUILDING, NO_PROJECT, YIELD_GOLD);
			return;
		}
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

	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		for(int iI = 1; iI < NUM_CITY_PLOTS; iI++)
		{
			CvPlot* pPlot = pLoopCity->GetCityCitizens()->GetCityPlotFromIndex(iI);
			if(pPlot == NULL || pPlot->getOwner() != NO_PLAYER)
			{
				continue;
			}
			const bool bSpacePlot = SpaceResourceWanted(kPlayer, pPlot->getResourceType(kPlayer.getTeam()));
			if(!bSpacePlot && !QuestResourceWanted(kPlayer, pPlot->getResourceType(kPlayer.getTeam())))
			{
				continue;
			}
			if(pLoopCity->CanBuyPlot(pPlot->getX(), pPlot->getY()) && iGold - pLoopCity->GetBuyPlotCost(pPlot->getX(), pPlot->getY()) >= iReserve)
			{
				Log(kPlayer, "buy plot", bSpacePlot ? "space" : "quest", CvString::format("%s %d:%d", pLoopCity->getName().c_str(), pPlot->getX(), pPlot->getY()).c_str(), iGold);
				pLoopCity->BuyPlot(pPlot->getX(), pPlot->getY());
				return;
			}
		}
	}

	if(GiftGold(kPlayer, iGold, iReserve, false))
	{
		return;
	}
	CvCity* pPlotCity = NULL;
	CvPlot* pBuyPlot = NULL;
	int iBestPlot = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		int iFoodWeight = CitizenFoodWeight(pLoopCity);
		for(int iI = 1; iI < NUM_CITY_PLOTS; iI++)
		{
			CvPlot* pPlot = pLoopCity->GetCityCitizens()->GetCityPlotFromIndex(iI);
			if(pPlot == NULL || pPlot->getOwner() != NO_PLAYER || !pLoopCity->CanBuyPlot(pPlot->getX(), pPlot->getY()))
			{
				continue;
			}
			int iCost = pLoopCity->GetBuyPlotCost(pPlot->getX(), pPlot->getY());
			if(iCost > 120 || iGold - iCost < iReserve)
			{
				continue;
			}
			int iScore = CitizenPlotScore(pPlot, std::max(iFoodWeight, W_FOOD)) + (pPlot->getResourceType(kPlayer.getTeam()) != NO_RESOURCE ? 60 : 0);
			if(iScore >= W_FOOD * 2 + W_PRODUCTION && iScore > iBestPlot)
			{
				iBestPlot = iScore;
				pBuyPlot = pPlot;
				pPlotCity = pLoopCity;
			}
		}
	}
	if(pBuyPlot)
	{
		Log(kPlayer, "buy plot", "tile", CvString::format("%s %d:%d", pPlotCity->getName().c_str(), pBuyPlot->getX(), pBuyPlot->getY()).c_str(), iBestPlot);
		pPlotCity->BuyPlot(pBuyPlot->getX(), pBuyPlot->getY());
		return;
	}

	BuildingTypes eBest = NO_BUILDING;
	CvCity* pBestCity = NULL;
	int iBest = 0;
	for(CvCity* pBuyCity = kPlayer.firstCity(&iLoop); pBuyCity != NULL; pBuyCity = kPlayer.nextCity(&iLoop))
	{
		if(pBuyCity->IsPuppet())
		{
			continue;
		}
		for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
		{
			BuildingTypes eBuilding = (BuildingTypes)iI;
			CvBuildingEntry* pkBuilding = GC.getBuildingInfo(eBuilding);
			if(pkBuilding == NULL || !pBuyCity->IsCanPurchase(true, true, NO_UNIT, eBuilding, NO_PROJECT, YIELD_GOLD))
			{
				continue;
			}
			if(IsFaithOnly(pkBuilding))
			{
				continue;
			}
			int iCost = pBuyCity->GetPurchaseCost(eBuilding);
			if(iGold - iCost < iReserve)
			{
				continue;
			}
			int iScore = BuildingValue(pBuyCity, pkBuilding) * 1000 / std::max(1, iCost);
			if(pBuyCity == pSmallest)
			{
				iScore = iScore * 3 / 2;
			}
			if(iScore > iBest)
			{
				iBest = iScore;
				eBest = eBuilding;
				pBestCity = pBuyCity;
			}
		}
	}
	if(eBest != NO_BUILDING)
	{
		Log(kPlayer, "buy building", GC.getBuildingInfo(eBest)->GetType(), pBestCity->getName().c_str(), iGold);
		pBestCity->Purchase(NO_UNIT, eBest, NO_PROJECT, YIELD_GOLD);
		return;
	}
	if(!kPlayer.IsEnablesSSPartPurchase())
	{
		GiftGold(kPlayer, iGold, iReserve, true);
	}

}

bool GreatPersonBuild(CvUnit* pUnit, BuildTypes eBuild)
{
	CvPlayer& kPlayer = GET_PLAYER(pUnit->getOwner());
	CvCity* pCapital = kPlayer.getCapitalCity();
	if(pCapital == NULL || eBuild == NO_BUILD)
	{
		return false;
	}
	CvPlot* pBest = NULL;
	int iBest = MAX_INT;
	for(int iI = 1; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pPlot = pCapital->GetCityCitizens()->GetCityPlotFromIndex(iI);
		if(pPlot == NULL || pPlot->getOwner() != kPlayer.GetID() || pPlot->getResourceType(kPlayer.getTeam()) != NO_RESOURCE)
		{
			continue;
		}
		ImprovementTypes eThere = pPlot->getImprovementType();
		CvImprovementEntry* pkThere = eThere != NO_IMPROVEMENT ? GC.getImprovementInfo(eThere) : NULL;
		if(pkThere && pkThere->IsCreatedByGreatPerson())
		{
			continue;
		}
		if(pPlot->isWater() || pPlot->isMountain() || !pUnit->canBuild(pPlot, eBuild))
		{
			continue;
		}
		int iTurns = 0;
		if(pPlot != pUnit->plot() && !pUnit->GeneratePath(pPlot, 0, false, &iTurns))
		{
			continue;
		}
		int iScore = iTurns * 10 + plotDistance(pPlot->getX(), pPlot->getY(), pCapital->getX(), pCapital->getY()) + (pkThere ? 100 : 0);
		if(iScore < iBest)
		{
			iBest = iScore;
			pBest = pPlot;
		}
	}
	if(pBest == NULL)
	{
		return false;
	}
	if(pUnit->plot() == pBest)
	{
		pUnit->PushMission(CvTypes::getMISSION_BUILD(), eBuild, -1, 0, false, false, MISSIONAI_BUILD, pBest);
		Log(kPlayer, "great person", GC.getBuildInfo(eBuild)->GetType(), "build", 0);
		return true;
	}
	MoveToward(pUnit, pBest, MISSIONAI_BUILD);
	return true;
}

bool IsSpaceProduction(CvCity* pCity)
{
	UnitTypes eUnit = pCity->getProductionUnit();
	if(eUnit != NO_UNIT)
	{
		CvUnitEntry* pkUnit = GC.getUnitInfo(eUnit);
		return pkUnit && pkUnit->GetSpaceshipProject() != NO_PROJECT && GET_PLAYER(pCity->getOwner()).IsEnablesSSPartHurry();
	}
	BuildingTypes eBuilding = pCity->getProductionBuilding();
	if(eBuilding != NO_BUILDING)
	{
		CvBuildingEntry* pkBuilding = GC.getBuildingInfo(eBuilding);
		CvBuildingClassInfo* pkClass = pkBuilding ? GC.getBuildingClassInfo((BuildingClassTypes)pkBuilding->GetBuildingClassType()) : NULL;
		return pkClass && isWorldWonderClass(*pkClass);
	}
	return false;
}

bool AcademyBeatsBulb(CvUnit* pUnit, ImprovementTypes eAcademy)
{
	CvPlayer& kPlayer = GET_PLAYER(pUnit->getOwner());
	CvCity* pCapital = kPlayer.getCapitalCity();
	const int iScience = kPlayer.GetScience();
	if(pCapital == NULL || iScience <= 0)
	{
		return false;
	}
	const long long iLeft = SpaceResearchLeft(kPlayer);
	const int iAcademy = pCapital->plot()->calculateImprovementYieldChange(eAcademy, YIELD_SCIENCE, kPlayer.GetID()) * pCapital->getBaseYieldRateModifier(YIELD_SCIENCE) / 100;
	int iBulb = pUnit->getDiscoverAmount();
	if(iBulb <= 0)
	{
		iBulb = iScience * 8;
	}
	const bool bAcademy = (long long)iAcademy * iLeft > (long long)iBulb * iScience;
	Log(kPlayer, "great person", bAcademy ? "academy rule" : "bulb rule", CvString::format("academy %d left %d bulb %d science %d", iAcademy, (int)std::min(iLeft, (long long)MAX_INT), iBulb, iScience).c_str(), 0);
	return bAcademy;
}

bool HumanizedEconomy::MoveGreatPerson(CvUnit* pUnit)
{
	CvPlayer& kPlayer = GET_PLAYER(pUnit->getOwner());
	const int iEra = kPlayer.GetCurrentEra();
	if(pUnit->AI_getUnitAIType() == UNITAI_SCIENTIST)
	{
		ImprovementTypes eAcademy = (ImprovementTypes)GC.getInfoTypeForString("IMPROVEMENT_ACADEMY", true);
		if(eAcademy != NO_IMPROVEMENT && (iEra < EraIndex("ERA_INDUSTRIAL") || AcademyBeatsBulb(pUnit, eAcademy)) && GreatPersonBuild(pUnit, (BuildTypes)GC.getInfoTypeForString("BUILD_ACADEMY", true)))
		{
			return true;
		}
		if(pUnit->canDiscover(pUnit->plot()))
		{
			Log(kPlayer, "great person", "discover", "", 0);
			pUnit->PushMission(CvTypes::getMISSION_DISCOVER());
			return true;
		}
		return false;
	}
	if(pUnit->AI_getUnitAIType() != UNITAI_ENGINEER)
	{
		return false;
	}
	CvCity* pTarget = NULL;
	int iBest = 0;
	int iLoop = 0;
	const bool bPartsOnly = kPlayer.IsEnablesSSPartHurry();
	const bool bAllParts = SpacePartsUnlocked(kPlayer, true);
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		if(!IsSpaceProduction(pLoopCity))
		{
			continue;
		}
		if(bPartsOnly && (pLoopCity->getProductionUnit() == NO_UNIT || !bAllParts))
		{
			continue;
		}
		int iRemaining = pLoopCity->getProductionNeeded() - pLoopCity->getProduction();
		if(iRemaining * 2 < pUnit->getMaxHurryProduction(pLoopCity))
		{
			continue;
		}
		int iScore = iRemaining * 10 - plotDistance(pLoopCity->getX(), pLoopCity->getY(), pUnit->getX(), pUnit->getY());
		if(iScore > iBest)
		{
			iBest = iScore;
			pTarget = pLoopCity;
		}
	}
	if(pTarget)
	{
		if(pUnit->plot() == pTarget->plot() && pUnit->canHurry(pUnit->plot()))
		{
			Log(kPlayer, "great person", "hurry", pTarget->getName().c_str(), iBest);
			pUnit->PushMission(CvTypes::getMISSION_HURRY());
			return true;
		}
		Log(kPlayer, "great person", "engineer target", CvString::format("%s from %d:%d", pTarget->getName().c_str(), pUnit->getX(), pUnit->getY()).c_str(), iBest);
		MoveToward(pUnit, pTarget->plot(), MISSIONAI_HURRY);
		return true;
	}
	if(iEra >= EraIndex("ERA_INDUSTRIAL") && strcmp(IDEOLOGY, "POLICY_BRANCH_ORDER") == 0)
	{
		CvCity* pHold = NULL;
		int iBestProduction = -1;
		for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			int iProduction = pLoopCity->getYieldRate(YIELD_PRODUCTION, false);
			if(!pLoopCity->isCapital() && iProduction > iBestProduction && CivilianSpaceFree(pLoopCity->plot(), pUnit))
			{
				iBestProduction = iProduction;
				pHold = pLoopCity;
			}
		}
		if(pHold)
		{
			Log(kPlayer, "great person", "engineer hold", CvString::format("%s from %d:%d", pHold->getName().c_str(), pUnit->getX(), pUnit->getY()).c_str(), iBestProduction);
			if(pUnit->plot() != pHold->plot())
			{
				MoveToward(pUnit, pHold->plot(), MISSIONAI_HURRY);
			}
			else
			{
				pUnit->PushMission(CvTypes::getMISSION_SKIP());
			}
			return true;
		}
	}
	return GreatPersonBuild(pUnit, (BuildTypes)GC.getInfoTypeForString("BUILD_MANUFACTORY", true));
}

bool HumanizedEconomy::MoveArtist(CvUnit* pUnit)
{
	if(pUnit->canGoldenAge(pUnit->plot()))
	{
		Log(GET_PLAYER(pUnit->getOwner()), "great person", "golden age", "", 0);
		pUnit->PushMission(CvTypes::getMISSION_GOLDEN_AGE());
		return true;
	}
	return false;
}

bool HumanizedEconomy::MoveGeneral(CvUnit* pUnit)
{
	CvPlayer& kPlayer = GET_PLAYER(pUnit->getOwner());
	BuildTypes eCitadel = (BuildTypes)GC.getInfoTypeForString("BUILD_CITADEL", true);
	if(eCitadel == NO_BUILD)
	{
		return false;
	}
	CvPlot* pBest = NULL;
	int iBest = MAX_INT;
	for(int iP = 0; iP < GC.getMap().numPlots(); iP++)
	{
		CvPlot* pTarget = GC.getMap().plotByIndexUnchecked(iP);
		if(pTarget->getOwner() == kPlayer.GetID() || pTarget->isCity() || !SpaceResourceWanted(kPlayer, pTarget->getResourceType(kPlayer.getTeam())))
		{
			continue;
		}
		for(int iD = 0; iD < NUM_DIRECTION_TYPES; iD++)
		{
			CvPlot* pPlot = plotDirection(pTarget->getX(), pTarget->getY(), (DirectionTypes)iD);
			if(pPlot == NULL || pPlot->isCity() || !pUnit->canBuild(pPlot, eCitadel))
			{
				continue;
			}
			int iScore = plotDistance(pPlot->getX(), pPlot->getY(), pUnit->getX(), pUnit->getY()) * 10 - pTarget->getNumResource();
			if(iScore < iBest)
			{
				iBest = iScore;
				pBest = pPlot;
			}
		}
	}
	if(pBest == NULL)
	{
		return false;
	}
	if(pUnit->plot() == pBest)
	{
		Log(kPlayer, "great person", "citadel", CvString::format("%d:%d", pBest->getX(), pBest->getY()).c_str(), iBest);
		pUnit->PushMission(CvTypes::getMISSION_BUILD(), eCitadel, -1, 0, false, false, MISSIONAI_BUILD, pBest);
		return true;
	}
	MoveToward(pUnit, pBest, MISSIONAI_BUILD);
	return true;
}

const char* const BELIEF_ORDER[] =
{
	"BELIEF_FERTILITY_RITES",
	"BELIEF_MESSENGER_GODS",
	"BELIEF_GODDESS_LOVE",
	"BELIEF_SACRED_WATERS",
	"BELIEF_GOD_KING",
	"BELIEF_MONUMENT_GODS",
	"BELIEF_TITHE",
	"BELIEF_CHURCH_PROPERTY",
	"BELIEF_CEREMONIAL_BURIAL",
	"BELIEF_PAGODAS",
	"BELIEF_SWORD_PLOWSHARES",
	"BELIEF_MONASTERIES",
	"BELIEF_MOSQUES",
	"BELIEF_FEED_WORLD",
	"BELIEF_MESSIAH",
	"BELIEF_RELIGIOUS_TROUBADOURS",
	"BELIEF_RELIGIOUS_TEXTS",
	"BELIEF_JESUIT_EDUCATION",
	"BELIEF_ATHEISM",
	"BELIEF_PROPHECY"
};

BeliefTypes HumanizedEconomy::ChooseBelief(CvPlayer& kPlayer, const std::vector<BeliefTypes>& aeAvailable)
{
	BeliefTypes eBest = NO_BELIEF;
	int iBestRank = MAX_INT;
	for(size_t i = 0; i < aeAvailable.size(); i++)
	{
		CvBeliefEntry* pkBelief = GC.GetGameBeliefs()->GetEntry(aeAvailable[i]);
		if(pkBelief == NULL)
		{
			continue;
		}
		int iRank = ListRank(pkBelief->GetType(), BELIEF_ORDER, sizeof(BELIEF_ORDER) / sizeof(BELIEF_ORDER[0]));
		if(iRank >= 0 && iRank < iBestRank)
		{
			iBestRank = iRank;
			eBest = aeAvailable[i];
		}
	}
	if(eBest != NO_BELIEF)
	{
		Log(kPlayer, "belief", GC.GetGameBeliefs()->GetEntry(eBest)->GetType(), "", iBestRank);
	}
	return eBest;
}

bool HumanizedEconomy::DoFaithPurchases(CvPlayer& kPlayer)
{
	if(!GC.getGame().GetGameReligions()->HasCreatedReligion(kPlayer.GetID()))
	{
		return false;
	}
	const ReligionTypes eReligion = kPlayer.GetReligions()->GetReligionCreatedByPlayer();
	const CvReligion* pReligion = GC.getGame().GetGameReligions()->GetReligion(eReligion, kPlayer.GetID());
	const CvCity* pConvert = pReligion != NULL && pReligion->m_bEnhanced ? kPlayer.GetReligionAI()->ChooseProphetConversionCity(false) : NULL;
	const bool bOwnTarget = pConvert != NULL && pConvert->getOwner() == kPlayer.GetID();
	if(pReligion != NULL && (!pReligion->m_bEnhanced || (bOwnTarget && kPlayer.GetReligions()->GetNumProphetsSpawned() < PROPHET_LIMIT)) && kPlayer.GetNumUnitsWithUnitAI(UNITAI_PROPHET) == 0)
	{
		const UnitTypes eProphet = (UnitTypes)GC.getInfoTypeForString("UNIT_PROPHET", true);
		CvCity* pCapital = kPlayer.getCapitalCity();
		if(eProphet != NO_UNIT && pCapital != NULL && pCapital->IsCanPurchase(true, true, eProphet, NO_BUILDING, NO_PROJECT, YIELD_FAITH))
		{
			Log(kPlayer, "faith buy", GC.getUnitInfo(eProphet)->GetType(), pCapital->getName().c_str(), kPlayer.GetReligions()->GetNumProphetsSpawned());
			pCapital->Purchase(eProphet, NO_BUILDING, NO_PROJECT, YIELD_FAITH);
		}
		return true;
	}
	const bool bIndustrial = kPlayer.GetCurrentEra() >= EraIndex("ERA_INDUSTRIAL");
	CvCity* pBestCity = NULL;
	BuildingTypes eBestBuilding = NO_BUILDING;
	UnitTypes eBestUnit = NO_UNIT;
	int iBest = 0;
	int iLoop = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
		{
			BuildingTypes eBuilding = (BuildingTypes)iI;
			CvBuildingEntry* pkBuilding = GC.getBuildingInfo(eBuilding);
			if(pkBuilding == NULL || !pLoopCity->IsCanPurchase(true, true, NO_UNIT, eBuilding, NO_PROJECT, YIELD_FAITH))
			{
				continue;
			}
			int iValue = BuildingValue(pLoopCity, pkBuilding);
			if(iValue > iBest)
			{
				iBest = iValue;
				pBestCity = pLoopCity;
				eBestBuilding = eBuilding;
				eBestUnit = NO_UNIT;
			}
		}
		if(!bIndustrial || !pLoopCity->isCapital())
		{
			continue;
		}
		for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
		{
			UnitTypes eUnit = (UnitTypes)iI;
			CvUnitEntry* pkUnit = GC.getUnitInfo(eUnit);
			if(pkUnit == NULL || (pkUnit->GetDefaultUnitAIType() != UNITAI_SCIENTIST && pkUnit->GetDefaultUnitAIType() != UNITAI_ENGINEER))
			{
				continue;
			}
			if(!pLoopCity->IsCanPurchase(true, true, eUnit, NO_BUILDING, NO_PROJECT, YIELD_FAITH))
			{
				continue;
			}
			int iValue = pkUnit->GetDefaultUnitAIType() == UNITAI_SCIENTIST ? 3000 : 2000;
			if(iValue > iBest)
			{
				iBest = iValue;
				pBestCity = pLoopCity;
				eBestBuilding = NO_BUILDING;
				eBestUnit = eUnit;
			}
		}
	}
	if(pBestCity == NULL)
	{
		return true;
	}
	Log(kPlayer, "faith buy", eBestUnit != NO_UNIT ? GC.getUnitInfo(eBestUnit)->GetType() : GC.getBuildingInfo(eBestBuilding)->GetType(), pBestCity->getName().c_str(), iBest);
	pBestCity->Purchase(eBestUnit, eBestBuilding, NO_PROJECT, YIELD_FAITH);
	return true;
}
