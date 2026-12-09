#pragma once

#ifndef HUMANIZED_PLAN_H
#define HUMANIZED_PLAN_H

class CvCity;
class CvPlayer;
class CvPlot;
class FDataStream;

enum HumanizedVictory
{
	PLAN_VICTORY_SCIENCE,
	PLAN_VICTORY_DOMINATION,
	PLAN_VICTORY_CULTURE,
	PLAN_VICTORY_DIPLOMACY,
	NUM_PLAN_VICTORIES,
};

enum HumanizedPlanMode
{
	PLAN_MODE_DEVELOP,
	PLAN_MODE_EXPAND,
	PLAN_MODE_PREPARE,
	PLAN_MODE_CAMPAIGN,
	PLAN_MODE_CONSOLIDATE,
	PLAN_MODE_DEFEND,
	NUM_PLAN_MODES,
};

class CvHumanizedPlanState
{
public:
	CvHumanizedPlanState();
	void Reset();
	void Read(FDataStream& kStream);
	void Write(FDataStream& kStream) const;

	int m_iVictory;
	int m_iMode;
	int m_iModeTurn;
	int m_iTargetPlot;
	int m_iReadyTurn;
	int m_iGap;
	int m_iFailedPlot;
	int m_iFailedGap;
	int m_iFailedFall;
	int m_iLaunchFall;
	int m_iCapturedPlot;
	std::vector<int> m_aiOrderCity;
	std::vector<int> m_aiOrderUnit;
};

namespace HumanizedPlan
{
bool IsActive(const CvPlayer& kPlayer);
void DoTurn(CvPlayer& kPlayer);
HumanizedVictory Victory(const CvPlayer& kPlayer);
HumanizedPlanMode Mode(const CvPlayer& kPlayer);
const CvPlot* Target(const CvPlayer& kPlayer);
UnitTypes CityOrder(CvPlayer& kPlayer, CvCity* pCity);
void DoPurchases(CvPlayer& kPlayer);
int ArmyStrength(const CvPlayer& kViewer, const CvPlayer& kOther);
void NoteCampaignEnd(CvPlayer& kPlayer, const CvPlot* pTarget, bool bWon);
}

#endif
