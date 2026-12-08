#include "HostPCH.h"
#include "HostStubs.h"
#include "HostLua.h"
#include "HostExports.h"
#include "HostNet.h"
#include "HostSave.h"
#include "HostMemHook.h"
#include "HostSaveFile.h"

typedef ICvGameContext1* (*DllGetGameContextFn)();
typedef unsigned int (*JournalReplayBeginFn)(const unsigned char*, unsigned int);
typedef unsigned int (*JournalBytesFn)(unsigned char*, unsigned int);
typedef unsigned int (*JournalInitialFn)(unsigned char*, unsigned int, unsigned int*);
typedef int (*JournalReplayStateFn)(int*);
typedef void (*JournalReplayResumeFn)();
typedef int (*JournalSnapshotWantedFn)(int*, int*);

static FILE* g_pLog = NULL;
static std::map<std::string, int> g_stubCalls;
static ICvGameContext1* g_pContext = NULL;
static ICvGame1* g_pGame = NULL;
static ICvPreGame1* g_pPreGame = NULL;
static ICvGameDeals1* g_pDeals = NULL;
static unsigned int g_uiScratchDeal = 0;
static std::string g_strCacheDir;
static int g_iSentTurnComplete = 0;
static bool g_bInitialSaved = false;
static bool g_bAutoSaveSerialize = true;
static std::string g_strInitialSave;
static bool g_abTurnComplete[MAX_PLAYERS];
static int g_iDiploCountdown = 0;
static JournalSnapshotWantedFn g_pfnSnapshotWanted = NULL;
static bool g_bKeepAutoSaves = false;
static int g_iAutoSaveTurn = -1;
static int g_iAutoSaveIndex = 0;

void HLog(const char* szFormat, ...)
{
	va_list args;
	va_start(args, szFormat);
	vfprintf(g_pLog, szFormat, args);
	va_end(args);
	fflush(g_pLog);
}

void HStub(const char* szName)
{
	int& iCount = g_stubCalls[szName];
	if(iCount++ == 0)
		HLog("stub %s\n", szName);
}

static double Now()
{
	static LARGE_INTEGER s_freq;
	if(s_freq.QuadPart == 0)
		QueryPerformanceFrequency(&s_freq);
	LARGE_INTEGER t;
	QueryPerformanceCounter(&t);
	return (double)t.QuadPart / (double)s_freq.QuadPart;
}

static PlayerTypes ActivePlayer()
{
	return g_pGame ? g_pGame->GetActivePlayer() : (PlayerTypes)0;
}

class HostEngine : public HostEngineStub
{
public:
	void* DLLCALL QueryInterface(GUID guid)
	{
		if(guid == ICvUnknown::GetInterfaceId() || guid == ICvEngineUtility1::GetInterfaceId() ||
		        guid == ICvEngineUtility2::GetInterfaceId() || guid == ICvEngineUtility3::GetInterfaceId() ||
		        guid == ICvEngineUtility4::GetInterfaceId())
			return this;
		return NULL;
	}

