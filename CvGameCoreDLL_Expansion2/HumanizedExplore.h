#pragma once

#ifndef HUMANIZED_EXPLORE_H
#define HUMANIZED_EXPLORE_H

class CvPlayerAI;

namespace HumanizedExplore
{
void TurnStart(const CvPlayerAI& kPlayer);
void Update(CvPlayerAI& kPlayer);
}

#endif
