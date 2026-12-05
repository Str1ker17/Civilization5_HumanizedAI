#pragma once

#ifndef HUMANIZED_TACTICS_H
#define HUMANIZED_TACTICS_H

class CvPlayerAI;

namespace HumanizedTactics
{
bool Update(CvPlayerAI& kPlayer);
int WoundedPercent();
}

#endif