	ICvEngineScriptSystem1* GetScriptSystem() { return HostLuaGetScriptSystem(); }
	void reset() {}
	void DoMapSetup(int) {}
	void DoTurn()
	{
		for(int i = 0; i < MAX_PLAYERS; i++)
			g_abTurnComplete[i] = false;
		g_iSentTurnComplete = 0;
	}
	bool IsHost() const { return true; }
	bool IsPlayerConnected(PlayerTypes) { return true; }
	Database::Connection* GetModsDatabase() { return NULL; }
	bool IsModActivated(const char*) { return false; }
	bool IsModActivated(const char*, int) { return false; }
	bool IsDLCValid(const GUID&) const { return true; }
	int getAssignedNetworkID(int) { return -1; }
	bool IsPitbossHost() const { return false; }
	void netMessageDebugLog(const std::string&) const {}
#define A ActivePlayer()
	void sendPlayerOption(PlayerOptionTypes e, bool v) { HostNetQueue(NET_PLAYER_OPTION, A, e, v); }
	void SendFoundPantheon(PlayerTypes p, BeliefTypes b) { HostNetQueue(NET_FOUND_PANTHEON, p, b); }
	void SendFoundReligion(PlayerTypes p, ReligionTypes r, const char* n, BeliefTypes b1, BeliefTypes b2, BeliefTypes b3, BeliefTypes b4, int x, int y) { HostNetQueue(NET_FOUND_RELIGION, p, r, b1, b2, b3, b4, x, y, 0, n); }
	void SendEnhanceReligion(PlayerTypes p, ReligionTypes r, const char* n, BeliefTypes b1, BeliefTypes b2, int x, int y) { HostNetQueue(NET_ENHANCE_RELIGION, p, r, b1, b2, x, y, 0, 0, 0, n); }
	void SendMoveSpy(PlayerTypes p, int i, int tp, int tc, bool d) { HostNetQueue(NET_MOVE_SPY, p, i, tp, tc, d); }
	void SendStageCoup(PlayerTypes p, int i) { HostNetQueue(NET_STAGE_COUP, p, i); }
	void SendFaithPurchase(PlayerTypes p, FaithPurchaseTypes t, int i) { HostNetQueue(NET_FAITH_PURCHASE, p, t, i); }
	void sendPushMission(int u, MissionTypes m, int d1, int d2, int f, bool sh) { HostNetQueue(NET_PUSH_MISSION, A, u, m, d1, d2, f, sh); }
	void sendAutoMission(int u) { HostNetQueue(NET_AUTO_MISSION, A, u); }
	void sendDoCommand(int u, CommandTypes c, int d1, int d2, bool alt) { HostNetQueue(NET_DO_COMMAND, A, u, c, d1, d2, alt); }
	void sendPushOrder(int c, OrderTypes o, int d, bool alt, bool sh, bool ctrl) { HostNetQueue(NET_PUSH_ORDER, A, c, o, d, alt, sh, ctrl); }
	void sendPopOrder(int c, int n) { HostNetQueue(NET_POP_ORDER, A, c, n); }
	void sendSwapOrder(int c, int n) { HostNetQueue(NET_SWAP_ORDER, A, c, n); }
	void sendPurchase(int c, UnitTypes u, BuildingTypes b, ProjectTypes pr) { HostNetQueue(NET_PURCHASE, A, c, u, b, pr, -999); }
	void sendPurchase(int c, UnitTypes u, BuildingTypes b, ProjectTypes pr, int y) { HostNetQueue(NET_PURCHASE, A, c, u, b, pr, y); }
	void sendDoTask(int c, TaskTypes t, int d1, int d2, bool o, bool alt, bool sh, bool ctrl) { HostNetQueue(NET_DO_TASK, A, c, t, d1, d2, o, alt, sh, ctrl); }
	void sendResearch(TechTypes t, int d, PlayerTypes st, bool sh) { HostNetQueue(NET_RESEARCH, A, t, d, st, sh); }
	void sendChangeWar(TeamTypes t, bool w) { HostNetQueue(NET_CHANGE_WAR, A, t, w); }
	void sendIgnoreWarning(TeamTypes t) { HostNetQueue(NET_IGNORE_WARNING, A, t); }
	void SendPledgeMinorProtection(PlayerTypes m, bool v) { HostNetQueue(NET_MINOR_PLEDGE, A, m, v, 0); }
	void SendMinorNoUnitSpawning(PlayerTypes m, bool v) { HostNetQueue(NET_MINOR_NO_UNIT_SPAWNING, A, m, v); }
	void SendLiberateMinor(PlayerTypes m, int c) { HostNetQueue(NET_LIBERATE_MINOR, A, m, c); }
	void sendUpdatePolicies(bool nb, int id, bool v) { HostNetQueue(NET_UPDATE_POLICIES, A, nb, id, v); }
	void SendDiploVote(PlayerTypes p) { HostNetQueue(NET_DIPLO_VOTE, A, p); }
	void sendLaunch(PlayerTypes p, VictoryTypes v) { HostNetQueue(NET_LAUNCH, p, v); }
	void sendAdvancedStartAction(AdvancedStartActionTypes act, PlayerTypes p, int x, int y, int d, bool add) { HostNetQueue(NET_ADVANCED_START, p, act, x, y, d, add); }
	void sendMinorCivQuestNoInterest(PlayerTypes, bool) {}
	void sendMinorCivQuestCompleted(PlayerTypes, bool) {}
	void sendMinorCivIntrusion(PlayerTypes, int) {}
	void sendMinorCivEnterTerritory(PlayerTypes) {}
	void sendBarbarianRansom(int o, int u) { HostNetQueue(NET_BARBARIAN_RANSOM, A, o, u); }
	void sendGiftUnit(PlayerTypes m, int u) { HostNetQueue(NET_GIFT_UNIT, A, m, u); }
	void sendReturnCivilian(bool r, PlayerTypes p, int u) { HostNetQueue(NET_RETURN_CIVILIAN, A, p, u, r); }
	void SendUpdateCityCitizens(int c) { HostNetQueue(NET_UPDATE_CITY_CITIZENS, A, c); }
	void SendSellBuilding(int c, BuildingTypes b) { HostNetQueue(NET_SELL_BUILDING, A, c, b); }
	void SendRenameCity(int c, CvString n) { HostNetQueue(NET_RENAME_CITY, A, c, 0, 0, 0, 0, 0, 0, 0, n.c_str()); }
	void SendRenameUnit(int u, CvString n) { HostNetQueue(NET_RENAME_UNIT, A, u, 0, 0, 0, 0, 0, 0, 0, n.c_str()); }
	void sendPlayerHurry(HurryTypes) {}
	void sendSwapUnits(int u, MissionTypes m, int d1, int d2, int f, bool sh) { HostNetQueue(NET_SWAP_UNITS, A, u, m, d1, d2, f, sh); }
	void sendCityBuyPlot(int c, int x, int y) { HostNetQueue(NET_CITY_BUY_PLOT, A, c, x, y); }
	void sendMinorPledgeProtection(PlayerTypes maj, PlayerTypes min, bool pr, bool br) { HostNetQueue(NET_MINOR_PLEDGE, maj, min, pr, br); }
	void sendMinorGiftGold(PlayerTypes min, int g) { HostNetQueue(NET_MINOR_GIFT_GOLD, A, min, g); }
	void sendMinorGiftTileImprovement(PlayerTypes maj, PlayerTypes min, int x, int y) { HostNetQueue(NET_MINOR_GIFT_TILE, maj, min, x, y); }
	void sendMinorBullyGold(PlayerTypes b, PlayerTypes min, int g) { HostNetQueue(NET_MINOR_BULLY_GOLD, b, min, g); }
	void sendMinorBullyUnit(PlayerTypes b, PlayerTypes min, UnitTypes u) { HostNetQueue(NET_MINOR_BULLY_UNIT, b, min, u); }
	void sendMinorBuyout(PlayerTypes maj, PlayerTypes min) { HostNetQueue(NET_MINOR_BUYOUT, maj, min); }
	void sendGreatPersonChoice(PlayerTypes p, UnitTypes u) { HostNetQueue(NET_GREAT_PERSON_CHOICE, p, u); }
	void sendMayaBonusChoice(PlayerTypes p, UnitTypes u) { HostNetQueue(NET_MAYA_BONUS_CHOICE, p, u); }
	void sendFaithGreatPersonChoice(PlayerTypes p, UnitTypes u) { HostNetQueue(NET_FAITH_GREAT_PERSON_CHOICE, p, u); }
	void sendSetCityAIFocus(int c, CityAIFocusTypes f) { HostNetQueue(NET_CITY_AI_FOCUS, A, c, f); }
	void sendSetCityAvoidGrowth(int c, bool a) { HostNetQueue(NET_CITY_AVOID_GROWTH, A, c, a); }
	void sendFromUIDiploEvent(PlayerTypes o, FromUIDiploEventTypes e, int a1, int a2) { HostNetQueue(NET_DIPLO_FROM_UI, A, o, e, a1, a2); }
	void sendGoodyChoice(PlayerTypes p, int x, int y, GoodyTypes g, int u) { HostNetQueue(NET_GOODY_CHOICE, p, x, y, g, u); }
	void sendSetSwappableGreatWork(PlayerTypes p, int c, int i) { HostNetQueue(NET_SWAPPABLE_GREAT_WORK, p, c, i); }
	void sendSwapGreatWorks(PlayerTypes p1, int w1, PlayerTypes p2, int w2) { HostNetQueue(NET_SWAP_GREAT_WORKS, p1, w1, p2, w2); }
	void sendMoveGreatWorks(PlayerTypes p, int c1, int b1, int w1, int c2, int b2, int w2) { HostNetQueue(NET_MOVE_GREAT_WORKS, p, c1, b1, w1, c2, b2, w2); }
	void SendLeagueVoteEnact(LeagueTypes l, int r, PlayerTypes v, int n, int c) { HostNetQueue(NET_LEAGUE_VOTE_ENACT, l, r, v, n, c); }
	void SendLeagueVoteRepeal(LeagueTypes l, int r, PlayerTypes v, int n, int c) { HostNetQueue(NET_LEAGUE_VOTE_REPEAL, l, r, v, n, c); }
	void SendLeagueVoteAbstain(LeagueTypes l, PlayerTypes v, int n) { HostNetQueue(NET_LEAGUE_VOTE_ABSTAIN, l, v, n); }
	void SendLeagueProposeEnact(LeagueTypes l, ResolutionTypes r, PlayerTypes p, int c) { HostNetQueue(NET_LEAGUE_PROPOSE_ENACT, l, r, p, c); }
	void SendLeagueProposeRepeal(LeagueTypes l, int r, PlayerTypes p) { HostNetQueue(NET_LEAGUE_PROPOSE_REPEAL, l, r, p); }
	void SendLeagueEditName(LeagueTypes l, PlayerTypes p, const char* n) { HostNetQueue(NET_LEAGUE_EDIT_NAME, l, p, 0, 0, 0, 0, 0, 0, 0, n); }
	void sendChangeIdeology() { HostNetQueue(NET_CHANGE_IDEOLOGY, A); }
	void sendUnitSyncCheck(PlayerTypes, int, FMemoryStream&, const std::vector<std::pair<std::string, std::string> >&) const {}
	void sendPlotSyncCheck(PlayerTypes, short, short, FMemoryStream&, const std::vector<std::pair<std::string, std::string> >&) const {}
	void sendCitySyncCheck(PlayerTypes, int, FMemoryStream&, const std::vector<std::pair<std::string, std::string> >&) const {}
	void sendRandomNumberGeneratorSyncCheck(PlayerTypes, ICvRandom1*) const {}
	void sendPlayerSyncCheck(PlayerTypes, FMemoryStream&, const std::vector<std::pair<std::string, std::string> >&) const {}
	void sendTurnReminder(PlayerTypes) {}
	void sendAutoMoves() {}
#undef A
	void sendTurnComplete()
	{
		PlayerTypes eActive = ActivePlayer();
		if(eActive >= 0 && eActive < MAX_PLAYERS)
			g_abTurnComplete[eActive] = true;
		g_iSentTurnComplete = 1;
	}
	bool HasSentTurnComplete() { return g_iSentTurnComplete != 0; }
	bool HasReceivedTurnComplete(PlayerTypes ePlayer) { return ePlayer >= 0 && ePlayer < MAX_PLAYERS && g_abTurnComplete[ePlayer]; }
	bool HasSentTurnAllComplete() { return false; }
	bool HasReceivedTurnAllComplete(PlayerTypes) { return false; }
	bool HasReceivedTurnAllCompleteFromAllPlayers() { return false; }
	bool sendTurnUnready()
	{
		PlayerTypes eActive = ActivePlayer();
		if(eActive >= 0 && eActive < MAX_PLAYERS)
			g_abTurnComplete[eActive] = false;
		g_iSentTurnComplete = 0;
		return true;
	}
	void sendPlayerInitialAIProcessed() const {}
	void hotJoinComplete() const {}
	bool allAIProcessedThisTurn() const { return true; }
	int getMillisecsPerTurn() { return 0; }
	float getSecsPerTurn() { return 0.0f; }
	int getTurnsPerSecond() { return 0; }
	int getTurnsPerMinute() { return 1; }
	bool CanAdvanceTurn() { return true; }
	void openSlot(PlayerTypes) {}
	void closeSlot(PlayerTypes) {}
	CvString getMapScriptName() { return g_pPreGame ? CvString(g_pPreGame->mapScriptName()) : CvString(); }
	bool getTransferredMap() { return false; }
	bool isWBMapScript() { return false; }
	bool isWBMapNoPlayers() { return false; }
	void stripSpecialCharacters(CvString&) {}
	void InitGlobals() {}
	void UninitGlobals() {}
	void SetDone(bool) {}
	bool GetDone() { return false; }
	bool GetAutorun() { return false; }
	int GetAudioTagIndex(const char*, int) { return -1; }
	bool altKey() { return false; }
	bool shiftKey() { return false; }
	bool ctrlKey() { return false; }
	void SaveGame(SaveGameTypes) {}
	void LoadGame() {}
	void AutoSave(bool bInitial, bool)
	{
		int iUpdate = 0;
		int iCall = 0;
		if(g_bKeepAutoSaves && !bInitial)
		{
			const int iTurn = g_pGame->GetGameTurn();
			g_iAutoSaveIndex = (iTurn == g_iAutoSaveTurn) ? g_iAutoSaveIndex + 1 : 0;
			g_iAutoSaveTurn = iTurn;
			char szAuto[64];
			sprintf_s(szAuto, "auto-%d-%d.Civ5Save", iTurn, g_iAutoSaveIndex);
			HostSaveFileWrite(szAuto, g_pContext, g_pGame, g_pPreGame);
		}
		if(g_pfnSnapshotWanted && g_pfnSnapshotWanted(&iUpdate, &iCall))
		{
			char szName[64];
			sprintf_s(szName, "snap-%d-%d.Civ5Save", iUpdate, iCall);
			HostSaveFileWrite(szName, g_pContext, g_pGame, g_pPreGame);
		}
		if(!bInitial || g_bInitialSaved || !g_bAutoSaveSerialize)
			return;
		g_bInitialSaved = true;
		if(!g_strInitialSave.empty())
		{
			HostSaveFileWrite(g_strInitialSave, g_pContext, g_pGame, g_pPreGame);
			return;
		}
		unsigned int uiBytes = HostSerializeGame(g_pContext, g_pGame, g_pPreGame);
		HLog("initial autosave serialized %u bytes\n", uiBytes);
	}
	bool saveReplay() { return false; }
	void QuickSave() {}
	void QuickLoad() {}
	bool getPlayerOption(PlayerOptionTypes eOption) { return eOption == (PlayerOptionTypes)-246858542 || eOption == (PlayerOptionTypes)-304873808; }
	const char* GetCacheFolderPath() { return g_strCacheDir.c_str(); }
	void GameplayEraChanged(PlayerTypes, EraTypes) {}
	void GameplayBridgeChanged(bool, unsigned char) {}
	void GameplayUnitCreated(ICvUnit1*) {}
	void GameplayUnitMoved(ICvUnit1*, const CvPlotIndexVector&) {}
	void GameplayUnitTeleported(ICvUnit1*, ICvPlot1*) {}
	void GameplayUnitDestroyed(ICvUnit1*) {}
	void GameplayUnitDestroyedInCombat(ICvUnit1*) {}
	void GameplayUnitSetDamage(ICvUnit1*, int, int) {}
	void GameplayUnitFortify(ICvUnit1*, bool) {}
	void GameplayUnitWork(ICvUnit1*, int) {}
	void GameplayUnitParadrop(ICvUnit1*) {}
	void GameplayUnitActivate(ICvUnit1*) {}
	void GameplayUnitEmbark(ICvUnit1*, bool) {}
	void GameplayUnitGarrison(ICvUnit1*, bool) {}
	void GameplayUnitShouldDimFlag(ICvUnit1*, bool) {}
	void GameplayUnitMarkThreatening(ICvUnit1*, bool) {}
	void GameplayUnitVisibility(ICvUnit1*, bool, bool, const float) {}
	uint GameplayUnitCombat(ICvCombatInfo1*) { return 0; }
	void GameplayCityCreated(ICvCity1*, EraTypes) {}
	void GameplayCityDestroyed(ICvCity1*, PlayerTypes) {}
	void GameplayCityCaptured(ICvCity1*, PlayerTypes) {}
	void GameplayCitySetDamage(ICvCity1*, int, int) {}
	void GameplayCityPopulationChanged(ICvCity1*, int) {}
	uint GameplayCityCombat(ICvCombatInfo1*) { return 0; }
	void GameplayUnitMissionEnd(ICvUnit1*) {}
	void GameplayUnitRebased(ICvUnit1*, ICvPlot1*, ICvPlot1*) {}
	void GameplayUnitResetAnimationState(ICvUnit1*) {}
	void GameplayTechAcquired(TeamTypes, TechTypes) {}
	void GameplayFeatureChanged(ICvPlot1*, FeatureTypes) {}
	void GameplayPlotStateChange(const ICvPlot1*, const ResourceTypes, const ImprovementTypes, const int, const RouteTypes, const int) {}
	void GameplayPlotIconStateChange(const ICvPlot1*, const ResourceTypes, const ImprovementTypes, const int) {}
	void GameplayNaturalWonderRevealed(ICvPlot1*) {}
	void GameplayWallCreated(ICvPlot1*) {}
	void GameplayDoFX(ICvPlot1*, int) {}
	void GameplayFOWChanged(int, int, int, bool) {}
	void GameplayYieldMightHaveChanged(ICvPlot1*) {}
	void NotifyAILeadersInGame() {}
	void NotifySpecificAILeaderInGame(PlayerTypes) {}
	void GameplayWarStateChanged(TeamTypes, TeamTypes, bool) {}
	void DoClearDiplomacyTradeTable() {}
	void GameplayDiplomacyAILeaderMessage(PlayerTypes, DiploUIStateTypes, const char*, LeaderheadAnimationTypes, int) { g_iDiploCountdown = 3; }
	void GameplayMetTeam(TeamTypes, TeamTypes) {}
	void NetMessageDebug(const std::string&) const {}
	void endTurnTimerLength(float) {}
	float endTurnTimerLength() const { return 0.0f; }
	void GameplayWonderCreated(PlayerTypes, ICvPlot1*, BuildingTypes, int) {}
	void GameplayWonderEdited(PlayerTypes, ICvPlot1*, BuildingTypes, int) {}
	void GameplayWonderRemoved(PlayerTypes, ICvPlot1*, BuildingTypes) {}
	void GameplaySpaceshipCreated(ICvPlot1*, int) {}
	void GameplaySpaceshipEdited(ICvPlot1*, int) {}
	void GameplaySpaceshipRemoved(ICvPlot1*) {}
	void GameplayWorldAnchor(GenericWorldAnchorTypes, bool, int, int, int) {}
	void GameplayMinimapUnitSelect(int, int) {}
	void GameplayMinimapNotification(int, int, int) {}
	void GameplayGoldenAgeStarted() {}
	void GameplayGoldenAgeEnded() {}
	void GameplayTurnChanged(int) {}
	void GameplayActivePlayerChanged(PlayerTypes) {}
	void PublishActivePlayer(PlayerTypes, PlayerTypes) {}
	void PublishNewGameTurn(int) {}
	void UnlockAchievement(EAchievement) {}
	bool IsAchievementUnlocked(EAchievement) const { return false; }
	bool GetSteamStat(ESteamStat, int32* pStat) const { if(pStat) *pStat = 0; return false; }
	bool SetSteamStat(ESteamStat, int32) { return true; }
	bool IncrementSteamStat(ESteamStat) { return true; }
	bool IncrementSteamStatAndUnlock(ESteamStat, int, EAchievement) { return true; }
	void SetAdvisorBadAttackInterrupt(bool) {}
	bool GetAdvisorBadAttackInterrupt(void) { return true; }
	void SetAdvisorCityAttackInterrupt(bool) {}
	bool GetAdvisorCityAttackInterrupt(void) { return true; }
	int GetTutorialLevel(void) { return 4; }
	void ReseatPlayer(PlayerTypes, bool) const {}
	bool IsNetPlayer(PlayerTypes) const { return false; }
	void SendGameDoTurnProcessed() const {}
	bool RecordVictoryInformation(int) { return false; }
	bool RecordLeaderboardScore(int) { return false; }
	bool TunerConnected() { return false; }
	bool TunerEverConnected() { return false; }
	void PublishEraChanges() {}
	void RecordGameCoreMessages(bool) {}
	bool IsProcessingGameCoreMessages() { return false; }
	void GetGameCoreLock() {}
	void ReleaseGameCoreLock() {}
	bool TryGameCoreLock() { return true; }
	bool HasGameCoreLock() { return true; }
	bool IsGameCoreThread() { return true; }
	bool IsGameCoreExecuting() { return true; }
	void TradeVisuals_NewRoute(int, int, TradeConnectionType, int, int*, int*) {}
	void TradeVisuals_UpdateRouteDirection(int, bool) {}
	void TradeVisuals_DestroyRoute(int, int) {}
	void TradeVisuals_ActivatePopupRoute(int) {}
	void TradeVisuals_DeactivatePopupRoute() {}
	void FlushTurnReminders() {}
	void BeginSendBundle() {}
	void EndSendBundle() {}
	bool IsPlayerKicked(int) { return false; }
	bool IsPlayerHotJoining(int) { return false; }
	bool allAICivsProcessedThisTurn() const { return true; }
	void SendAICivsProcessed() const {}
	bool HasReceivedAICivsProcessed(PlayerTypes) const { return true; }
	int GetNumAICivsProcessed() const { return 1; }
	void VerifyPlayerSlot(PlayerTypes) const {}
	bool ShouldValidateGameDatabase() const { return false; }
	bool DLLCALL GetEvaluatedMapScriptPath(const char* szPath, char* szEvaluatedPath, unsigned int uiSize) const
	{
		strncpy_s(szEvaluatedPath, uiSize, szPath, _TRUNCATE);
		return true;
	}

protected:
	void DLLCALL Destroy() {}
};

