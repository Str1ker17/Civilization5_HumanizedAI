#pragma once

#ifndef HUMANIZED_WAR_H
#define HUMANIZED_WAR_H

class CvBuildingEntry;
class CvCity;
class CvPlayer;
class CvPlot;
class CvUnit;
class FDataStream;

class CvHumanizedWarState
{
public:
	CvHumanizedWarState();
	void Reset();
	void Read(FDataStream& kStream);
	void Write(FDataStream& kStream) const;

	int m_iTargetPlot;
	int m_iEnemy;
	int m_iStage;
	int m_iRallyPlot;
	int m_iStartTurn;
	int m_iStageTurn;
	int m_iWon;
	int m_iLost;
	int m_iSeaRallyPlot;
	int m_iScoutTurn;
	int m_iWindowTech;
	int m_iWindowTurn;
	int m_iLastDistance;
	std::vector<int> m_aiUnits;
	int m_iSeenPlot;
	int m_iSeenOwner;
	std::vector<int> m_aiSeenUnits;
	std::vector<int> m_aiSeenAt;
};

enum HumanizedArmyRole
{
	ARMY_ROLE_MELEE,
	ARMY_ROLE_RANGED,
	ARMY_ROLE_SIEGE,
	NUM_ARMY_ROLES,
};

struct HumanizedSiege
{
	CvCity* pTarget;
	CvCity* pRally;
	CvCity* pSeaRally;
	bool bSea;
	bool bFeasible;
	bool bReadyNow;
	bool bWithSupply;
	int iApproach;
	int iVolley;
	int iFieldVolley;
	int iPositions;
	std::vector<int> aiShots;
	int iHeal;
	int iCityHP;
	int iIncoming;
	int iStrike;
	std::vector<int> aiGuardHP;
	std::vector<int> aiGuardHit;
	int iPool;
	int iCapture;
	int iFallTurns;
	int iHoldTurns;
	int iTravel;
	std::vector<int> aiUnits;
	std::vector<UnitTypes> aeMissing;
	std::vector<int> aiClose;
	int iClosePositions;
	int iNeedCapture;
	int iAccess;
};

struct HumanizedArmyPlan
{
	int iTarget;
	int iThreat;
	int iPower;
	int iUpkeepPercent;
	int iNavy;
	int iNavyRanged;
	int iNavyTarget;
	int iUpkeepCap;
	HumanizedArmyRole eRole;
};

namespace HumanizedWar
{
bool IsActive(const CvPlayer& kPlayer);
bool HasCampaigns(const CvPlayer& kPlayer);
int LandDefenders(const CvPlot* pPlot, PlayerTypes ePlayer);
HumanizedArmyPlan GetArmyPlan(CvPlayer& kPlayer);
UnitTypes BestUnitForRole(CvCity* pCity, HumanizedArmyRole eRole);
int CityThreat(const CvPlayer& kPlayer, const CvCity* pCity, int iRange);
int BuildingWarValue(CvCity* pCity, const CvBuildingEntry* pkBuilding);
void DoPurchases(CvPlayer& kPlayer);
void DoTurn(CvPlayer& kPlayer);
const CvPlot* CampaignGoal(const CvPlayer& kPlayer, const CvUnit* pUnit);
bool IsCampaignTarget(const CvPlayer& kPlayer, const CvPlot* pPlot);
bool FreeArmyUnit(const CvPlayer& kPlayer, const CvUnit* pUnit);
const CvPlot* CampaignTargetPlot(const CvPlayer& kPlayer);
bool IsAssault(const CvPlayer& kPlayer);
void EntryRing(const CvCity* pCity, const CvPlot* pFrom, std::vector<int>& aiRing);
int CityZone(const CvCity* pCity, TeamTypes eViewer);
int FallTurns(const CvPlayer& kPlayer, const CvCity* pCity, int iRange);
int AccessFallTurns(const CvPlayer& kPlayer, const CvCity* pCity, int iRange);
int PathTurns(CvUnit* pUnit, const CvPlot* pTarget, const CvPlot** ppStep);
UnitTypes ShipToBuild(CvPlayer& kPlayer, CvCity* pCity, const HumanizedArmyPlan& kPlan);
UnitTypes SeaScoutToBuild(CvPlayer& kPlayer, CvCity* pCity);
void ChooseConquest(CvPlayer& kPlayer, CvCity* pCity);
int Aggression(CvPlayer& kPlayer);
int TechWarValue(CvPlayer& kPlayer, TechTypes eTech);
TechTypes BeelineTech(CvPlayer& kPlayer);
bool NeedsLandScout(const CvPlayer& kPlayer);
void SiegeTargets(CvPlayer& kPlayer, bool bMotiveOnly, std::vector<CvCity*>& apTargets);
CvString TargetGaps(CvPlayer& kPlayer);
bool PrepareSiege(CvPlayer& kPlayer, CvCity* pTarget, HumanizedSiege& kSiege);
bool SuppliesNow(const CvCity* pCity, const HumanizedSiege& kSiege);
int SupplyTurns(CvCity* pCity, const HumanizedSiege& kSiege, UnitTypes eUnit, int& iTravel);
int TargetValue(const CvCity* pCity);
void Launch(CvPlayer& kPlayer, const HumanizedSiege& kSiege);
void AbortCampaign(CvPlayer& kPlayer, const char* szWhy);
}

#endif
