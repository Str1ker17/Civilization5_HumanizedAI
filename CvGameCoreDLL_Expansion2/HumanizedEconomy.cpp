#include "CvGameCoreDLLPCH.h"
#include "CvGameCoreDLLUtil.h"
#include "CvGameCoreUtils.h"
#include "CvCityAI.h"
#include "CvCityCitizens.h"
#include "CvCityStrategyAI.h"
#include "CvPolicyClasses.h"
#include "CvTechClasses.h"
#include "CvTypes.h"
#include "HumanizedEconomy.h"
#include "LintFree.h"

namespace
{
const int SETTLE_RANGE = 10;
const int PURCHASE_ODDS = 4;

int Rand(int iNum, const char* szLog)
{
	return iNum > 1 ? GC.getGame().getJonRandNum(iNum, szLog) : 0;
}

unsigned int Hash(unsigned int a, unsigned int b, unsigned int c)
{
	unsigned int h = (a * 2654435761u) ^ (b * 2246822519u) ^ (c * 3266489917u);
	h ^= h >> 15;
	h *= 2246822519u;
	h ^= h >> 13;
	return h;
}

void Log(const CvPlayer& kPlayer, const char* szKind, const char* szWhat, const char* szWhere)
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
	strLog.Format("%03d, %d, %s, %s, %s", GC.getGame().getElapsedGameTurns(), (int)kPlayer.GetID(), szKind, szWhat, szWhere);
	pLog->Msg(strLog);
}

BuildTypes PickBuild(const CvUnit* pUnit, const CvPlot* pPlot)
{
	BuildTypes eBest = NO_BUILD;
	unsigned int uBest = 0;
	for(int iI = 0; iI < GC.getNumBuildInfos(); iI++)
	{
		BuildTypes eBuild = (BuildTypes)iI;
		if(!pUnit->canBuild(pPlot, eBuild))
		{
			continue;
		}
		unsigned int uHash = Hash(pUnit->GetID(), pPlot->GetPlotIndex(), iI + 1);
		if(eBest == NO_BUILD || uHash < uBest)
		{
			eBest = eBuild;
			uBest = uHash;
		}
	}
	return eBest;
}

struct HashedPlot
{
	unsigned int m_uHash;
	CvPlot* m_pPlot;
	bool operator<(const HashedPlot& kOther) const
	{
		return m_uHash < kOther.m_uHash;
	}
};

bool MoveTo(CvUnit* pUnit, std::vector<HashedPlot>& aTargets, CvPlot*& pTarget)
{
	std::sort(aTargets.begin(), aTargets.end());
	for(size_t i = 0; i < aTargets.size(); i++)
	{
		if(aTargets[i].m_pPlot == pUnit->plot() || pUnit->GeneratePath(aTargets[i].m_pPlot))
		{
			pTarget = aTargets[i].m_pPlot;
			if(pTarget != pUnit->plot())
			{
				pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), pTarget->getX(), pTarget->getY());
			}
			return true;
		}
	}
	return false;
}
}

bool HumanizedEconomy::IsActive(const CvPlayer& kPlayer)
{
	return !kPlayer.isHuman() && !kPlayer.isMinorCiv() && !kPlayer.isBarbarian();
}

void HumanizedEconomy::ChooseProduction(CvCity* pCity)
{
	std::vector<CvCityBuildable> aChoices;
	CvCityBuildable kBuildable;
	kBuildable.m_iTurnsToConstruct = 0;
	kBuildable.m_eBuildableType = CITY_BUILDABLE_UNIT;
	for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		if(pCity->canTrain((UnitTypes)iI))
		{
			kBuildable.m_iIndex = iI;
			aChoices.push_back(kBuildable);
		}
	}
	kBuildable.m_eBuildableType = CITY_BUILDABLE_BUILDING;
	for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		if(pCity->canConstruct((BuildingTypes)iI))
		{
			kBuildable.m_iIndex = iI;
			aChoices.push_back(kBuildable);
		}
	}
	kBuildable.m_eBuildableType = CITY_BUILDABLE_PROJECT;
	for(int iI = 0; iI < GC.getNumProjectInfos(); iI++)
	{
		if(pCity->canCreate((ProjectTypes)iI))
		{
			kBuildable.m_iIndex = iI;
			aChoices.push_back(kBuildable);
		}
	}
	kBuildable.m_eBuildableType = CITY_BUILDABLE_PROCESS;
	for(int iI = 0; iI < GC.getNumProcessInfos(); iI++)
	{
		if(pCity->canMaintain((ProcessTypes)iI))
		{
			kBuildable.m_iIndex = iI;
			aChoices.push_back(kBuildable);
		}
	}
	if(aChoices.empty())
	{
		return;
	}

	CvCityBuildable kChoice = aChoices[Rand((int)aChoices.size(), "HumanizedEconomy production")];
	pCity->GetCityStrategyAI()->LogCityProduction(kChoice, false);
	switch(kChoice.m_eBuildableType)
	{
	case CITY_BUILDABLE_UNIT:
	{
		CvUnitEntry* pkUnitInfo = GC.getUnitInfo((UnitTypes)kChoice.m_iIndex);
		if(pkUnitInfo)
		{
			pCity->pushOrder(ORDER_TRAIN, kChoice.m_iIndex, pkUnitInfo->GetDefaultUnitAIType(), false, true, false, false);
		}
		break;
	}
	case CITY_BUILDABLE_BUILDING:
		pCity->pushOrder(ORDER_CONSTRUCT, kChoice.m_iIndex, -1, false, true, false, false);
		break;
	case CITY_BUILDABLE_PROJECT:
		pCity->pushOrder(ORDER_CREATE, kChoice.m_iIndex, -1, false, true, false, false);
		break;
	case CITY_BUILDABLE_PROCESS:
		pCity->pushOrder(ORDER_MAINTAIN, kChoice.m_iIndex, -1, false, true, false, false);
		break;
	default:
		break;
	}
}