class HostUI : public HostUIStub
{
public:
	void* DLLCALL QueryInterface(GUID guid)
	{
		if(guid == ICvUnknown::GetInterfaceId() || guid == ICvUserInterface1::GetInterfaceId() || guid == ICvUserInterface2::GetInterfaceId())
			return this;
		return NULL;
	}
	void lookAtSelectionPlot(bool) {}
	ICvPlot1* getSelectionPlot() { return NULL; }
	ICvUnit1* GetHeadSelectedUnit() { return NULL; }
	ICvDeal1* GetScratchDeal() { return g_pDeals ? g_pDeals->GetDeal(g_uiScratchDeal) : NULL; }
	bool isPopupUp() { return false; }
	bool isPopupQueued() { return false; }
	bool isDiploOrPopupWaiting() { return false; }
	bool isDiploActive() { return false; }
	bool IsUnitSelected(PlayerTypes, int) { return false; }
	void selectUnit(ICvUnit1*, bool, bool, bool) {}
	void selectGroup(ICvUnit1*, bool, bool, bool) {}
	bool RemoveFromSelectionList(ICvUnit1*) { return false; }
	void makeSelectionListDirty() {}
	void ClearSelectionList() {}
	void InsertIntoSelectionList(ICvUnit1*, bool, bool, bool, bool, bool) {}
	int GetLengthSelectionList() { return 0; }
	void VisuallyDeselectUnit(ICvUnit1*) {}
	void selectCity(ICvCity1*, bool) {}
	void selectLookAtCity(bool) {}
	void addSelectedCity(ICvCity1*, bool) {}
	void clearSelectedCities() {}
	bool isCitySelected(ICvCity1*) { return false; }
	ICvCity1* getHeadSelectedCity() { return NULL; }
	bool isCitySelection() { return false; }
	uint AddMessage(uint, PlayerTypes, bool, int, const char*, LPCTSTR, InterfaceMessageTypes, LPCSTR, ColorTypes, int, int, bool, bool) { return 0; }
	uint AddUnitMessage(uint, const IDInfo&, PlayerTypes, bool, int, const char*, LPCTSTR, InterfaceMessageTypes, LPCSTR, ColorTypes, int, int, bool, bool) { return 0; }
	uint AddPlotMessage(uint, int, PlayerTypes, bool, int, const char*, LPCTSTR, InterfaceMessageTypes, LPCSTR, ColorTypes, int, int, bool, bool) { return 0; }
	uint AddCityMessage(uint, const IDInfo&, PlayerTypes, bool, int, const char*, LPCTSTR, InterfaceMessageTypes, LPCSTR, ColorTypes, int, int, bool, bool) { return 0; }
	void clearEventMessages() {}
	void AddPopup(const CvPopupInfo&) {}
	void AddPopupText(int, int, const char*, float) {}
	void PublishActivePlayerTurnStart() {}
	void PublishActivePlayerTurnEnd() {}
	void PublishRemotePlayerTurnEnd() {}
	void PublishPlayerTurnStatus(CvDLLInterfaceIFaceBase::TURN_STATUS_TYPE, PlayerTypes, const char*) {}
	void AddNotification(int, NotificationTypes, const char*, const char*, int, int, PlayerTypes, int, int) {}
	void RemoveNotification(int, PlayerTypes) {}
	void ActivateNotification(int, NotificationTypes, const char*, int, int, int, int, PlayerTypes) {}
	int getCycleSelectionCounter() { return 0; }
	void setCycleSelectionCounter(int) {}
	void changeCycleSelectionCounter(int) {}
	int getEndTurnCounter() { return 0; }
	void setEndTurnCounter(int) {}
	void changeEndTurnCounter(int) {}
	bool isCombatFocus() { return false; }
	void setCombatFocus(bool) {}
	bool isDirty(InterfaceDirtyBits) { return false; }
	void setDirty(InterfaceDirtyBits, bool) {}
	void makeInterfaceDirty() {}
	void lookAt(const ICvPlot1*, CameraLookAtTypes) {}
	bool isFocusedWidget() { return false; }
	bool isFocused() { return false; }
	bool isCityScreenUp() { return false; }
	void setNoSelectionListCycle(bool) {}
	bool canEndTurn() const { return false; }
	void UpdateEndTurn() {}
	void SetEndTurnBlockingChanged(EndTurnBlockingTypes, EndTurnBlockingTypes) {}
	void setInterfaceMode(InterfaceModeTypes) {}
	InterfaceModeTypes getInterfaceMode() { return INTERFACEMODE_SELECTION; }
	int GetInterfaceModeValue() { return 0; }
	void setCanEndTurn(bool) {}
	void updateEndTurnTimer(float) const {}
	bool waitingForRemotePlayers() const { return false; }
	bool isHasMovedUnit() { return false; }
	void setHasMovedUnit(bool) {}
	bool isForcePopup() { return false; }
	void setForcePopup(bool) {}
	bool isInAdvancedStart() const { return false; }
	void setInAdvancedStart(bool) {}
	void setBusy(bool) {}
	void UpdateCountryBorder(ICvPlot1*) {}
	void UpdateAllCountryBorders() {}
	void SetSpecificCityInfoDirty(ICvCity1*, CityUpdateTypes) {}
	void AddHexToUIRange(ICvPlot1*) {}
	void OpenEndGameMenu() {}
	void doTurn() {}
	bool IsOptionNoRewardPopups() { return false; }
	bool IsPolicyNotificationSeen() const { return false; }
	void SetPolicyNotificationSeen(bool) {}
	void SetTempString(CvString) {}
	void PublishEndTurnDirty() const {}
	void AddDeferredWonderCommand(WonderCommandType, ICvCity1*, BuildingTypes, int) {}
	bool IsLoadedGame() const { return HostSaveFileIsLoaded(); }
	bool IsPopupQueueEmpty() { return true; }
	bool IsModalStackEmpty() { return true; }
	bool IsDontShowPopups() const { return false; }
	void SetDontShowPopups(bool) {}
	bool IsDealInTransit() { return false; }
	void SetDealInTransit(bool) {}
	bool IsSPAutoEndTurnEnabled() { return false; }
	bool IsMPAutoEndTurnEnabled() { return false; }
	bool IsSPQuickCombatEnabled() { return true; }
	bool IsMPQuickCombatEnabled() { return true; }
	void PublishRemotePlayerTurnStart() {}

protected:
	void DLLCALL Destroy() {}
};

