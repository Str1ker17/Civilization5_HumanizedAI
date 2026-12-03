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
	int m_iStartPower;
	int m_iCooldown;
	int m_iWon;
	int m_iLost;
	int m_iMobilize;
	int m_iMobilizePlot;
	int m_iMobilizeTurn;
	int m_iMobilizeDomain;
	int m_iSeaRallyPlot;
	int m_iScoutTurn;
	int m_iFailedPlot;
	int m_iFailedTurn;
	std::vector<int> m_aiUnits;
};

enum HumanizedArmyRole
{
	ARMY_ROLE_MELEE,
	ARMY_ROLE_RANGED,
	ARMY_ROLE_SIEGE,
	NUM_ARMY_ROLES,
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
bool IsAssault(const CvPlayer& kPlayer);
int PathTurns(CvUnit* pUnit, const CvPlot* pTarget, const CvPlot** ppStep);
bool IsMobilizing(CvPlayer& kPlayer, const CvCity* pCity, bool bSea);
UnitTypes ShipToBuild(CvPlayer& kPlayer, CvCity* pCity, const HumanizedArmyPlan& kPlan);
UnitTypes SeaScoutToBuild(CvPlayer& kPlayer, CvCity* pCity);
void ChooseConquest(CvPlayer& kPlayer, CvCity* pCity);
int Aggression(CvPlayer& kPlayer);
int TechWarValue(CvPlayer& kPlayer, TechTypes eTech);
}

#endif
