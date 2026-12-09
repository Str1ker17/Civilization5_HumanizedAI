#pragma once

#ifndef HUMANIZED_TACTICS_H
#define HUMANIZED_TACTICS_H

class CvCity;
class CvPlayerAI;
class CvPlot;
class CvUnit;
class FDataStream;

struct HumanizedMemo
{
	int iOwner;
	int iUnit;
	int iType;
	int iPlot;
	int iDamage;
	int iTurn;
};

class CvHumanizedTacticsState
{
public:
	void Reset();
	void Read(FDataStream& kStream);
	void Write(FDataStream& kStream) const;

	std::vector<HumanizedMemo> m_aMemory;
};

namespace HumanizedTactics
{
class Danger
{
public:
	virtual ~Danger()
	{
	}
	virtual int Incoming(const CvUnit* pUnit, const CvPlot* pPlot) const = 0;
};

bool Update(CvPlayerAI& kPlayer);
int WoundedPercent();
int SafeFirePositions(CvPlayerAI& kPlayer, const CvCity* pCity, const CvUnit* pSample, const CvPlot* pFrom, const std::vector<int>& aiRing);
bool AvoidsFog(const CvUnit* pUnit, int iDestX, int iDestY, int iPathFlags);
int FogPathCost(const CvPlot* pToPlot, TeamTypes eTeam, bool bEndTurn);
void LogForecast(CvPlayerAI& kPlayer);
void Sweep(CvPlayerAI& kPlayer);
}

#endif