static HostEngine g_engine;
static HostUI g_ui;

void HostTurnComplete()
{
	g_engine.sendTurnComplete();
}

struct Options
{
	std::string strGame;
	std::string strDll;
	std::string strDb;
	std::string strLocDb;
	std::string strCache;
	std::string strLanguage;
	std::string strMapScript;
	std::string strWorldSize;
	std::string strGameSpeed;
	std::string strHandicap;
	std::string strCivs;
	std::string strGameOptions;
	std::string strMistakes;
	std::string strLoad;
	std::string strSave;
	std::string strResave;
	std::string strResaveRaw;
	std::string strLua;
	std::string strHuman;
	std::string strFakeHuman;
	std::string strReplay;
	std::string strJournalOut;
	int iReloadTurn;
	std::string strReloadFile;
	int iSaveTurn;
	bool bSaveAtEnd;
	bool bKeepHumans;
	int iSeat;
	int iGameType;
	bool bKeepGameType;
	int iSeed;
	int iTurns;
	int iMinorCivs;
	int iRandLog;
	bool bQuiet;
	bool bGraphics;
	bool bFlushLogs;
};

static void SplitList(const std::string& s, char cSep, std::vector<std::string>& out)
{
	std::string cur;
	for(size_t i = 0; i <= s.size(); i++)
	{
		if(i == s.size() || s[i] == cSep || s[i] == ' ')
		{
			if(!cur.empty())
				out.push_back(cur);
			cur.clear();
		}
		else
			cur += s[i];
	}
}

static int InfoType(const std::string& s)
{
	return g_pContext->GetInfoTypeForString(s.c_str(), true);
}

