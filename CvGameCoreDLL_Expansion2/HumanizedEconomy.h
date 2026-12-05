#pragma once

#ifndef HUMANIZED_ECONOMY_H
#define HUMANIZED_ECONOMY_H

class CvCity;
class CvPlayer;
class CvUnit;

namespace HumanizedEconomy
{
bool IsSlotOption(const char* szOption, PlayerTypes ePlayer);
bool IsActive(const CvPlayer& kPlayer);
void ChooseProduction(CvCity* pCity);
TechTypes ChooseResearch(CvPlayer& kPlayer, bool bFreeTech);
long long ResearchLeft(CvPlayer& kPlayer, TechTypes eTech);
int ChoosePolicy(CvPlayer& kPlayer);
void ChooseIdeology(CvPlayer& kPlayer);
void DoCityTurn(CvCity* pCity);
bool AddCitizen(CvCity* pCity);
bool RemoveCitizen(CvCity* pCity, bool bRemoveForcedStatus, SpecialistTypes eDontChangeSpecialist, int iCurrentCityPopulation);
bool MoveWorker(CvUnit* pUnit);
bool MoveSettler(CvUnit* pUnit);
bool MoveGreatPerson(CvUnit* pUnit);
bool MoveGeneral(CvUnit* pUnit);
bool MoveArtist(CvUnit* pUnit);
BeliefTypes ChooseBelief(CvPlayer& kPlayer, const std::vector<BeliefTypes>& aeAvailable);
bool DoFaithPurchases(CvPlayer& kPlayer);
bool ChooseTradeRoute(CvUnit* pUnit, int& iOriginPlotIndex, int& iDestPlotIndex, TradeConnectionType& eConnectionType);
void DoPurchases(CvPlayer& kPlayer);
bool HasSettleSite(CvPlayer& kPlayer);
bool InSpaceRace(CvPlayer& kPlayer);
}

#endif
