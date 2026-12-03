#include "HostPCH.h"
#include "HostNet.h"

void HLog(const char* szFormat, ...);

struct HostNetMessage
{
	HostNetType eType;
	int a[9];
	std::string s;
};

static ICvGameContext1* s_pContext = NULL;
static ICvNetMessageHandler1* s_pNet1 = NULL;
static ICvNetMessageHandler2* s_pNet2 = NULL;
static ICvNetMessageHandler3* s_pNet3 = NULL;
static std::vector<HostNetMessage> s_queue;
static int s_aiCount[NUM_NET_TYPES];

static const char* s_aszNames[NUM_NET_TYPES] =
{
	"PlayerOption", "FoundPantheon", "FoundReligion", "EnhanceReligion", "MoveSpy", "StageCoup", "FaithPurchase",
	"PushMission", "AutoMission", "DoCommand", "PushOrder", "PopOrder", "SwapOrder", "Purchase", "DoTask", "Research",
	"ChangeWar", "IgnoreWarning", "MinorNoUnitSpawning", "LiberateMinor", "UpdatePolicies", "DiploVote", "Launch",
	"AdvancedStart", "BarbarianRansom", "GiftUnit", "ReturnCivilian", "UpdateCityCitizens", "SellBuilding", "RenameCity",
	"RenameUnit", "SwapUnits", "CityBuyPlot", "MinorPledge", "MinorGiftGold", "MinorGiftTile", "MinorBullyGold",
	"MinorBullyUnit", "MinorBuyout", "GreatPersonChoice", "MayaBonusChoice", "FaithGreatPersonChoice", "CityAIFocus",
	"CityAvoidGrowth", "DiploFromUI", "GoodyChoice", "SwappableGreatWork", "SwapGreatWorks", "MoveGreatWorks",
	"LeagueVoteEnact", "LeagueVoteRepeal", "LeagueVoteAbstain", "LeagueProposeEnact", "LeagueProposeRepeal",
	"LeagueEditName", "ChangeIdeology"
};

void HostNetInit(ICvGameContext1* pContext)
{
	s_pContext = pContext;
	s_pNet1 = pContext->GetNetMessageHandler();
	s_pNet2 = s_pNet1 ? s_pNet1->QueryInterface<ICvNetMessageHandler2>() : NULL;
	s_pNet3 = s_pNet1 ? s_pNet1->QueryInterface<ICvNetMessageHandler3>() : NULL;
}

void HostNetQueue(HostNetType eType, int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8, const char* s)
{
	HostNetMessage m;
	m.eType = eType;
	m.a[0] = a0;
	m.a[1] = a1;
	m.a[2] = a2;
	m.a[3] = a3;
	m.a[4] = a4;
	m.a[5] = a5;
	m.a[6] = a6;
	m.a[7] = a7;
	m.a[8] = a8;
	if(s)
		m.s = s;
	s_queue.push_back(m);
	s_aiCount[eType]++;
}

#define P(i) ((PlayerTypes)m.a[i])
#define B(i) (m.a[i] != 0)