TechTypes HumanizedEconomy::ChooseResearch(CvPlayer& kPlayer, bool bFreeTech)
{
	std::vector<int> aChoices;
	for(int iI = 0; iI < GC.getNumTechInfos(); iI++)
	{
		TechTypes eTech = (TechTypes)iI;
		if(bFreeTech ? kPlayer.GetPlayerTechs()->CanResearchForFree(eTech) : kPlayer.GetPlayerTechs()->CanResearch(eTech))
		{
			aChoices.push_back(iI);
		}
	}
	if(aChoices.empty())
	{
		return NO_TECH;
	}

	TechTypes eTech = (TechTypes)aChoices[Rand((int)aChoices.size(), "HumanizedEconomy tech")];
	Log(kPlayer, bFreeTech ? "free tech" : "tech", GC.getTechInfo(eTech)->GetType(), "");
	return eTech;
}

int HumanizedEconomy::ChoosePolicy(CvPlayer& kPlayer)
{
	CvPlayerPolicies* pPolicies = kPlayer.GetPlayerPolicies();
	int iNumBranches = GC.getNumPolicyBranchInfos();
	bool bMustChooseTenet = kPlayer.GetNumFreeTenets() > 0;
	std::vector<int> aChoices;
	for(int iI = 0; iI < GC.getNumPolicyInfos(); iI++)
	{
		CvPolicyEntry* pkPolicy = GC.getPolicyInfo((PolicyTypes)iI);
		if(pkPolicy && pPolicies->CanAdoptPolicy((PolicyTypes)iI) && (!bMustChooseTenet || pkPolicy->GetLevel() > 0))
		{
			aChoices.push_back(iNumBranches + iI);
		}
	}
	if(!bMustChooseTenet)
	{
		for(int iI = 0; iI < iNumBranches; iI++)
		{
			PolicyBranchTypes eBranch = (PolicyBranchTypes)iI;
			if(pPolicies->CanUnlockPolicyBranch(eBranch) && !pPolicies->IsPolicyBranchUnlocked(eBranch))
			{
				aChoices.push_back(iI);
			}
		}
	}
	if(aChoices.empty())
	{
		return NO_POLICY;
	}

	int iChoice = aChoices[Rand((int)aChoices.size(), "HumanizedEconomy policy")];
	if(iChoice < iNumBranches)
	{
		Log(kPlayer, "branch", GC.getPolicyBranchInfo((PolicyBranchTypes)iChoice)->GetType(), "");
	}
	else
	{
		Log(kPlayer, "policy", GC.getPolicyInfo((PolicyTypes)(iChoice - iNumBranches))->GetType(), "");
	}
	return iChoice;
}

void HumanizedEconomy::ChooseIdeology(CvPlayer& kPlayer)
{
	PolicyBranchTypes aeBranches[3] =
	{
		(PolicyBranchTypes)GC.getPOLICY_BRANCH_FREEDOM(),
		(PolicyBranchTypes)GC.getPOLICY_BRANCH_AUTOCRACY(),
		(PolicyBranchTypes)GC.getPOLICY_BRANCH_ORDER()
	};
	for(int iI = 0; iI < 3; iI++)
	{
		if(aeBranches[iI] == NO_POLICY_BRANCH_TYPE)
		{
			return;
		}
	}

	PolicyBranchTypes eBranch = aeBranches[Rand(3, "HumanizedEconomy ideology")];
	kPlayer.GetPlayerPolicies()->SetPolicyBranchUnlocked(eBranch, true, false);
	Log(kPlayer, "ideology", GC.getPolicyBranchInfo(eBranch)->GetType(), "");
}

