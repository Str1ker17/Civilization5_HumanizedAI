#pragma once

#ifndef HUMANIZED_JOURNAL_H
#define HUMANIZED_JOURNAL_H

class FDataStream;
class CvDeal;
class CvCombatInfo;

namespace HumanizedJournal
{
enum CommandType
{
	HJC_ADVANCED_START_ACTION,
	HJC_AUTO_MISSION,
	HJC_BARBARIAN_RANSOM,
	HJC_CHANGE_WAR,
	HJC_IGNORE_WARNING,
	HJC_CITY_BUY_PLOT,
	HJC_CITY_DO_TASK,
	HJC_CITY_POP_ORDER,
	HJC_CITY_PURCHASE,
	HJC_CITY_PURCHASE_YIELD,
	HJC_CITY_PUSH_ORDER,
	HJC_CITY_SWAP_ORDER,
	HJC_CHOOSE_ELECTION,
	HJC_DESTROY_UNIT,
	HJC_DIPLOMACY_FROM_UI,
	HJC_DIPLO_VOTE,
	HJC_DO_COMMAND,
	HJC_EXTENDED_GAME,
	HJC_FOUND_PANTHEON,
	HJC_FOUND_RELIGION,
	HJC_ENHANCE_RELIGION,
	HJC_MOVE_SPY,
	HJC_STAGE_COUP,
	HJC_FAITH_PURCHASE,
	HJC_LEAGUE_VOTE_ENACT,
	HJC_LEAGUE_VOTE_REPEAL,
	HJC_LEAGUE_VOTE_ABSTAIN,
	HJC_LEAGUE_PROPOSE_ENACT,
	HJC_LEAGUE_PROPOSE_REPEAL,
	HJC_LEAGUE_EDIT_NAME,
	HJC_SET_SWAPPABLE_GREAT_WORK,
	HJC_SWAP_GREAT_WORKS,
	HJC_MOVE_GREAT_WORKS,
	HJC_CHANGE_IDEOLOGY,
	HJC_GIFT_UNIT,
	HJC_LAUNCH_SPACESHIP,
	HJC_LIBERATE_PLAYER,
	HJC_MINOR_BULLY_GOLD,
	HJC_MINOR_BULLY_UNIT,
	HJC_MINOR_GIFT_GOLD,
	HJC_MINOR_GIFT_TILE,
	HJC_MINOR_BUYOUT,
	HJC_MINOR_NO_UNIT_SPAWNING,
	HJC_PLAYER_DEAL_FINALIZED,
	HJC_PLAYER_OPTION,
	HJC_PLEDGE_MINOR_PROTECTION,
	HJC_PUSH_MISSION,
	HJC_GREAT_PERSON_CHOICE,
	HJC_MAYA_BONUS_CHOICE,
	HJC_FAITH_GREAT_PERSON_CHOICE,
	HJC_GOODY_CHOICE,
	HJC_ARCHAEOLOGY_CHOICE,
	HJC_IDEOLOGY_CHOICE,
	HJC_RENAME_CITY,
	HJC_RENAME_UNIT,
	HJC_RESEARCH,
	HJC_RESEARCH_STEAL,
	HJC_RETURN_CIVILIAN,
	HJC_SELL_BUILDING,
	HJC_SET_CITY_AI_FOCUS,
	HJC_SET_CITY_AVOID_GROWTH,
	HJC_SWAP_UNITS,
	HJC_UPDATE_CITY_CITIZENS,
	HJC_UPDATE_POLICIES,
	HJC_DEAL_PROPOSED,
	HJC_DEAL_FINALIZE,
	HJC_SET_TURN_ACTIVE,
	HJC_DISCONNECTED,
	HJC_RECONNECTED,
	HJC_DIPLO_REQUEST_COMPLETE,
	HJC_BUSY_UNIT_UPDATES,
	HJC_UNIT_DO_COMMAND,
	HJC_CHANGE_NUM_GAME_TURN_ACTIVE,
	HJC_SET_PAUSE_PLAYER,
	HJC_SET_LAST_TURN_AI_PROCESSED,
	HJC_SET_FORCE_ENDING_TURN,
	HJC_LUA_RAND,
	NUM_HJC
};

enum QueryType
{
	HJQ_CAN_ADVANCE_TURN,
	HJQ_TURN_COMPLETE,
	HJQ_TURN_ALL_COMPLETE,
	HJQ_TURN_ALL_COMPLETE_FROM_ALL,
	HJQ_AI_CIVS_PROCESSED,
	HJQ_SENT_TURN_COMPLETE,
	HJQ_DIPLO_ACTIVE,
	HJQ_CAN_END_TURN,
	HJQ_MP_AUTO_END_TURN,
	HJQ_TURN_UNREADY,
	NUM_HJQ
};

bool IsEnabled();
bool IsReplaying();
void Reset();
void Start(HandicapTypes eHandicap);
HandicapTypes InitHandicap(HandicapTypes eHandicap);
void Read(FDataStream& kStream);
void Write(FDataStream& kStream);
void TurnStart();

bool CanAdvanceTurn();
bool HasReceivedTurnComplete(PlayerTypes ePlayer);
bool HasReceivedTurnAllComplete(PlayerTypes ePlayer);
bool HasReceivedTurnAllCompleteFromAllPlayers();
bool AllAICivsProcessedThisTurn();
bool HasSentTurnComplete();
bool IsDiploActive();
bool CanEndTurn();
bool IsMPAutoEndTurnEnabled();
bool SendTurnUnready();
bool External(CommandType eType, int iValue);
void AutoSave(bool bInitial, bool bPostTurn = false);
void GameStarted();
bool& ProcessPlayerAutoMoves();
int LuaRand(int iKind, int iMax, const char* szLog);
void Event(int eType, PlayerTypes ePlayer, int a0 = 0, int a1 = 0, int a2 = 0, int a3 = 0, int a4 = 0, int a5 = 0);
void AiLog(PlayerTypes ePlayer, const char* szLine);
void Healed(PlayerTypes ePlayer, int iHP);
void Combat(const CvCombatInfo& kInfo);

bool DealProposed(const CvDeal& kDeal);

class UpdateScope
{
public:
	UpdateScope();
	~UpdateScope();
};

class CommandScope
{
public:
	CommandScope(CommandType eType, int a0 = 0, int a1 = 0, int a2 = 0, int a3 = 0, int a4 = 0, int a5 = 0, int a6 = 0, int a7 = 0, int a8 = 0, const char* szText = NULL);
	~CommandScope();
	bool Accepted() const
	{
		return m_bAccepted;
	}
private:
	bool m_bAccepted;
};
}

#define HUMANIZED_JOURNAL_COMMAND(...) HumanizedJournal::CommandScope kJournalCommand(__VA_ARGS__); if(!kJournalCommand.Accepted()) return

extern "C" unsigned int HumanizedJournalReplayBegin(const unsigned char* pData, unsigned int uiSize);
extern "C" unsigned int HumanizedJournalPreGame(unsigned char* pOut, unsigned int uiCapacity);
extern "C" unsigned int HumanizedJournalInitial(unsigned char* pOut, unsigned int uiCapacity, unsigned int* puiPreGame);
extern "C" int HumanizedJournalReplayState(int* piInfo);
extern "C" void HumanizedJournalReplayResume();
extern "C" unsigned int HumanizedJournalExport(unsigned char* pOut, unsigned int uiCapacity);
extern "C" int HumanizedJournalSnapshotWanted(int* piUpdate, int* piCall);

#endif