static void ChooseCivsLeadersMinors()
{
	unsigned int uiRng = g_pContext->CreateRandomNumberGenerator();
	ICvRandom1* pRng = g_pContext->GetRandomNumberGenerator(uiRng);
	pRng->Init(g_pPreGame->syncRandomSeed());

	std::vector<int> playable;
	std::vector<int> aiPlayable;
	const int iNumCivs = g_pContext->GetNumCivilizationInfos();
	for(int i = 0; i < iNumCivs; i++)
	{
		ICvCivilizationInfo1* pInfo = g_pContext->GetCivilizationInfo((CivilizationTypes)i);
		if(pInfo)
		{
			if(pInfo->IsPlayable())
				playable.push_back(i);
			if(pInfo->IsAIPlayable())
				aiPlayable.push_back(i);
			delete pInfo;
		}
	}

	for(int p = 0; p < MAX_CIV_PLAYERS; p++)
	{
		const PlayerTypes eP = (PlayerTypes)p;
		const SlotStatus eStatus = g_pPreGame->slotStatus(eP);
		if(eStatus != SS_TAKEN && eStatus != SS_COMPUTER && eStatus != SS_OBSERVER)
			continue;
		if(g_pPreGame->civilization(eP) != NO_CIVILIZATION)
			continue;
		g_pPreGame->setLeaderHead(eP, NO_LEADER);
		const std::vector<int>& list = (eStatus == SS_COMPUTER) ? aiPlayable : playable;
		int iBest = 0;
		int iChosen = -1;
		for(size_t c = 0; c < list.size(); c++)
		{
			bool bUsed = false;
			for(int q = 0; q < MAX_CIV_PLAYERS; q++)
			{
				if(g_pPreGame->civilization((PlayerTypes)q) == list[c])
				{
					bUsed = true;
					break;
				}
			}
			if(bUsed)
				continue;
			int iRoll = pRng->Get(10000, "Choosing Civ") + 1;
			if(iRoll > iBest)
			{
				iBest = iRoll;
				iChosen = list[c];
			}
		}
		if(iChosen != -1)
			g_pPreGame->setCivilization(eP, (CivilizationTypes)iChosen);
		if(g_pPreGame->civilization(eP) == NO_CIVILIZATION && !list.empty())
		{
			int iIndex = pRng->Get((unsigned short)list.size(), "Choosing Civ");
			g_pPreGame->setCivilization(eP, (CivilizationTypes)list[iIndex]);
		}
	}

	const int iNumLeaders = g_pContext->GetNumLeaderHeadInfos();
	for(int p = 0; p < MAX_CIV_PLAYERS; p++)
	{
		const PlayerTypes eP = (PlayerTypes)p;
		const SlotStatus eStatus = g_pPreGame->slotStatus(eP);
		if(eStatus != SS_TAKEN && eStatus != SS_COMPUTER && eStatus != SS_OBSERVER)
			continue;
		for(int iPass = 0; iPass < 2; iPass++)
		{
			if(g_pPreGame->leaderHead(eP) != NO_LEADER)
				break;
			int iBest = 0;
			int iChosen = -1;
			for(int l = 0; l < iNumLeaders; l++)
			{
				ICvCivilizationInfo1* pInfo = g_pContext->GetCivilizationInfo(g_pPreGame->civilization(eP));
				if(pInfo && pInfo->IsLeaders(l))
				{
					bool bUsed = false;
					if(iPass == 0)
					{
						for(int q = 0; q < MAX_CIV_PLAYERS; q++)
						{
							if(g_pPreGame->leaderHead((PlayerTypes)q) == l)
							{
								bUsed = true;
								break;
							}
						}
					}
					if(!bUsed)
					{
						int iRoll = pRng->Get(10000, "Choosing Leader") + 1;
						if(iRoll > iBest)
						{
							iBest = iRoll;
							iChosen = l;
						}
					}
				}
				delete pInfo;
			}
			if(iChosen != -1)
				g_pPreGame->setLeaderHead(eP, (LeaderHeadTypes)iChosen);
		}
		if(g_pPreGame->leaderHead(eP) == NO_LEADER)
			g_pPreGame->setLeaderHead(eP, (LeaderHeadTypes)pRng->Get((unsigned short)iNumLeaders, "Choosing Leader"));
	}

	std::vector<int> minors;
	const int iNumMinorInfos = g_pContext->GetNumMinorCivInfos();
	for(int i = 0; i < iNumMinorInfos; i++)
	{
		ICvMinorCivInfo1* pInfo = g_pContext->GetMinorCivInfo((MinorCivTypes)i);
		if(pInfo)
		{
			minors.push_back(i);
			delete pInfo;
		}
	}
	if(g_pPreGame->numMinorCivs() < 0)
	{
		ICvWorldInfo1* pWorld = g_pPreGame->GetWorldInfo();
		g_pPreGame->setNumMinorCivs(pWorld->GetDefaultMinorCivs());
		delete pWorld;
	}
	for(int p = MAX_MAJOR_CIVS; p < MAX_MAJOR_CIVS + g_pPreGame->numMinorCivs(); p++)
	{
		const PlayerTypes eP = (PlayerTypes)p;
		if(g_pPreGame->minorCivType(eP) != NO_MINORCIV)
			continue;
		int iBest = 0;
		int iChosen = -1;
		for(size_t c = 0; c < minors.size(); c++)
		{
			bool bUsed = false;
			for(int q = MAX_MAJOR_CIVS; q < MAX_CIV_PLAYERS; q++)
			{
				if(g_pPreGame->minorCivType((PlayerTypes)q) == minors[c])
				{
					bUsed = true;
					break;
				}
			}
			if(bUsed)
				continue;
			int iRoll = pRng->Get(10000, "Choosing Minor Civ") + 1;
			if(iRoll > iBest)
			{
				iBest = iRoll;
				iChosen = minors[c];
			}
		}
		if(iChosen == -1 && !minors.empty())
			iChosen = minors[pRng->Get((unsigned short)g_pContext->GetNumPlayableMinorCivs(), "Choosing Minor Civ")];
		g_pPreGame->setMinorCivType(eP, (MinorCivTypes)iChosen);
	}

	delete pRng;
	g_pContext->DestroyRandomNumberGenerator(uiRng);
}

static void DumpPreGame(const char* szWhere)
{
	HLog("pregame at %s: map=%s worldsize=%d speed=%d era=%d minors=%d syncseed=%u mapseed=%u\n", szWhere,
	     g_pPreGame->mapScriptName().c_str(), g_pPreGame->worldSize(), g_pPreGame->gameSpeed(), g_pPreGame->era(),
	     g_pPreGame->numMinorCivs(), g_pPreGame->syncRandomSeed(), g_pPreGame->mapRandomSeed());
	for(int i = 0; i < MAX_PLAYERS; i++)
	{
		PlayerTypes p = (PlayerTypes)i;
		if(g_pPreGame->slotStatus(p) == SS_CLOSED && g_pPreGame->civilization(p) == NO_CIVILIZATION && g_pPreGame->minorCivType(p) == NO_MINORCIV)
			continue;
		HLog("  slot %d status=%d claim=%d civ=%d leader=%d minor=%d minortype=%d team=%d handicap=%d human=%d playable=%d\n", i,
		     g_pPreGame->slotStatus(p), g_pPreGame->slotClaim(p), g_pPreGame->civilization(p), g_pPreGame->leaderHead(p),
		     g_pPreGame->isMinorCiv(p), g_pPreGame->minorCivType(p), g_pPreGame->teamType(p), g_pPreGame->handicap(p),
		     g_pPreGame->isHuman(p), g_pPreGame->isPlayable(p));
	}
}

static Database::Connection* g_pGameDb = NULL;

static void SetupPreGame(const Options& o)
{
	g_pPreGame->resetSlots();
	g_pPreGame->resetGame();
	g_pPreGame->resetPlayers();
	g_pPreGame->setGameType(GAME_SINGLE_PLAYER);
	g_pPreGame->setGameStartType(GAME_NEW);
	g_pPreGame->setQuickstart(false);
	g_pPreGame->setAutorun(false);
	g_pPreGame->setAutorunTurnLimit(0);
	g_pPreGame->setGameUpdateTime(10);
	g_pPreGame->SetCityScreenBlocked(false);
	g_pPreGame->setSyncRandomSeed(o.iSeed);
	g_pPreGame->setMapRandomSeed(o.iSeed);
	g_pPreGame->setEra((EraTypes)InfoType("ERA_ANCIENT"));
	g_pPreGame->setClimate((ClimateTypes)InfoType("CLIMATE_TEMPERATE"));
	g_pPreGame->setSeaLevel((SeaLevelTypes)InfoType("SEALEVEL_MEDIUM"));
	g_pPreGame->setMaxTurns(0);

	g_pPreGame->ResetGameOptions();
	g_pPreGame->ResetMapOptions();
	if(g_pGameDb)
	{
		Database::Results kDefaults;
		if(g_pGameDb->Execute(kDefaults, "SELECT Type, \"Default\" FROM GameOptions"))
		{
			while(kDefaults.Step())
				g_pPreGame->SetGameOption(kDefaults.GetText(0), kDefaults.GetInt(1));
		}
	}
	std::vector<bool> victories(g_pContext->GetNumVictoryInfos(), true);
	g_pPreGame->setVictories(victories);
	g_pPreGame->setLoadWBScenario(false);
	std::vector<std::string> opts;
	SplitList(o.strGameOptions, ' ', opts);
	for(size_t i = 0; i < opts.size(); i++)
	{
		size_t eq = opts[i].find('=');
		std::string name = opts[i].substr(0, eq);
		int iValue = (eq == std::string::npos) ? 1 : atoi(opts[i].c_str() + eq + 1);
		g_pPreGame->SetGameOption(name.c_str(), iValue);
	}
	g_pPreGame->setRandomMapScript(false);
	g_pPreGame->setMapScriptName(o.strMapScript);
	g_pPreGame->setRandomWorldSize(false);
	g_pPreGame->setWorldSize((WorldSizeTypes)InfoType(o.strWorldSize), true);
	g_pPreGame->setGameSpeed((GameSpeedTypes)InfoType(o.strGameSpeed));
	g_pPreGame->setHandicap((PlayerTypes)0, (HandicapTypes)InfoType(o.strHandicap));
	g_pPreGame->setQuickCombat(true);
	g_pPreGame->setQuickMovement(true);
	g_pPreGame->SetGameOption("GAMEOPTION_QUICK_COMBAT", 1);
	g_pPreGame->SetGameOption("GAMEOPTION_QUICK_MOVEMENT", 1);

	g_pPreGame->setSlotStatus((PlayerTypes)0, o.strHuman.empty() ? SS_OBSERVER : SS_TAKEN);
	g_pPreGame->setSlotClaim((PlayerTypes)0, SLOTCLAIM_ASSIGNED);
	g_pPreGame->setPlayable((PlayerTypes)0, true);
	g_pPreGame->setTeamType((PlayerTypes)0, (TeamTypes)0);
	g_pPreGame->setCivilization((PlayerTypes)0, o.strHuman.empty() ? NO_CIVILIZATION : (CivilizationTypes)InfoType(o.strHuman));
	g_pPreGame->setLeaderHead((PlayerTypes)0, NO_LEADER);
	g_pPreGame->setActivePlayer((PlayerTypes)0);

	std::vector<std::string> civs;
	SplitList(o.strCivs, ',', civs);
	int iSlot = 1;
	for(size_t i = 0; i < civs.size(); i++)
	{
		int iCiv = InfoType(civs[i]);
		if(iCiv < 0)
		{
			HLog("unknown civilization %s\n", civs[i].c_str());
			continue;
		}
		PlayerTypes eP = (PlayerTypes)iSlot;
		g_pPreGame->setSlotStatus(eP, SS_COMPUTER);
		g_pPreGame->setSlotClaim(eP, SLOTCLAIM_ASSIGNED);
		g_pPreGame->setPlayable(eP, true);
		g_pPreGame->setCivilization(eP, (CivilizationTypes)iCiv);
		g_pPreGame->setTeamType(eP, (TeamTypes)iSlot);
		g_pPreGame->setHandicap(eP, (HandicapTypes)InfoType("HANDICAP_AI_DEFAULT"));
		iSlot++;
	}
	for(int i = iSlot; i < MAX_MAJOR_CIVS; i++)
		g_pPreGame->setSlotStatus((PlayerTypes)i, SS_CLOSED);
	g_pPreGame->setNumMinorCivs(o.iMinorCivs);
	g_pPreGame->setPersistSettings(false);
	g_pPreGame->closeInactiveSlots();
}