bool HumanizedEconomy::AddCitizen(CvCity* pCity)
{
	CvCityCitizens* pCitizens = pCity->GetCityCitizens();
	if(pCitizens->GetNumUnassignedCitizens() == 0)
	{
		return false;
	}

	std::vector<CvPlot*> aPlots;
	for(int iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pPlot = pCitizens->GetCityPlotFromIndex(iI);
		if(pPlot && !pCitizens->IsWorkingPlot(pPlot) && pCitizens->IsCanWork(pPlot))
		{
			aPlots.push_back(pPlot);
		}
	}
	std::vector<BuildingTypes> aBuildings;
	for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		BuildingTypes eBuilding = (BuildingTypes)iI;
		if(pCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0 && pCitizens->IsCanAddSpecialistToBuilding(eBuilding))
		{
			aBuildings.push_back(eBuilding);
		}
	}

	int iTotal = (int)(aPlots.size() + aBuildings.size());
	if(iTotal == 0)
	{
		pCitizens->ChangeNumDefaultSpecialists(1);
		return false;
	}

	int iRoll = Rand(iTotal, "HumanizedEconomy citizen");
	if(iRoll < (int)aPlots.size())
	{
		pCitizens->SetWorkingPlot(aPlots[iRoll], true);
	}
	else
	{
		pCitizens->DoAddSpecialistToBuilding(aBuildings[iRoll - (int)aPlots.size()], false);
	}
	return true;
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

	std::vector<CvPlot*> aPlots;
	for(int iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pPlot = pCitizens->GetCityPlotFromIndex(iI);
		if(pPlot && pPlot != pCity->plot() && pCitizens->IsWorkingPlot(pPlot))
		{
			aPlots.push_back(pPlot);
		}
	}
	if(!aPlots.empty())
	{
		CvPlot* pPlot = aPlots[Rand((int)aPlots.size(), "HumanizedEconomy citizen off")];
		pCitizens->SetWorkingPlot(pPlot, false);
		if(bRemoveForcedStatus && pCitizens->IsForcedWorkingPlot(pPlot))
		{
			pCitizens->SetForcedWorkingPlot(pPlot, false);
		}
		return true;
	}

	return pCitizens->DoRemoveWorstSpecialist(eDontChangeSpecialist);
}

bool HumanizedEconomy::MoveWorker(CvUnit* pUnit)
{
	CvPlayer& kPlayer = GET_PLAYER(pUnit->getOwner());
	CvPlot* pHere = pUnit->plot();
	if(pHere->getOwner() == kPlayer.GetID())
	{
		BuildTypes eBuild = PickBuild(pUnit, pHere);
		if(eBuild != NO_BUILD)
		{
			pUnit->PushMission(CvTypes::getMISSION_BUILD(), eBuild);
			return true;
		}
	}

	std::vector<HashedPlot> aTargets;
	int iLoop = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		for(int iI = 0; iI < NUM_CITY_PLOTS; iI++)
		{
			CvPlot* pPlot = pLoopCity->GetCityCitizens()->GetCityPlotFromIndex(iI);
			if(pPlot && pPlot->getOwner() == kPlayer.GetID() && PickBuild(pUnit, pPlot) != NO_BUILD)
			{
				HashedPlot kTarget;
				kTarget.m_uHash = Hash(pUnit->GetID(), pPlot->GetPlotIndex(), 0);
				kTarget.m_pPlot = pPlot;
				aTargets.push_back(kTarget);
			}
		}
	}

	CvPlot* pTarget = NULL;
	if(!MoveTo(pUnit, aTargets, pTarget))
	{
		pUnit->PushMission(CvTypes::getMISSION_SKIP());
		pUnit->finishMoves();
		return true;
	}
	if(pUnit->plot() == pTarget && pUnit->canMove())
	{
		BuildTypes eBuild = PickBuild(pUnit, pTarget);
		if(eBuild != NO_BUILD)
		{
			pUnit->PushMission(CvTypes::getMISSION_BUILD(), eBuild);
		}
	}
	return true;
}