static void Deliver(const HostNetMessage& m)
{
	ICvNetMessageHandler1* n1 = s_pNet1;
	ICvNetMessageHandler2* n2 = s_pNet2;
	ICvNetMessageHandler3* n3 = s_pNet3;
	const int* a = m.a;
	switch(m.eType)
	{
	case NET_PLAYER_OPTION: n1->ResponsePlayerOption(P(0), (PlayerOptionTypes)a[1], B(2)); break;
	case NET_FOUND_PANTHEON: n2->ResponseFoundPantheon(P(0), (BeliefTypes)a[1]); break;
	case NET_FOUND_RELIGION: n2->ResponseFoundReligion(P(0), (ReligionTypes)a[1], m.s.c_str(), (BeliefTypes)a[2], (BeliefTypes)a[3], (BeliefTypes)a[4], (BeliefTypes)a[5], a[6], a[7]); break;
	case NET_ENHANCE_RELIGION: n2->ResponseEnhanceReligion(P(0), (ReligionTypes)a[1], m.s.c_str(), (BeliefTypes)a[2], (BeliefTypes)a[3], a[4], a[5]); break;
	case NET_MOVE_SPY: n2->ResponseMoveSpy(P(0), a[1], a[2], a[3], B(4)); break;
	case NET_STAGE_COUP: n2->ResponseStageCoup(P(0), a[1]); break;
	case NET_FAITH_PURCHASE: n2->ResponseFaithPurchase(P(0), (FaithPurchaseTypes)a[1], a[2]); break;
	case NET_PUSH_MISSION: n1->ResponsePushMission(P(0), a[1], (MissionTypes)a[2], a[3], a[4], a[5], B(6)); break;
	case NET_AUTO_MISSION: n1->ResponseAutoMission(P(0), a[1]); break;
	case NET_DO_COMMAND: n1->ResponseDoCommand(P(0), a[1], (CommandTypes)a[2], a[3], a[4], B(5)); break;
	case NET_PUSH_ORDER: n1->ResponseCityPushOrder(P(0), a[1], (OrderTypes)a[2], a[3], B(4), B(5), B(6)); break;
	case NET_POP_ORDER: n1->ResponseCityPopOrder(P(0), a[1], a[2]); break;
	case NET_SWAP_ORDER: n1->ResponseCitySwapOrder(P(0), a[1], a[2]); break;
	case NET_PURCHASE:
		if(a[5] == -999)
			n1->ResponseCityPurchase(P(0), a[1], (UnitTypes)a[2], (BuildingTypes)a[3], (ProjectTypes)a[4]);
		else
			n2->ResponseCityPurchase(P(0), a[1], (UnitTypes)a[2], (BuildingTypes)a[3], (ProjectTypes)a[4], a[5]);
		break;
	case NET_DO_TASK: n1->ResponseCityDoTask(P(0), a[1], (TaskTypes)a[2], a[3], a[4], B(5), B(6), B(7), B(8)); break;
	case NET_RESEARCH: n2->ResponseResearch(P(0), (TechTypes)a[1], a[2], P(3), B(4)); break;
	case NET_CHANGE_WAR: n1->ResponseChangeWar(P(0), (TeamTypes)a[1], B(2)); break;
	case NET_IGNORE_WARNING: n3->ResponseIgnoreWarning(P(0), (TeamTypes)a[1]); break;
	case NET_MINOR_NO_UNIT_SPAWNING: n1->ResponseMinorNoUnitSpawning(P(0), P(1), B(2)); break;
	case NET_LIBERATE_MINOR: n1->ResponseLiberatePlayer(P(0), P(1), a[2]); break;
	case NET_UPDATE_POLICIES: n1->ResponseUpdatePolicies(P(0), B(1), a[2], B(3)); break;
	case NET_DIPLO_VOTE: n1->ResponseDiploVote(P(0), P(1)); break;
	case NET_LAUNCH: n1->ResponseLaunchSpaceship(P(0), (VictoryTypes)a[1]); break;
	case NET_ADVANCED_START: n1->ResponseAdvancedStartAction(P(0), (AdvancedStartActionTypes)a[1], a[2], a[3], a[4], B(5)); break;
	case NET_BARBARIAN_RANSOM: n1->ResponseBarbarianRansom(P(0), a[1], a[2]); break;
	case NET_GIFT_UNIT: n1->ResponseGiftUnit(P(0), P(1), a[2]); break;
	case NET_RETURN_CIVILIAN: n1->ResponseReturnCivilian(P(0), P(1), a[2], B(3)); break;
	case NET_UPDATE_CITY_CITIZENS: n1->ResponseUpdateCityCitizens(P(0), a[1]); break;
	case NET_SELL_BUILDING: n1->ResponseSellBuilding(P(0), a[1], (BuildingTypes)a[2]); break;
	case NET_RENAME_CITY: n1->ResponseRenameCity(P(0), a[1], m.s.c_str()); break;
	case NET_RENAME_UNIT: n1->ResponseRenameUnit(P(0), a[1], m.s.c_str()); break;
	case NET_SWAP_UNITS: n1->ResponseSwapUnits(P(0), a[1], (MissionTypes)a[2], a[3], a[4], a[5], B(6)); break;
	case NET_CITY_BUY_PLOT: n1->ResponseCityBuyPlot(P(0), a[1], a[2], a[3]); break;
	case NET_MINOR_PLEDGE: n2->ResponsePledgeMinorProtection(P(0), P(1), B(2), B(3)); break;
	case NET_MINOR_GIFT_GOLD: n1->ResponseMinorCivGiftGold(P(0), P(1), a[2]); break;
	case NET_MINOR_GIFT_TILE: n2->ResponseMinorCivGiftTileImprovement(P(0), P(1), a[2], a[3]); break;
	case NET_MINOR_BULLY_GOLD: n2->ResponseMinorCivBullyGold(P(0), P(1), a[2]); break;
	case NET_MINOR_BULLY_UNIT: n2->ResponseMinorCivBullyUnit(P(0), P(1), (UnitTypes)a[2]); break;
	case NET_MINOR_BUYOUT: n2->ResponseMinorCivBuyout(P(0), P(1)); break;
	case NET_GREAT_PERSON_CHOICE: n1->ResponseGreatPersonChoice(P(0), (UnitTypes)a[1]); break;
	case NET_MAYA_BONUS_CHOICE: n2->ResponseMayaBonusChoice(P(0), (UnitTypes)a[1]); break;
	case NET_FAITH_GREAT_PERSON_CHOICE: n2->ResponseFaithGreatPersonChoice(P(0), (UnitTypes)a[1]); break;
	case NET_CITY_AI_FOCUS: n1->ResponseSetCityAIFocus(P(0), a[1], (CityAIFocusTypes)a[2]); break;
	case NET_CITY_AVOID_GROWTH: n1->ResponseSetCityAvoidGrowth(P(0), a[1], B(2)); break;
	case NET_DIPLO_FROM_UI: n1->ResponseDiplomacyFromUI(P(0), P(1), (FromUIDiploEventTypes)a[2], a[3], a[4]); break;
	case NET_GOODY_CHOICE: n3->ResponseGoodyChoice(P(0), a[1], a[2], (GoodyTypes)a[3], a[4]); break;
	case NET_SWAPPABLE_GREAT_WORK: n3->ResponseSetSwappableGreatWork(P(0), a[1], a[2]); break;
	case NET_SWAP_GREAT_WORKS: n3->ResponseSwapGreatWorks(P(0), a[1], P(2), a[3]); break;
	case NET_MOVE_GREAT_WORKS: n3->ResponseMoveGreatWorks(P(0), a[1], a[2], a[3], a[4], a[5], a[6]); break;
	case NET_LEAGUE_VOTE_ENACT: n3->ResponseLeagueVoteEnact((LeagueTypes)a[0], a[1], P(2), a[3], a[4]); break;
	case NET_LEAGUE_VOTE_REPEAL: n3->ResponseLeagueVoteRepeal((LeagueTypes)a[0], a[1], P(2), a[3], a[4]); break;
	case NET_LEAGUE_VOTE_ABSTAIN: n3->ResponseLeagueVoteAbstain((LeagueTypes)a[0], P(1), a[2]); break;
	case NET_LEAGUE_PROPOSE_ENACT: n3->ResponseLeagueProposeEnact((LeagueTypes)a[0], (ResolutionTypes)a[1], P(2), a[3]); break;
	case NET_LEAGUE_PROPOSE_REPEAL: n3->ResponseLeagueProposeRepeal((LeagueTypes)a[0], a[1], P(2)); break;
	case NET_LEAGUE_EDIT_NAME: n3->ResponseLeagueEditName((LeagueTypes)a[0], P(1), m.s.c_str()); break;
	case NET_CHANGE_IDEOLOGY: n3->ResponseChangeIdeology(P(0)); break;
	default: break;
	}
}

void HostNetDeliver()
{
	if(s_queue.empty())
		return;
	ICvNetworkSyncronization1* pSync = s_pContext->GetNetworkSyncronizer();
	if(pSync)
	{
		pSync->ClearCityDeltas();
		pSync->ClearRandomDeltas();
		pSync->ClearPlayerDeltas();
		pSync->ClearPlotDeltas();
		pSync->ClearUnitDeltas();
	}
	std::vector<HostNetMessage> queue;
	queue.swap(s_queue);
	for(size_t i = 0; i < queue.size(); i++)
		Deliver(queue[i]);
}

const char* HostNetName(int iType)
{
	return (iType >= 0 && iType < NUM_NET_TYPES) ? s_aszNames[iType] : NULL;
}

void HostNetReport()
{
	for(int i = 0; i < NUM_NET_TYPES; i++)
	{
		if(s_aiCount[i])
			HLog("net %8d %s\n", s_aiCount[i], s_aszNames[i]);
	}
}