static bool StartNewGame()
{
	g_pGame->Init((HandicapTypes)g_pContext->GetSTANDARD_HANDICAP());
	DumpPreGame("CvGame::init");
	ChooseCivsLeadersMinors();
	if(!g_pGame->Init2())
	{
		HLog("Init2 failed\n");
		return false;
	}
	DumpPreGame("Init2 end");
	for(int i = 0; i < MAX_PLAYERS; i++)
	{
		ICvPlayer1* pPlayer = g_pGame->GetPlayer((PlayerTypes)i);
		if(pPlayer)
		{
			pPlayer->LaterInit();
			delete pPlayer;
		}
	}
	ICvMap1* pMap = g_pContext->GetMap();
	g_pGame->InitTacticalAnalysisMap(pMap->NumPlots());
	HLog("map %dx%d plots %d\n", pMap->GetGridWidth(), pMap->GetGridHeight(), pMap->NumPlots());
	delete pMap;
	return true;
}

static bool ReadFileBytes(const std::string& strPath, std::vector<unsigned char>& data)
{
	FILE* f = fopen(strPath.c_str(), "rb");
	if(!f)
		return false;
	unsigned char buf[65536];
	size_t n;
	while((n = fread(buf, 1, sizeof(buf), f)) > 0)
		data.insert(data.end(), buf, buf + n);
	fclose(f);
	return true;
}

static bool CopyFileTo(const std::string& from, const std::string& to)
{
	return CopyFileA(from.c_str(), to.c_str(), FALSE) != FALSE;
}

static void Usage()
{
	fprintf(stderr, "usage: Headless.exe --game DIR --dll FILE --db FILE --locdb FILE --cache DIR [--seed N] [--turns N] [--map SCRIPT] [--worldsize T] [--speed T] [--handicap T] [--civs A,B] [--minors N] [--options \"O=1 ...\"] [--mistakes 1=H,...] [--lang ru_RU] [--load FILE] [--resave FILE] [--resave-raw FILE] [--save FILE] [--save-turn N] [--save-at start|end] [--keep-humans] [--seat PLAYER] [--game-type N] [--keep-game-type] [--initial-save FILE] [--lua FILE] [--human CIV] [--fake-human FILE] [--replay FILE] [--journal-out FILE] [--autosaves] [--reload-at TURN[:FILE]]\n");
}