bool HumanizedEconomy::MoveSettler(CvUnit* pUnit)
{
	CvPlayer& kPlayer = GET_PLAYER(pUnit->getOwner());
	CvCity* pCapital = kPlayer.getCapitalCity();
	if(pCapital == NULL)
	{
		if(pUnit->canFound(pUnit->plot()))
		{
			pUnit->PushMission(CvTypes::getMISSION_FOUND());
			return true;
		}
	}

	CvPlot* pCenter = pCapital ? pCapital->plot() : pUnit->plot();
	std::vector<HashedPlot> aTargets;
	for(int iDX = -SETTLE_RANGE; iDX <= SETTLE_RANGE; iDX++)
	{
		for(int iDY = -SETTLE_RANGE; iDY <= SETTLE_RANGE; iDY++)
		{
			CvPlot* pPlot = plotXYWithRangeCheck(pCenter->getX(), pCenter->getY(), iDX, iDY, SETTLE_RANGE);
			if(pPlot && pUnit->canFound(pPlot))
			{
				HashedPlot kTarget;
				kTarget.m_uHash = Hash(pUnit->GetID(), pPlot->GetPlotIndex(), 1);
				kTarget.m_pPlot = pPlot;
				aTargets.push_back(kTarget);
			}
		}
	}

	CvPlot* pTarget = NULL;
	if(!MoveTo(pUnit, aTargets, pTarget))
	{
		pUnit->PushMission(CvTypes::getMISSION_SKIP());
		pUnit->finishMoves();
		return true;
	}
	if(pUnit->plot() == pTarget && pUnit->canMove() && pUnit->canFound(pTarget))
	{
		pUnit->PushMission(CvTypes::getMISSION_FOUND());
	}
	return true;
}

void HumanizedEconomy::DoPurchases(CvPlayer& kPlayer)
{
	std::vector<CvCity*> aCities;
	int iLoop = 0;
	for(CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		aCities.push_back(pLoopCity);
	}
	if(aCities.empty())
	{
		return;
	}

	if(Rand(PURCHASE_ODDS, "HumanizedEconomy buy roll") == 0)
	{
		CvCity* pCity = aCities[Rand((int)aCities.size(), "HumanizedEconomy buy city")];
		std::vector<int> aChoices;
		for(int iI = 0; iI < GC.getNumUnitInfos(); iI++)
		{
			if(pCity->IsCanPurchase(true, true, (UnitTypes)iI, NO_BUILDING, NO_PROJECT, YIELD_GOLD))
			{
				aChoices.push_back(iI);
			}
		}
		int iNumUnits = (int)aChoices.size();
		for(int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
		{
			if(pCity->IsCanPurchase(true, true, NO_UNIT, (BuildingTypes)iI, NO_PROJECT, YIELD_GOLD))
			{
				aChoices.push_back(iI);
			}
		}
		if(!aChoices.empty())
		{
			int iRoll = Rand((int)aChoices.size(), "HumanizedEconomy buy item");
			if(iRoll < iNumUnits)
			{
				Log(kPlayer, "buy unit", GC.getUnitInfo((UnitTypes)aChoices[iRoll])->GetType(), pCity->getName().c_str());
				pCity->Purchase((UnitTypes)aChoices[iRoll], NO_BUILDING, NO_PROJECT, YIELD_GOLD);
			}
			else
			{
				Log(kPlayer, "buy building", GC.getBuildingInfo((BuildingTypes)aChoices[iRoll])->GetType(), pCity->getName().c_str());
				pCity->Purchase(NO_UNIT, (BuildingTypes)aChoices[iRoll], NO_PROJECT, YIELD_GOLD);
			}
		}
	}

	if(Rand(PURCHASE_ODDS, "HumanizedEconomy plot roll") == 0)
	{
		CvCity* pCity = aCities[Rand((int)aCities.size(), "HumanizedEconomy plot city")];
		std::vector<CvPlot*> aPlots;
		for(int iI = 0; iI < NUM_CITY_PLOTS; iI++)
		{
			CvPlot* pPlot = pCity->GetCityCitizens()->GetCityPlotFromIndex(iI);
			if(pPlot && pCity->CanBuyPlot(pPlot->getX(), pPlot->getY()))
			{
				aPlots.push_back(pPlot);
			}
		}
		if(!aPlots.empty())
		{
			CvPlot* pPlot = aPlots[Rand((int)aPlots.size(), "HumanizedEconomy plot")];
			CvString strWhere;
			strWhere.Format("%s %d:%d", pCity->getName().c_str(), pPlot->getX(), pPlot->getY());
			Log(kPlayer, "buy plot", "", strWhere.c_str());
			pCity->BuyPlot(pPlot->getX(), pPlot->getY());
		}
	}
}
