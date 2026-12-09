#pragma once

#ifndef HUMANIZED_EXPLORE_H
#define HUMANIZED_EXPLORE_H

class CvPlayer;
class CvPlayerAI;
class CvPlot;

namespace HumanizedTactics
{
class Danger;
}

namespace HumanizedExplore
{
bool Trespass(const CvPlayer& kPlayer, const CvPlot* pPlot);
void TurnStart(const CvPlayerAI& kPlayer);
void Update(CvPlayerAI& kPlayer, const HumanizedTactics::Danger& kDanger);
}

#endif