int main(int argc, char** argv)
{
	g_pLog = stdout;
	Options o;
	o.strLanguage = "ru_RU";
	o.strMapScript = "Assets\\Maps\\Pangaea.lua";
	o.strWorldSize = "WORLDSIZE_TINY";
	o.strGameSpeed = "GAMESPEED_STANDARD";
	o.strHandicap = "HANDICAP_PRINCE";
	o.strCivs = "CIVILIZATION_ROME,CIVILIZATION_GREECE,CIVILIZATION_EGYPT,CIVILIZATION_CHINA";
	o.iSeed = 1;
	o.iTurns = 10;
	o.iMinorCivs = 4;
	o.bQuiet = false;
	o.iRandLog = 0;
	o.bGraphics = false;
	o.bFlushLogs = false;
	o.iSaveTurn = -1;
	o.bSaveAtEnd = false;
	o.bKeepHumans = false;
	o.iSeat = -1;
	o.iGameType = -1;
	o.bKeepGameType = false;
	o.iReloadTurn = -1;
	for(int i = 1; i < argc; i++)
	{
		std::string a = argv[i];
		const char* v = (i + 1 < argc) ? argv[i + 1] : "";
		if(a == "--game") { o.strGame = v; i++; }
		else if(a == "--dll") { o.strDll = v; i++; }
		else if(a == "--db") { o.strDb = v; i++; }
		else if(a == "--locdb") { o.strLocDb = v; i++; }
		else if(a == "--cache") { o.strCache = v; i++; }
		else if(a == "--lang") { o.strLanguage = v; i++; }
		else if(a == "--map") { o.strMapScript = v; i++; }
		else if(a == "--worldsize") { o.strWorldSize = v; i++; }
		else if(a == "--speed") { o.strGameSpeed = v; i++; }
		else if(a == "--handicap") { o.strHandicap = v; i++; }
		else if(a == "--civs") { o.strCivs = v; i++; }
		else if(a == "--options") { o.strGameOptions = v; i++; }
		else if(a == "--mistakes") { o.strMistakes = v; i++; }
		else if(a == "--seed") { o.iSeed = atoi(v); i++; }
		else if(a == "--turns") { o.iTurns = atoi(v); i++; }
		else if(a == "--minors") { o.iMinorCivs = atoi(v); i++; }
		else if(a == "--quiet") { o.bQuiet = true; }
		else if(a == "--randlog") { o.iRandLog = atoi(v); i++; }
		else if(a == "--graphics") { o.bGraphics = true; }
		else if(a == "--no-autosave") { g_bAutoSaveSerialize = false; }
		else if(a == "--flush-logs") { o.bFlushLogs = true; }
		else if(a == "--load") { o.strLoad = v; i++; }
		else if(a == "--save") { o.strSave = v; i++; }
		else if(a == "--resave") { o.strResave = v; i++; }
		else if(a == "--resave-raw") { o.strResaveRaw = v; i++; }
		else if(a == "--save-turn") { o.iSaveTurn = atoi(v); i++; }
		else if(a == "--save-at") { o.bSaveAtEnd = (std::string(v) == "end"); i++; }
		else if(a == "--keep-humans") { o.bKeepHumans = true; }
		else if(a == "--seat") { o.iSeat = atoi(v); i++; }
		else if(a == "--game-type") { o.iGameType = atoi(v); i++; }
		else if(a == "--keep-game-type") { o.bKeepGameType = true; }
		else if(a == "--initial-save") { g_strInitialSave = v; i++; }
		else if(a == "--lua") { o.strLua = v; i++; }
		else if(a == "--human") { o.strHuman = v; i++; }
		else if(a == "--fake-human") { o.strFakeHuman = v; i++; }
		else if(a == "--replay") { o.strReplay = v; i++; }
		else if(a == "--journal-out") { o.strJournalOut = v; i++; }
		else if(a == "--autosaves") { g_bKeepAutoSaves = true; }
		else if(a == "--reload-at")
		{
			o.iReloadTurn = atoi(v);
			const char* szColon = strchr(v, ':');
			o.strReloadFile = szColon ? szColon + 1 : "";
			i++;
		}
		else { Usage(); return 2; }
	}
	if(o.strGame.empty() || o.strDll.empty() || o.strDb.empty() || o.strCache.empty())
	{
		Usage();
		return 2;
	}
	g_strCacheDir = o.strCache;
	if(!g_strCacheDir.empty() && g_strCacheDir[g_strCacheDir.size() - 1] != '\\')
		g_strCacheDir += "\\";

	const double t0 = Now();
	HLog("fpu control word %08x\n", _control87(0, 0));
	SetDllDirectoryA(o.strGame.c_str());
	HostExportsInit(o.strGame.c_str(), (g_strCacheDir + "Logs").c_str(), o.bFlushLogs);

	std::string strDbCopy = g_strCacheDir + "Civ5DebugDatabase.db";
	if(_stricmp(strDbCopy.c_str(), o.strDb.c_str()) != 0 && !CopyFileTo(o.strDb, strDbCopy))
	{
		HLog("cannot copy %s to %s\n", o.strDb.c_str(), strDbCopy.c_str());
		return 1;
	}

	HMODULE hDll = LoadLibraryA(o.strDll.c_str());
	if(!hDll)
	{
		HLog("LoadLibrary %s failed: %u\n", o.strDll.c_str(), GetLastError());
		return 1;
	}
	HostMemHookInstall(hDll);
	if(getenv("HOST_BREAK_EARLY"))
		DebugBreak();
	DllGetGameContextFn pfnGetContext = (DllGetGameContextFn)GetProcAddress(hDll, "DllGetGameContext");
	g_pContext = pfnGetContext ? pfnGetContext() : NULL;
	if(!g_pContext)
	{
		HLog("no game context\n");
		return 1;
	}
	ICvGameContext3* pContext3 = g_pContext->QueryInterface<ICvGameContext3>();
	JournalReplayBeginFn pfnReplayBegin = NULL;
	JournalBytesFn pfnPreGame = (JournalBytesFn)GetProcAddress(hDll, "HumanizedJournalPreGame");
	JournalBytesFn pfnExport = (JournalBytesFn)GetProcAddress(hDll, "HumanizedJournalExport");
	JournalReplayStateFn pfnReplayState = (JournalReplayStateFn)GetProcAddress(hDll, "HumanizedJournalReplayState");
	JournalReplayResumeFn pfnReplayResume = (JournalReplayResumeFn)GetProcAddress(hDll, "HumanizedJournalReplayResume");
	JournalInitialFn pfnInitial = (JournalInitialFn)GetProcAddress(hDll, "HumanizedJournalInitial");
	if(!o.strReplay.empty())
	{
		pfnReplayBegin = (JournalReplayBeginFn)GetProcAddress(hDll, "HumanizedJournalReplayBegin");
		if(!pfnReplayBegin || !pfnPreGame || !pfnReplayState || !pfnReplayResume)
		{
			HLog("dll %s has no journal replay\n", o.strDll.c_str());
			return 1;
		}
		g_pfnSnapshotWanted = (JournalSnapshotWantedFn)GetProcAddress(hDll, "HumanizedJournalSnapshotWanted");
	}
	HLog("dll %s version %s\n", o.strDll.c_str(), g_pContext->GetDLLVersion());

	Database::Connection* pDb = new Database::Connection();
	if(!pDb->Open(strDbCopy.c_str(), Database::OPEN_READWRITE | Database::OPEN_FULLMUTEX))
	{
		HLog("cannot open database %s\n", strDbCopy.c_str());
		return 1;
	}
	pDb->Execute("PRAGMA locking_mode=EXCLUSIVE");

	Database::Connection* pLocDb = new Database::Connection();
	if(!o.strLocDb.empty() && pLocDb->Open(o.strLocDb.c_str(), Database::OPEN_READONLY | Database::OPEN_FULLMUTEX))
	{
		pLocDb->Execute("PRAGMA locking_mode=EXCLUSIVE");
		std::string strIcu = o.strGame + "\\Locale\\icudt44l.dat";
		std::wstring wstrIcu(strIcu.begin(), strIcu.end());
		bool bLoc = Localization::Initialize(wstrIcu.c_str(), *pLocDb, "Languages", o.strLanguage.c_str(), false);
		HLog("localization %s %d\n", o.strLanguage.c_str(), bLoc ? 1 : 0);
	}
	else
		HLog("no localization database\n");

	g_pContext->SetDLLIFace(&g_engine);
	g_pContext->SetGameDatabase(pDb);
	g_pGameDb = pDb;
	g_pContext->Init();
	ICvDLLDatabaseUtility1* pDbUtil = g_pContext->GetDatabaseLoadUtility();
	pDbUtil->PerformDatabasePostProcessing();
	pDbUtil->CacheGameDatabaseData();
	g_pContext->SetLogging(true);
	g_pContext->SetAILogging(true);
	if(o.iRandLog)
		g_pContext->SetRandLogging(o.iRandLog);
	g_pContext->SetAllowRClickMovementWhileScrolling(false);
	g_pContext->SetOutOfSyncDebuggingEnabled(false);
	g_pGame = g_pContext->GetGame();
	g_pDeals = g_pGame->GetGameDeals();
	if(g_pDeals)
		g_uiScratchDeal = g_pDeals->CreateDeal();
	if(pContext3)
		pContext3->SetEngineUserInterface(&g_ui);
	HostNetInit(g_pContext);
	g_pPreGame = g_pContext->GetPreGame();
	HostLuaInit(o.strGame, pDb, g_pContext, g_strCacheDir + "Lua.log");
	const double t1 = Now();
	HLog("database ready %.2fs\n", t1 - t0);

	if(!HostSaveFileInit(o.strGame))
		return 1;
	if(!o.strLoad.empty())
	{
		HostSaveLoadOptions kLoad;
		kLoad.bHumansToAI = !o.bKeepHumans && o.iSeat < 0;
		kLoad.iSeat = o.iSeat;
		kLoad.iGameType = o.iGameType;
		kLoad.bForceSinglePlayer = !o.bKeepGameType && o.iGameType < 0;
		kLoad.strResaveRaw = o.strResaveRaw;
		if(!HostSaveFileLoad(o.strLoad, g_pContext, g_pGame, g_pPreGame, kLoad))
			return 1;
		DumpPreGame("load end");
		std::vector<std::string> loadOpts;
		SplitList(o.strGameOptions, ' ', loadOpts);
		for(size_t i = 0; i < loadOpts.size(); i++)
		{
			size_t eq = loadOpts[i].find('=');
			std::string name = loadOpts[i].substr(0, eq);
			int iValue = (eq == std::string::npos) ? 1 : atoi(loadOpts[i].c_str() + eq + 1);
			g_pPreGame->SetGameOption(name.c_str(), iValue);
			HLog("load option %s=%d\n", name.c_str(), iValue);
		}
		if(!o.strResave.empty() && !HostSaveFileWrite(o.strResave, g_pContext, g_pGame, g_pPreGame))
			return 1;
		ICvMap1* pMap = g_pContext->GetMap();
		HLog("map %dx%d plots %d\n", pMap->GetGridWidth(), pMap->GetGridHeight(), pMap->NumPlots());
		delete pMap;
	}
	else if(pfnReplayBegin)
	{
		std::vector<unsigned char> journal;
		if(!ReadFileBytes(o.strReplay, journal) || journal.empty())
		{
			HLog("cannot read journal %s\n", o.strReplay.c_str());
			return 1;
		}
		unsigned int uiRecords = pfnReplayBegin(&journal[0], (unsigned int)journal.size());
		std::vector<unsigned char> pregame(pfnPreGame(NULL, 0));
		if(!uiRecords || pregame.empty())
		{
			HLog("journal %s: %u records, pregame %u bytes\n", o.strReplay.c_str(), uiRecords, (unsigned int)pregame.size());
			return 1;
		}
		pfnPreGame(&pregame[0], (unsigned int)pregame.size());
		unsigned int uiInitialPreGame = 0;
		std::vector<unsigned char> initial(pfnInitial ? pfnInitial(NULL, 0, &uiInitialPreGame) : 0);
		if(!initial.empty())
			pfnInitial(&initial[0], (unsigned int)initial.size(), &uiInitialPreGame);
		HLog("replay %s: %u records, pregame %u bytes, initial state %u bytes\n", o.strReplay.c_str(), uiRecords, (unsigned int)pregame.size(), (unsigned int)initial.size());
		if(!initial.empty())
		{
			if(!HostReadPreGame(g_pPreGame, &initial[0], uiInitialPreGame))
			{
				HLog("initial pregame data truncated\n");
				return 1;
			}
			std::vector<unsigned char> body(initial.begin() + uiInitialPreGame, initial.end());
			if(!HostSaveFileWriteBody("initial.Civ5Save", g_pContext, g_pPreGame, body))
				return 1;
			HostSaveLoadOptions kInitial;
			kInitial.bHumansToAI = false;
			kInitial.bForceSinglePlayer = false;
			kInitial.iSeat = -1;
			kInitial.iGameType = -1;
			if(!HostSaveFileLoad("initial.Civ5Save", g_pContext, g_pGame, g_pPreGame, kInitial))
				return 1;
			DumpPreGame("journal initial state");
		}
		else
		{
			if(!HostReadPreGame(g_pPreGame, &pregame[0], (unsigned int)pregame.size()))
			{
				HLog("pregame data truncated\n");
				return 1;
			}
			DumpPreGame("journal");
			if(!StartNewGame())
				return 1;
		}
	}
	else
	{
		SetupPreGame(o);
		if(!StartNewGame())
			return 1;
	}
	if(o.bGraphics)
	{
		g_pContext->SetGraphicsInitialized(true);
		for(int i = 0; i < MAX_PLAYERS; i++)
		{
			ICvPlayer1* pPlayer = g_pGame->GetPlayer((PlayerTypes)i);
			if(pPlayer)
			{
				if(pPlayer->IsEverAlive())
					pPlayer->SetupGraphical();
				delete pPlayer;
			}
		}
	}
	g_pGame->DoGameStarted();
	HostNetDeliver();

	std::vector<std::string> mistakes;
	SplitList(o.strMistakes, ',', mistakes);
	for(size_t i = 0; i < mistakes.size(); i++)
	{
		size_t eq = mistakes[i].find('=');
		if(eq == std::string::npos)
			continue;
		std::string lua = "local h = GameInfo.HandicapInfos['" + mistakes[i].substr(eq + 1) + "']; local p = Players[" + mistakes[i].substr(0, eq) + "]; if h and p and p.SetMistakeHandicap then p:SetMistakeHandicap(h.ID) end";
		HostLuaRun(lua.c_str());
	}
	if(!o.strLua.empty())
	{
		std::string strCode = "dofile([[" + o.strLua + "]])";
		if(!HostLuaRun(strCode.c_str()))
			return 1;
		if(o.iTurns <= g_pGame->GetGameTurn())
		{
			HostExportsFlushLogs();
			fflush(NULL);
			TerminateProcess(GetCurrentProcess(), 0);
		}
	}
	g_pGame->SetPausePlayer(NO_PLAYER);
	if(!o.strFakeHuman.empty())
	{
		std::string strCode = "dofile([[" + o.strFakeHuman + "]])";
		if(!HostLuaRun(strCode.c_str()))
			return 1;
	}
	const double t2 = Now();
	HLog("game started %.2fs\n", t2 - t1);

	int iLastTurn = g_pGame->GetGameTurn();
	const int iSaveTurn = (o.iSaveTurn >= 0) ? o.iSaveTurn : o.iTurns;
	int iSavedTurn = -1;
	double tTurn = Now();
	int iUpdates = 0;
	int iTurnUpdates = 0;
	while(true)
	{
			g_pGame->Update();
			HostNetDeliver();
		iUpdates++;
		iTurnUpdates++;
		if(pfnReplayBegin)
		{
			int aiInfo[11];
			const int iState = pfnReplayState(aiInfo);
			if(iState == 1)
			{
				HLog("replay finished: update %d of %d, injected %d, left %d, dropped %d, missed queries %d, late %d, first divergence turn %d\n",
				     aiInfo[0], aiInfo[1], aiInfo[3], aiInfo[4], aiInfo[5], aiInfo[6], aiInfo[7], aiInfo[2]);
				break;
			}
			if(iState == 2)
			{
				char szName[64];
				if(aiInfo[9] == 1)
					sprintf_s(szName, "snap-%d-%d.Civ5Save", aiInfo[8], aiInfo[10]);
				else
				{
					sprintf_s(szName, "reload-%d.Civ5Save", aiInfo[0]);
					HostSaveFileWrite(szName, g_pContext, g_pGame, g_pPreGame);
				}
				HostSaveLoadOptions kReload;
				kReload.bHumansToAI = false;
				kReload.bForceSinglePlayer = false;
				kReload.iSeat = -1;
				kReload.iGameType = -1;
				HLog("replay: load at update %d from %s (save at update %d, inside %d, autosave call %d)\n", aiInfo[0], szName, aiInfo[8], aiInfo[9], aiInfo[10]);
				if(!HostSaveFileLoad(szName, g_pContext, g_pGame, g_pPreGame, kReload))
					return 1;
				g_pGame->DoGameStarted();
				pfnReplayResume();
			}
		}
		else if(!o.strFakeHuman.empty())
		{
			if(g_iDiploCountdown > 0 && --g_iDiploCountdown == 0)
			{
				ICvPlayer1* pPlayer = g_pGame->GetPlayer(g_pGame->GetActivePlayer());
				if(pPlayer)
				{
					pPlayer->ActiveDiplomacyRequestComplete();
					delete pPlayer;
				}
			}
			HostLuaRun("HostFakeHuman()");
		}
		int iTurn = g_pGame->GetGameTurn();
		if(!pfnReplayBegin && o.iReloadTurn >= 0 && iTurn == o.iReloadTurn)
		{
			std::string strFile = o.strReloadFile;
			if(strFile.empty())
			{
				strFile = "reload.Civ5Save";
				HostSaveFileWrite(strFile, g_pContext, g_pGame, g_pPreGame);
			}
			HostSaveLoadOptions kReload;
			kReload.bHumansToAI = false;
			kReload.bForceSinglePlayer = false;
			kReload.iSeat = -1;
			kReload.iGameType = -1;
			HLog("reload at turn %d from %s\n", iTurn, strFile.c_str());
			if(!HostSaveFileLoad(strFile, g_pContext, g_pGame, g_pPreGame, kReload))
				return 1;
			g_pGame->DoGameStarted();
			o.iReloadTurn = -1;
			iTurn = g_pGame->GetGameTurn();
		}
		if(iTurn != iLastTurn)
		{
			double t = Now();
			if(!o.bQuiet)
				HLog("turn %d %.3fs updates %d\n", iTurn, t - tTurn, iTurnUpdates);
			tTurn = t;
			iTurnUpdates = 0;
			iLastTurn = iTurn;
		}
		if(!o.strSave.empty() && iSavedTurn != iSaveTurn)
		{
			const bool bAtEnd = o.bSaveAtEnd && iTurn + 1 == iSaveTurn && HostAllTurnsDone(g_pGame);
			if(bAtEnd || (!o.bSaveAtEnd && iTurn == iSaveTurn))
			{
				iSavedTurn = iSaveTurn;
				if(!HostSaveFileWrite(o.strSave, g_pContext, g_pGame, g_pPreGame))
					return 1;
				if(bAtEnd && iSaveTurn >= o.iTurns)
					break;
			}
		}
		if(!pfnReplayBegin && (iTurn >= o.iTurns || g_pGame->GetGameState() != GAMESTATE_ON))
			break;
		if(!pfnReplayBegin && iTurnUpdates > 100000)
		{
			HLog("stuck at turn %d\n", iTurn);
			break;
		}
	}
	const double t3 = Now();
	if(g_pGame->GetGameState() != GAMESTATE_ON)
		HLog("game over turn %d state %d winner team %d victory %d\n", g_pGame->GetGameTurn(), (int)g_pGame->GetGameState(), (int)g_pGame->GetWinner(), (int)g_pGame->GetVictory());
	if(!o.strJournalOut.empty() && pfnExport)
	{
		std::vector<unsigned char> journal(pfnExport(NULL, 0));
		if(!journal.empty())
			pfnExport(&journal[0], (unsigned int)journal.size());
		FILE* f = fopen(o.strJournalOut.c_str(), "wb");
		if(f)
		{
			if(!journal.empty())
				fwrite(&journal[0], 1, journal.size(), f);
			fclose(f);
		}
		HLog("journal %u bytes to %s\n", (unsigned int)journal.size(), o.strJournalOut.c_str());
	}
	if(pfnReplayBegin && !o.strSave.empty())
		HostSaveFileWrite(o.strSave, g_pContext, g_pGame, g_pPreGame);
	HLog("dll allocations %u\n", HostMemHookCount());
	HLog("done turn %d updates %d total %.2fs (init %.2fs, start %.2fs, turns %.2fs)\n", g_pGame->GetGameTurn(), iUpdates,
	     t3 - t0, t1 - t0, t2 - t1, t3 - t2);
	for(std::map<std::string, int>::const_iterator it = g_stubCalls.begin(); it != g_stubCalls.end(); ++it)
		HLog("stub calls %8d %s\n", it->second, it->first.c_str());
	HostNetReport();
	HostExportsFlushLogs();
	if(getenv("HOST_DUMP"))
	{
		unsigned int uiAddr = 0;
		unsigned int uiSize = 0;
		char szFile[MAX_PATH] = {0};
		if(sscanf_s(getenv("HOST_DUMP"), "%x:%u:%259s", &uiAddr, &uiSize, szFile, (unsigned)sizeof(szFile)) == 3)
		{
			FILE* f = fopen(szFile, "wb");
			if(f)
			{
				fwrite((void*)uiAddr, 1, uiSize, f);
				fclose(f);
			}
		}
	}
	if(getenv("HOST_BREAK"))
		DebugBreak();
	fflush(NULL);
	TerminateProcess(GetCurrentProcess(), 0);
	return 0;
}
