
extern "C" HRESULT __stdcall SHGetFolderPathA(HWND hwnd, int csidl, HANDLE hToken, DWORD dwFlags, LPSTR pszPath);
#include <map>
#include <float.h>
#include <string>

static CRITICAL_SECTION s_htCS;
static volatile LONG s_htInit = 0;
static FILE* s_htFile = NULL;
static std::map<std::string, int>* s_htCounts = NULL;
static std::string* s_htLast = NULL;
static int s_htRepeat = 0;
static DWORD s_htStart = 0;
static int s_htCap = 40;

static void HTraceInit()
{
	if(InterlockedCompareExchange(&s_htInit, 1, 0) == 0)
	{
		InitializeCriticalSection(&s_htCS);
		s_htCounts = new std::map<std::string, int>();
		s_htLast = new std::string();
		s_htStart = timeGetTime();
		char szPath[MAX_PATH];
		if(SUCCEEDED(SHGetFolderPathA(NULL, 5, NULL, 0, szPath)))
		{
			strcat_s(szPath, "\\My Games\\Sid Meier's Civilization 5\\Logs\\htrace.log");
			s_htFile = fopen(szPath, "w");
		}
		InterlockedExchange(&s_htInit, 2);
	}
	while(s_htInit != 2)
		Sleep(0);
}

void HTraceF(const char* name, const char* fmt, ...)
{
	HTraceInit();
	if(!s_htFile)
		return;
	EnterCriticalSection(&s_htCS);
	int& c = (*s_htCounts)[name];
	c++;
	if(c <= s_htCap)
	{
		char buf[1024];
		va_list ap;
		va_start(ap, fmt);
		_vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, ap);
		va_end(ap);
		std::string line = std::string(name) + buf;
		if(line == *s_htLast)
		{
			s_htRepeat++;
		}
		else
		{
			if(s_htRepeat)
				fprintf(s_htFile, "    x%d\n", s_htRepeat + 1);
			s_htRepeat = 0;
			*s_htLast = line;
			fprintf(s_htFile, "%u t%u cw%08x %s\n", timeGetTime() - s_htStart, GetCurrentThreadId(), _control87(0, 0), line.c_str());
			fflush(s_htFile);
		}
	}
	LeaveCriticalSection(&s_htCS);
}

void HTraceRaw(const char* text)
{
	HTraceInit();
	if(!s_htFile)
		return;
	EnterCriticalSection(&s_htCS);
	if(s_htRepeat)
		fprintf(s_htFile, "    x%d\n", s_htRepeat + 1);
	s_htRepeat = 0;
	*s_htLast = "";
	fprintf(s_htFile, "%u t%u cw%08x %s\n", timeGetTime() - s_htStart, GetCurrentThreadId(), _control87(0, 0), text);
	fflush(s_htFile);
	LeaveCriticalSection(&s_htCS);
}

void HTraceTurn(int iTurn)
{
	HTraceInit();
	if(!s_htFile)
		return;
	EnterCriticalSection(&s_htCS);
	if(s_htRepeat)
		fprintf(s_htFile, "    x%d\n", s_htRepeat + 1);
	s_htRepeat = 0;
	*s_htLast = "";
	fprintf(s_htFile, "%u t%u ==== counts before doTurn of turn %d\n", timeGetTime() - s_htStart, GetCurrentThreadId(), iTurn);
	for(std::map<std::string, int>::const_iterator it = s_htCounts->begin(); it != s_htCounts->end(); ++it)
		fprintf(s_htFile, "  %8d %s\n", it->second, it->first.c_str());
	s_htCounts->clear();
	fflush(s_htFile);
	LeaveCriticalSection(&s_htCS);
}

void HTracePreGame(const char* szWhere)
{
	char buf[2048];
	_snprintf_s(buf, sizeof(buf), _TRUNCATE, "==== pregame at %s: map=%s worldsize=%d speed=%d era=%d climate=%d sealevel=%d minors=%d syncseed=%u mapseed=%u gametype=%d starttype=%d maxturns=%d quickcombat=%d quickmove=%d active=%d wb=%d loadwb=%d random_ws=%d random_ms=%d turn=%d calendar=%d",
		szWhere, CvPreGame::mapScriptName().c_str(), (int)CvPreGame::worldSize(), (int)CvPreGame::gameSpeed(), (int)CvPreGame::era(), (int)CvPreGame::climate(), (int)CvPreGame::seaLevel(),
		CvPreGame::numMinorCivs(), CvPreGame::syncRandomSeed(), CvPreGame::mapRandomSeed(), (int)CvPreGame::gameType(), (int)CvPreGame::gameStartType(), CvPreGame::maxTurns(),
		(int)CvPreGame::quickCombat(), (int)CvPreGame::quickMovement(), (int)CvPreGame::activePlayer(), (int)CvPreGame::isWBMapScript(), (int)CvPreGame::loadWBScenario(),
		(int)CvPreGame::randomWorldSize(), (int)CvPreGame::randomMapScript(), CvPreGame::gameTurn(), (int)CvPreGame::calendar());
	HTraceRaw(buf);
	for(int i = 0; i < MAX_PLAYERS; i++)
	{
		PlayerTypes p = (PlayerTypes)i;
		_snprintf_s(buf, sizeof(buf), _TRUNCATE, "  slot %d status=%d claim=%d civ=%d leader=%d minor=%d minortype=%d team=%d handicap=%d human=%d playable=%d netid=%d color=%d civkey=%s leaderkey=%s nick=%s leadername=%s civdesc=%s",
			i, (int)CvPreGame::slotStatus(p), (int)CvPreGame::slotClaim(p), (int)CvPreGame::civilization(p), (int)CvPreGame::leaderHead(p), (int)CvPreGame::isMinorCiv(p),
			(int)CvPreGame::minorCivType(p), (int)CvPreGame::teamType(p), (int)CvPreGame::handicap(p), (int)CvPreGame::isHuman(p), (int)CvPreGame::isPlayable(p),
			CvPreGame::netID(p), (int)CvPreGame::playerColor(p), CvPreGame::civilizationKey(p).c_str(), CvPreGame::leaderKey(p).c_str(), CvPreGame::nickname(p).c_str(),
			CvPreGame::leaderNameKey(p).c_str(), CvPreGame::civilizationDescriptionKey(p).c_str());
		if(CvPreGame::slotStatus(p) != SS_CLOSED || CvPreGame::civilization(p) != NO_CIVILIZATION || CvPreGame::minorCivType(p) != NO_MINORCIV)
			HTraceRaw(buf);
	}
	const std::vector<CvPreGame::CustomOption>& go = CvPreGame::GetGameOptions();
	for(std::vector<CvPreGame::CustomOption>::const_iterator it = go.begin(); it != go.end(); ++it)
	{
		size_t bytes = 0;
		_snprintf_s(buf, sizeof(buf), _TRUNCATE, "  gameoption %s=%d", it->GetName(bytes), it->GetValue());
		HTraceRaw(buf);
	}
	const std::vector<CvPreGame::CustomOption>& mo = CvPreGame::GetMapOptions();
	for(std::vector<CvPreGame::CustomOption>::const_iterator it = mo.begin(); it != mo.end(); ++it)
	{
		size_t bytes = 0;
		_snprintf_s(buf, sizeof(buf), _TRUNCATE, "  mapoption %s=%d", it->GetName(bytes), it->GetValue());
		HTraceRaw(buf);
	}
	for(int v = 0; v < GC.getNumVictoryInfos(); v++)
	{
		_snprintf_s(buf, sizeof(buf), _TRUNCATE, "  victory %d=%d", v, (int)CvPreGame::isVictory((VictoryTypes)v));
		HTraceRaw(buf);
	}
	const CvPreGame::PackageIDList& dlc = CvPreGame::getDLCAllowed();
	_snprintf_s(buf, sizeof(buf), _TRUNCATE, "  dlcallowed count=%d", (int)dlc.size());
	HTraceRaw(buf);
}

class HTraceScriptSystem : public ICvEngineScriptSystem1
{
public:
	ICvEngineScriptSystem1* m_p;
	HTraceScriptSystem(ICvEngineScriptSystem1* p) : m_p(p) {}
protected:

public:
	lua_State* CreateLuaThread(const char* szName) { lua_State* r = m_p->CreateLuaThread(szName); HTraceF("E:Lua::CreateLuaThread", "(%s)", (szName ? szName : "(null)")); return r; }
	void FreeLuaThread(lua_State* a0) { m_p->FreeLuaThread(a0); HTraceF("E:Lua::FreeLuaThread", "(?)"); }
	bool LoadFile(lua_State* L, const char* szFilename) { bool r = m_p->LoadFile(L, szFilename); HTraceF("E:Lua::LoadFile", "(?,%s) -> %d", (szFilename ? szFilename : "(null)"), (int)r); return r; }
	ICvEngineScriptSystemArgs1* CreateArgs() { ICvEngineScriptSystemArgs1* r = m_p->CreateArgs(); HTraceF("E:Lua::CreateArgs", "()"); return r; }
	ICvEngineScriptSystemArgs1* CreateArgs(uint uiReserve) { ICvEngineScriptSystemArgs1* r = m_p->CreateArgs(uiReserve); HTraceF("E:Lua::CreateArgs", "(%d)", (int)uiReserve); return r; }
	void DestroyArgs(ICvEngineScriptSystemArgs1* pkArgs) { m_p->DestroyArgs(pkArgs); HTraceF("E:Lua::DestroyArgs", "(?)"); }
	bool CallCFunction(lua_State* L, lua_CFunction func, void* args) { bool r = m_p->CallCFunction(L, func, args); HTraceF("E:Lua::CallCFunction", "(?,?,?) -> %d", (int)r); return r; }
	bool CallFunction(lua_State* L, unsigned int nArgs, unsigned int nRet) { bool r = m_p->CallFunction(L, nArgs, nRet); HTraceF("E:Lua::CallFunction", "(?,%d,%d) -> %d", (int)nArgs, (int)nRet, (int)r); return r; }
	bool CallHook(const char* szName, ICvEngineScriptSystemArgs1* args, bool& value) { bool r = m_p->CallHook(szName, args, value); HTraceF("E:Lua::CallHook", "(%s,?,?) -> %d", (szName ? szName : "(null)"), (int)r); return r; }
	bool CallAccumulator(const char* szName, ICvEngineScriptSystemArgs1* args, int& value) { bool r = m_p->CallAccumulator(szName, args, value); HTraceF("E:Lua::CallAccumulator", "(%s,?,?) -> %d", (szName ? szName : "(null)"), (int)r); return r; }
	bool CallAccumulator(const char* szName, ICvEngineScriptSystemArgs1* args, float& value) { bool r = m_p->CallAccumulator(szName, args, value); HTraceF("E:Lua::CallAccumulator", "(%s,?,?) -> %d", (szName ? szName : "(null)"), (int)r); return r; }
	bool CallTestAll(const char* szName, ICvEngineScriptSystemArgs1* args, bool& value) { bool r = m_p->CallTestAll(szName, args, value); HTraceF("E:Lua::CallTestAll", "(%s,?,?) -> %d", (szName ? szName : "(null)"), (int)r); return r; }
	bool CallTestAny(const char* szName, ICvEngineScriptSystemArgs1* args, bool& value) { bool r = m_p->CallTestAny(szName, args, value); HTraceF("E:Lua::CallTestAny", "(%s,?,?) -> %d", (szName ? szName : "(null)"), (int)r); return r; }
};
static HTraceScriptSystem* s_htScript = NULL;
ICvEngineScriptSystem1* HTraceWrapScript(ICvEngineScriptSystem1* p) { if(!p) return NULL; if(!s_htScript || s_htScript->m_p != p) s_htScript = new HTraceScriptSystem(p); return s_htScript; }
class HTraceEngineUtility : public ICvEngineUtility4
{
public:
	ICvEngineUtility4* m_p;
	HTraceEngineUtility(ICvEngineUtility4* p) : m_p(p) {}
	void* DLLCALL QueryInterface(GUID g) { void* r = m_p->QueryInterface(g); HTraceF("E:Util::QueryInterface", "() -> %d", r ? 1 : 0); return r ? (void*)this : NULL; }
protected:
	void DLLCALL Destroy() { HTraceF("E:Util::Destroy", "()"); delete m_p; m_p = NULL; }
public:
	CvDLLInterfaceIFaceBase* getInterfaceIFace() { CvDLLInterfaceIFaceBase* r = m_p->getInterfaceIFace(); HTraceF("E:Util::getInterfaceIFace", "()"); return r; }
	ICvEngineScriptSystem1* GetScriptSystem() { ICvEngineScriptSystem1* r = m_p->GetScriptSystem(); HTraceF("E:Util::GetScriptSystem", "() -> %d", r ? 1 : 0); return HTraceWrapScript(r); }
	void reset() { m_p->reset(); HTraceF("E:Util::reset", "()"); }
	void DoMapSetup(int iWorldNumPlots) { m_p->DoMapSetup(iWorldNumPlots); HTraceF("E:Util::DoMapSetup", "(%d)", (int)iWorldNumPlots); }
	void DoTurn() { m_p->DoTurn(); HTraceF("E:Util::DoTurn", "()"); }
	bool IsHost() const { bool r = m_p->IsHost(); HTraceF("E:Util::IsHost", "() -> %d", (int)r); return r; }
	bool IsPlayerConnected(PlayerTypes playerId) { bool r = m_p->IsPlayerConnected(playerId); HTraceF("E:Util::IsPlayerConnected", "(%d) -> %d", (int)playerId, (int)r); return r; }
	Database::Connection* GetModsDatabase() { Database::Connection* r = m_p->GetModsDatabase(); HTraceF("E:Util::GetModsDatabase", "()"); return r; }
	bool IsModActivated(const char* szModID) { bool r = m_p->IsModActivated(szModID); HTraceF("E:Util::IsModActivated", "(%s) -> %d", (szModID ? szModID : "(null)"), (int)r); return r; }
	bool IsModActivated(const char* szModID, int iVersion) { bool r = m_p->IsModActivated(szModID, iVersion); HTraceF("E:Util::IsModActivated", "(%s,%d) -> %d", (szModID ? szModID : "(null)"), (int)iVersion, (int)r); return r; }
	bool IsDLCValid(const GUID& kID) const { bool r = m_p->IsDLCValid(kID); HTraceF("E:Util::IsDLCValid", "(?) -> %d", (int)r); return r; }
	int getAssignedNetworkID(int iPlayerID) { int r = m_p->getAssignedNetworkID(iPlayerID); HTraceF("E:Util::getAssignedNetworkID", "(%d) -> %d", (int)iPlayerID, (int)r); return r; }
	bool IsPitbossHost() const { bool r = m_p->IsPitbossHost(); HTraceF("E:Util::IsPitbossHost", "() -> %d", (int)r); return r; }
	CvString GetPitbossSmtpHost() const { CvString r = m_p->GetPitbossSmtpHost(); HTraceF("E:Util::GetPitbossSmtpHost", "() -> %s", r.c_str()); return r; }
	CvString GetPitbossSmtpLogin() const { CvString r = m_p->GetPitbossSmtpLogin(); HTraceF("E:Util::GetPitbossSmtpLogin", "() -> %s", r.c_str()); return r; }
	CvString GetPitbossSmtpPassword() const { CvString r = m_p->GetPitbossSmtpPassword(); HTraceF("E:Util::GetPitbossSmtpPassword", "() -> %s", r.c_str()); return r; }
	CvString GetPitbossEmail() const { CvString r = m_p->GetPitbossEmail(); HTraceF("E:Util::GetPitbossEmail", "() -> %s", r.c_str()); return r; }
	void netMessageDebugLog(const std::string & logMessage) const { m_p->netMessageDebugLog(logMessage); HTraceF("E:Util::netMessageDebugLog", "(?)"); }
	void sendPlayerInfo(PlayerTypes eActivePlayer) { m_p->sendPlayerInfo(eActivePlayer); HTraceF("E:Util::sendPlayerInfo", "(%d)", (int)eActivePlayer); }
	void sendGameInfo(const CvString& szGameName, const CvString& szAdminPassword) { m_p->sendGameInfo(szGameName, szAdminPassword); HTraceF("E:Util::sendGameInfo", "(%s,%s)", szGameName.c_str(), szAdminPassword.c_str()); }
	void sendPlayerOption(PlayerOptionTypes eOption, bool bValue) { m_p->sendPlayerOption(eOption, bValue); HTraceF("E:Util::sendPlayerOption", "(%d,%d)", (int)eOption, (int)bValue); }
	void sendExtendedGame() { m_p->sendExtendedGame(); HTraceF("E:Util::sendExtendedGame", "()"); }
	void SendFoundPantheon(PlayerTypes ePlayer, BeliefTypes eBelief) { m_p->SendFoundPantheon(ePlayer, eBelief); HTraceF("E:Util::SendFoundPantheon", "(%d,%d)", (int)ePlayer, (int)eBelief); }
	void SendFoundReligion(PlayerTypes ePlayer, ReligionTypes eReligion, const char* szCustomName, BeliefTypes eBelief1, BeliefTypes eBelief2, BeliefTypes eBelief3, BeliefTypes eBelief4, int iCityX, int iCityY) { m_p->SendFoundReligion(ePlayer, eReligion, szCustomName, eBelief1, eBelief2, eBelief3, eBelief4, iCityX, iCityY); HTraceF("E:Util::SendFoundReligion", "(%d,%d,%s,%d,%d,%d,%d,%d,%d)", (int)ePlayer, (int)eReligion, (szCustomName ? szCustomName : "(null)"), (int)eBelief1, (int)eBelief2, (int)eBelief3, (int)eBelief4, (int)iCityX, (int)iCityY); }
	void SendEnhanceReligion(PlayerTypes ePlayer, ReligionTypes eReligion, const char* szCustomName, BeliefTypes eBelief1, BeliefTypes eBelief2, int iCityX, int iCityY) { m_p->SendEnhanceReligion(ePlayer, eReligion, szCustomName, eBelief1, eBelief2, iCityX, iCityY); HTraceF("E:Util::SendEnhanceReligion", "(%d,%d,%s,%d,%d,%d,%d)", (int)ePlayer, (int)eReligion, (szCustomName ? szCustomName : "(null)"), (int)eBelief1, (int)eBelief2, (int)iCityX, (int)iCityY); }
	void SendMoveSpy(PlayerTypes ePlayer, int iSpyIndex, int iTargetPlayer, int iTargetCity, bool bAsDiplomat) { m_p->SendMoveSpy(ePlayer, iSpyIndex, iTargetPlayer, iTargetCity, bAsDiplomat); HTraceF("E:Util::SendMoveSpy", "(%d,%d,%d,%d,%d)", (int)ePlayer, (int)iSpyIndex, (int)iTargetPlayer, (int)iTargetCity, (int)bAsDiplomat); }
	void SendStageCoup(PlayerTypes eSpyPlayer, int iSpyIndex) { m_p->SendStageCoup(eSpyPlayer, iSpyIndex); HTraceF("E:Util::SendStageCoup", "(%d,%d)", (int)eSpyPlayer, (int)iSpyIndex); }
	void SendFaithPurchase(PlayerTypes ePlayer, FaithPurchaseTypes eFaithPurchaseType, int iFaithPurchaseIndex) { m_p->SendFaithPurchase(ePlayer, eFaithPurchaseType, iFaithPurchaseIndex); HTraceF("E:Util::SendFaithPurchase", "(%d,%d,%d)", (int)ePlayer, (int)eFaithPurchaseType, (int)iFaithPurchaseIndex); }
	void sendAutoMoves() { m_p->sendAutoMoves(); HTraceF("E:Util::sendAutoMoves", "()"); }
	void sendTurnComplete() { m_p->sendTurnComplete(); HTraceF("E:Util::sendTurnComplete", "()"); }
	bool HasSentTurnComplete() { bool r = m_p->HasSentTurnComplete(); HTraceF("E:Util::HasSentTurnComplete", "() -> %d", (int)r); return r; }
	bool HasReceivedTurnComplete(PlayerTypes ePlayer) { bool r = m_p->HasReceivedTurnComplete(ePlayer); HTraceF("E:Util::HasReceivedTurnComplete", "(%d) -> %d", (int)ePlayer, (int)r); return r; }
	bool HasSentTurnAllComplete() { bool r = m_p->HasSentTurnAllComplete(); HTraceF("E:Util::HasSentTurnAllComplete", "() -> %d", (int)r); return r; }
	bool HasReceivedTurnAllComplete(PlayerTypes ePlayer) { bool r = m_p->HasReceivedTurnAllComplete(ePlayer); HTraceF("E:Util::HasReceivedTurnAllComplete", "(%d) -> %d", (int)ePlayer, (int)r); return r; }
	bool HasReceivedTurnAllCompleteFromAllPlayers() { bool r = m_p->HasReceivedTurnAllCompleteFromAllPlayers(); HTraceF("E:Util::HasReceivedTurnAllCompleteFromAllPlayers", "() -> %d", (int)r); return r; }
	bool sendTurnUnready() { bool r = m_p->sendTurnUnready(); HTraceF("E:Util::sendTurnUnready", "() -> %d", (int)r); return r; }
	void sendPushMission(int iUnitID, MissionTypes eMission, int iData1, int iData2, int iFlags, bool bShift) { m_p->sendPushMission(iUnitID, eMission, iData1, iData2, iFlags, bShift); HTraceF("E:Util::sendPushMission", "(%d,%d,%d,%d,%d,%d)", (int)iUnitID, (int)eMission, (int)iData1, (int)iData2, (int)iFlags, (int)bShift); }
	void sendAutoMission(int iUnitID) { m_p->sendAutoMission(iUnitID); HTraceF("E:Util::sendAutoMission", "(%d)", (int)iUnitID); }
	void sendDoCommand(int iUnitID, CommandTypes eCommand, int iData1, int iData2, bool bAlt) { m_p->sendDoCommand(iUnitID, eCommand, iData1, iData2, bAlt); HTraceF("E:Util::sendDoCommand", "(%d,%d,%d,%d,%d)", (int)iUnitID, (int)eCommand, (int)iData1, (int)iData2, (int)bAlt); }
	void sendPushOrder(int iCityID, OrderTypes eOrder, int iData, bool bAlt, bool bShift, bool bCtrl) { m_p->sendPushOrder(iCityID, eOrder, iData, bAlt, bShift, bCtrl); HTraceF("E:Util::sendPushOrder", "(%d,%d,%d,%d,%d,%d)", (int)iCityID, (int)eOrder, (int)iData, (int)bAlt, (int)bShift, (int)bCtrl); }
	void sendPopOrder(int iCity, int iNum) { m_p->sendPopOrder(iCity, iNum); HTraceF("E:Util::sendPopOrder", "(%d,%d)", (int)iCity, (int)iNum); }
	void sendSwapOrder(int iCity, int iNum0) { m_p->sendSwapOrder(iCity, iNum0); HTraceF("E:Util::sendSwapOrder", "(%d,%d)", (int)iCity, (int)iNum0); }
	void sendPurchase(int iCity, UnitTypes eUnitType, BuildingTypes eBuildingType, ProjectTypes eProjectType) { m_p->sendPurchase(iCity, eUnitType, eBuildingType, eProjectType); HTraceF("E:Util::sendPurchase", "(%d,%d,%d,%d)", (int)iCity, (int)eUnitType, (int)eBuildingType, (int)eProjectType); }
	void sendDoTask(int iCity, TaskTypes eTask, int iData1, int iData2, bool bOption, bool bAlt, bool bShift, bool bCtrl) { m_p->sendDoTask(iCity, eTask, iData1, iData2, bOption, bAlt, bShift, bCtrl); HTraceF("E:Util::sendDoTask", "(%d,%d,%d,%d,%d,%d,%d,%d)", (int)iCity, (int)eTask, (int)iData1, (int)iData2, (int)bOption, (int)bAlt, (int)bShift, (int)bCtrl); }
	void sendResearch(TechTypes eTech, int iDiscover, PlayerTypes ePlayerToStealFrom, bool bShift) { m_p->sendResearch(eTech, iDiscover, ePlayerToStealFrom, bShift); HTraceF("E:Util::sendResearch", "(%d,%d,%d,%d)", (int)eTech, (int)iDiscover, (int)ePlayerToStealFrom, (int)bShift); }
	void sendChat(const CvString& szChatString, ChatTargetTypes eTargetType, PlayerTypes toWho) { m_p->sendChat(szChatString, eTargetType, toWho); HTraceF("E:Util::sendChat", "(%s,%d,%d)", szChatString.c_str(), (int)eTargetType, (int)toWho); }
	void sendPing(int iX, int iY) { m_p->sendPing(iX, iY); HTraceF("E:Util::sendPing", "(%d,%d)", (int)iX, (int)iY); }
	void sendPause(int iPauseID) { m_p->sendPause(iPauseID); HTraceF("E:Util::sendPause", "(%d)", (int)iPauseID); }
	void sendChangeWar(TeamTypes iRivalTeam, bool bWar) { m_p->sendChangeWar(iRivalTeam, bWar); HTraceF("E:Util::sendChangeWar", "(%d,%d)", (int)iRivalTeam, (int)bWar); }
	void sendIgnoreWarning(TeamTypes iRivalTeam) { m_p->sendIgnoreWarning(iRivalTeam); HTraceF("E:Util::sendIgnoreWarning", "(%d)", (int)iRivalTeam); }
	void SendPledgeMinorProtection(PlayerTypes eMinor, bool bValue) { m_p->SendPledgeMinorProtection(eMinor, bValue); HTraceF("E:Util::SendPledgeMinorProtection", "(%d,%d)", (int)eMinor, (int)bValue); }
	void SendMinorNoUnitSpawning(PlayerTypes eMinor, bool bValue) { m_p->SendMinorNoUnitSpawning(eMinor, bValue); HTraceF("E:Util::SendMinorNoUnitSpawning", "(%d,%d)", (int)eMinor, (int)bValue); }
	void SendLiberateMinor(PlayerTypes eMinor, int iCityID) { m_p->SendLiberateMinor(eMinor, iCityID); HTraceF("E:Util::SendLiberateMinor", "(%d,%d)", (int)eMinor, (int)iCityID); }
	void sendUpdatePolicies(bool bNOTPolicyBranch, int iID, bool bValue) { m_p->sendUpdatePolicies(bNOTPolicyBranch, iID, bValue); HTraceF("E:Util::sendUpdatePolicies", "(%d,%d,%d)", (int)bNOTPolicyBranch, (int)iID, (int)bValue); }
	void SendDiploVote(PlayerTypes eVotePlayer) { m_p->SendDiploVote(eVotePlayer); HTraceF("E:Util::SendDiploVote", "(%d)", (int)eVotePlayer); }
	void sendLaunch(PlayerTypes ePlayer, VictoryTypes eVictory) { m_p->sendLaunch(ePlayer, eVictory); HTraceF("E:Util::sendLaunch", "(%d,%d)", (int)ePlayer, (int)eVictory); }
	void sendAdvancedStartAction(AdvancedStartActionTypes eAction, PlayerTypes ePlayer, int iX, int iY, int iData, bool bAdd) { m_p->sendAdvancedStartAction(eAction, ePlayer, iX, iY, iData, bAdd); HTraceF("E:Util::sendAdvancedStartAction", "(%d,%d,%d,%d,%d,%d)", (int)eAction, (int)ePlayer, (int)iX, (int)iY, (int)iData, (int)bAdd); }
	void sendMinorCivQuestNoInterest(PlayerTypes eMinor, bool bPeace) { m_p->sendMinorCivQuestNoInterest(eMinor, bPeace); HTraceF("E:Util::sendMinorCivQuestNoInterest", "(%d,%d)", (int)eMinor, (int)bPeace); }
	void sendMinorCivQuestCompleted(PlayerTypes eMinor, bool bPeace) { m_p->sendMinorCivQuestCompleted(eMinor, bPeace); HTraceF("E:Util::sendMinorCivQuestCompleted", "(%d,%d)", (int)eMinor, (int)bPeace); }
	void sendMinorCivIntrusion(PlayerTypes eMinor, int iOptionChosen) { m_p->sendMinorCivIntrusion(eMinor, iOptionChosen); HTraceF("E:Util::sendMinorCivIntrusion", "(%d,%d)", (int)eMinor, (int)iOptionChosen); }
	void sendMinorCivEnterTerritory(PlayerTypes eMinor) { m_p->sendMinorCivEnterTerritory(eMinor); HTraceF("E:Util::sendMinorCivEnterTerritory", "(%d)", (int)eMinor); }
	void sendBarbarianRansom(int iOptionChosen, int iUnitID) { m_p->sendBarbarianRansom(iOptionChosen, iUnitID); HTraceF("E:Util::sendBarbarianRansom", "(%d,%d)", (int)iOptionChosen, (int)iUnitID); }
	void sendGiftUnit(PlayerTypes eMinor, int iUnitID) { m_p->sendGiftUnit(eMinor, iUnitID); HTraceF("E:Util::sendGiftUnit", "(%d,%d)", (int)eMinor, (int)iUnitID); }
	void sendReturnCivilian(bool bReturn, PlayerTypes ePlayer, int iUnitID) { m_p->sendReturnCivilian(bReturn, ePlayer, iUnitID); HTraceF("E:Util::sendReturnCivilian", "(%d,%d,%d)", (int)bReturn, (int)ePlayer, (int)iUnitID); }
	void SendUpdateCityCitizens(int iCityID) { m_p->SendUpdateCityCitizens(iCityID); HTraceF("E:Util::SendUpdateCityCitizens", "(%d)", (int)iCityID); }
	void SendSellBuilding(int iCityID, BuildingTypes eBuilding) { m_p->SendSellBuilding(iCityID, eBuilding); HTraceF("E:Util::SendSellBuilding", "(%d,%d)", (int)iCityID, (int)eBuilding); }
	void SendRenameCity(int iCityID, CvString szNewName) { m_p->SendRenameCity(iCityID, szNewName); HTraceF("E:Util::SendRenameCity", "(%d,%s)", (int)iCityID, szNewName.c_str()); }
	void SendRenameUnit(int iUnitID, CvString szNewName) { m_p->SendRenameUnit(iUnitID, szNewName); HTraceF("E:Util::SendRenameUnit", "(%d,%s)", (int)iUnitID, szNewName.c_str()); }
	void sendPlayerHurry(HurryTypes eHurry) { m_p->sendPlayerHurry(eHurry); HTraceF("E:Util::sendPlayerHurry", "(%d)", (int)eHurry); }
	void sendSwapUnits(int iUnitID, MissionTypes eMission, int iData1, int iData2, int iFlags, bool bShift) { m_p->sendSwapUnits(iUnitID, eMission, iData1, iData2, iFlags, bShift); HTraceF("E:Util::sendSwapUnits", "(%d,%d,%d,%d,%d,%d)", (int)iUnitID, (int)eMission, (int)iData1, (int)iData2, (int)iFlags, (int)bShift); }
	void sendCityBuyPlot(int iCityID, int iX, int iY) { m_p->sendCityBuyPlot(iCityID, iX, iY); HTraceF("E:Util::sendCityBuyPlot", "(%d,%d,%d)", (int)iCityID, (int)iX, (int)iY); }
	void sendMinorPledgeProtection(PlayerTypes eMajor, PlayerTypes eMinor, bool bProtect, bool bPledgeNowBroken) { m_p->sendMinorPledgeProtection(eMajor, eMinor, bProtect, bPledgeNowBroken); HTraceF("E:Util::sendMinorPledgeProtection", "(%d,%d,%d,%d)", (int)eMajor, (int)eMinor, (int)bProtect, (int)bPledgeNowBroken); }
	void sendMinorGiftGold(PlayerTypes eMinor, int iGold) { m_p->sendMinorGiftGold(eMinor, iGold); HTraceF("E:Util::sendMinorGiftGold", "(%d,%d)", (int)eMinor, (int)iGold); }
	void sendMinorGiftTileImprovement(PlayerTypes eMajor, PlayerTypes eMinor, int iPlotX, int iPlotY) { m_p->sendMinorGiftTileImprovement(eMajor, eMinor, iPlotX, iPlotY); HTraceF("E:Util::sendMinorGiftTileImprovement", "(%d,%d,%d,%d)", (int)eMajor, (int)eMinor, (int)iPlotX, (int)iPlotY); }
	void sendMinorBullyGold(PlayerTypes eBully, PlayerTypes eMinor, int iGold) { m_p->sendMinorBullyGold(eBully, eMinor, iGold); HTraceF("E:Util::sendMinorBullyGold", "(%d,%d,%d)", (int)eBully, (int)eMinor, (int)iGold); }
	void sendMinorBullyUnit(PlayerTypes eBully, PlayerTypes eMinor, UnitTypes eUnitType) { m_p->sendMinorBullyUnit(eBully, eMinor, eUnitType); HTraceF("E:Util::sendMinorBullyUnit", "(%d,%d,%d)", (int)eBully, (int)eMinor, (int)eUnitType); }
	void sendMinorBuyout(PlayerTypes eMajor, PlayerTypes eMinor) { m_p->sendMinorBuyout(eMajor, eMinor); HTraceF("E:Util::sendMinorBuyout", "(%d,%d)", (int)eMajor, (int)eMinor); }
	void sendGreatPersonChoice(PlayerTypes ePlayer, UnitTypes eUnit) { m_p->sendGreatPersonChoice(ePlayer, eUnit); HTraceF("E:Util::sendGreatPersonChoice", "(%d,%d)", (int)ePlayer, (int)eUnit); }
	void sendMayaBonusChoice(PlayerTypes ePlayer, UnitTypes eUnit) { m_p->sendMayaBonusChoice(ePlayer, eUnit); HTraceF("E:Util::sendMayaBonusChoice", "(%d,%d)", (int)ePlayer, (int)eUnit); }
	void sendFaithGreatPersonChoice(PlayerTypes ePlayer, UnitTypes eUnit) { m_p->sendFaithGreatPersonChoice(ePlayer, eUnit); HTraceF("E:Util::sendFaithGreatPersonChoice", "(%d,%d)", (int)ePlayer, (int)eUnit); }
	void sendSetCityAIFocus(int iCityID, CityAIFocusTypes eFocus) { m_p->sendSetCityAIFocus(iCityID, eFocus); HTraceF("E:Util::sendSetCityAIFocus", "(%d,%d)", (int)iCityID, (int)eFocus); }
	void sendSetCityAvoidGrowth(int iCityID, bool bAvoidGrowth) { m_p->sendSetCityAvoidGrowth(iCityID, bAvoidGrowth); HTraceF("E:Util::sendSetCityAvoidGrowth", "(%d,%d)", (int)iCityID, (int)bAvoidGrowth); }
	void sendUnitSyncCheck(PlayerTypes playerId, int unitId, FMemoryStream & syncArchiveData, const std::vector<std::pair<std::string, std::string> > & a3) const { m_p->sendUnitSyncCheck(playerId, unitId, syncArchiveData, a3); HTraceF("E:Util::sendUnitSyncCheck", "(%d,%d,?,?)", (int)playerId, (int)unitId); }
	void sendPlotSyncCheck(PlayerTypes playerId, short plotX, short plotY, FMemoryStream & syncArchiveData, const std::vector<std::pair<std::string, std::string> > & a4) const { m_p->sendPlotSyncCheck(playerId, plotX, plotY, syncArchiveData, a4); HTraceF("E:Util::sendPlotSyncCheck", "(%d,%d,%d,?,?)", (int)playerId, (int)plotX, (int)plotY); }
	void sendCitySyncCheck(PlayerTypes playerId, int cityId, FMemoryStream & syncArchiveData, const std::vector<std::pair<std::string, std::string> > & a3) const { m_p->sendCitySyncCheck(playerId, cityId, syncArchiveData, a3); HTraceF("E:Util::sendCitySyncCheck", "(%d,%d,?,?)", (int)playerId, (int)cityId); }
	void sendRandomNumberGeneratorSyncCheck(PlayerTypes playerId, ICvRandom1* pRandomNumberGenerator) const { m_p->sendRandomNumberGeneratorSyncCheck(playerId, pRandomNumberGenerator); HTraceF("E:Util::sendRandomNumberGeneratorSyncCheck", "(%d,?)", (int)playerId); }
	void sendPlayerSyncCheck(PlayerTypes playerId, FMemoryStream & syncData, const std::vector<std::pair<std::string, std::string> > & a2) const { m_p->sendPlayerSyncCheck(playerId, syncData, a2); HTraceF("E:Util::sendPlayerSyncCheck", "(%d,?,?)", (int)playerId); }
	void sendFromUIDiploEvent(PlayerTypes eOtherPlayer, FromUIDiploEventTypes eEvent, int iArg1, int iArg2) { m_p->sendFromUIDiploEvent(eOtherPlayer, eEvent, iArg1, iArg2); HTraceF("E:Util::sendFromUIDiploEvent", "(%d,%d,%d,%d)", (int)eOtherPlayer, (int)eEvent, (int)iArg1, (int)iArg2); }
	void sendNetDealAccepted(PlayerTypes fromPlayer, PlayerTypes toPlayer, ICvDeal1* pDeal, int iDealValueToMe, int iValueImOffering, int iValueTheyreOffering) const { m_p->sendNetDealAccepted(fromPlayer, toPlayer, pDeal, iDealValueToMe, iValueImOffering, iValueTheyreOffering); HTraceF("E:Util::sendNetDealAccepted", "(%d,%d,?,%d,%d,%d)", (int)fromPlayer, (int)toPlayer, (int)iDealValueToMe, (int)iValueImOffering, (int)iValueTheyreOffering); }
	void sendNetDemandAccepted(PlayerTypes fromPlayer, PlayerTypes toPlayer, ICvDeal1* pDeal) const { m_p->sendNetDemandAccepted(fromPlayer, toPlayer, pDeal); HTraceF("E:Util::sendNetDemandAccepted", "(%d,%d,?)", (int)fromPlayer, (int)toPlayer); }
	void sendTurnReminder(PlayerTypes toPlayer) { m_p->sendTurnReminder(toPlayer); HTraceF("E:Util::sendTurnReminder", "(%d)", (int)toPlayer); }
	void sendGoodyChoice(PlayerTypes ePlayerID, int iPlotX, int iPlotY, GoodyTypes eGoody, int iUnitID) { m_p->sendGoodyChoice(ePlayerID, iPlotX, iPlotY, eGoody, iUnitID); HTraceF("E:Util::sendGoodyChoice", "(%d,%d,%d,%d,%d)", (int)ePlayerID, (int)iPlotX, (int)iPlotY, (int)eGoody, (int)iUnitID); }
	void sendSetSwappableGreatWork(PlayerTypes ePlayer, int iWorkClass, int iWorkIndex) { m_p->sendSetSwappableGreatWork(ePlayer, iWorkClass, iWorkIndex); HTraceF("E:Util::sendSetSwappableGreatWork", "(%d,%d,%d)", (int)ePlayer, (int)iWorkClass, (int)iWorkIndex); }
	void sendSwapGreatWorks(PlayerTypes ePlayer1, int iWork1, PlayerTypes ePlayer2, int iWork2) { m_p->sendSwapGreatWorks(ePlayer1, iWork1, ePlayer2, iWork2); HTraceF("E:Util::sendSwapGreatWorks", "(%d,%d,%d,%d)", (int)ePlayer1, (int)iWork1, (int)ePlayer2, (int)iWork2); }
	void sendMoveGreatWorks(PlayerTypes ePlayer, int iCity1, int iBuildingClass1, int iWorkIndex1, int iCity2, int iBuildingClass2, int iWorkIndex2) { m_p->sendMoveGreatWorks(ePlayer, iCity1, iBuildingClass1, iWorkIndex1, iCity2, iBuildingClass2, iWorkIndex2); HTraceF("E:Util::sendMoveGreatWorks", "(%d,%d,%d,%d,%d,%d,%d)", (int)ePlayer, (int)iCity1, (int)iBuildingClass1, (int)iWorkIndex1, (int)iCity2, (int)iBuildingClass2, (int)iWorkIndex2); }
	void netDisconnect() { m_p->netDisconnect(); HTraceF("E:Util::netDisconnect", "()"); }
	void sendPlayerInitialAIProcessed() const { m_p->sendPlayerInitialAIProcessed(); HTraceF("E:Util::sendPlayerInitialAIProcessed", "()"); }
	void hotJoinComplete() const { m_p->hotJoinComplete(); HTraceF("E:Util::hotJoinComplete", "()"); }
	bool allAIProcessedThisTurn() const { bool r = m_p->allAIProcessedThisTurn(); HTraceF("E:Util::allAIProcessedThisTurn", "() -> %d", (int)r); return r; }
	int getMillisecsPerTurn() { int r = m_p->getMillisecsPerTurn(); HTraceF("E:Util::getMillisecsPerTurn", "() -> %d", (int)r); return r; }
	float getSecsPerTurn() { float r = m_p->getSecsPerTurn(); HTraceF("E:Util::getSecsPerTurn", "() -> %g", (double)r); return r; }
	int getTurnsPerSecond() { int r = m_p->getTurnsPerSecond(); HTraceF("E:Util::getTurnsPerSecond", "() -> %d", (int)r); return r; }
	int getTurnsPerMinute() { int r = m_p->getTurnsPerMinute(); HTraceF("E:Util::getTurnsPerMinute", "() -> %d", (int)r); return r; }
	bool CanAdvanceTurn() { bool r = m_p->CanAdvanceTurn(); HTraceF("E:Util::CanAdvanceTurn", "() -> %d", (int)r); return r; }
	void openSlot(PlayerTypes eID) { m_p->openSlot(eID); HTraceF("E:Util::openSlot", "(%d)", (int)eID); }
	void closeSlot(PlayerTypes eID) { m_p->closeSlot(eID); HTraceF("E:Util::closeSlot", "(%d)", (int)eID); }
	CvString getMapScriptName() { CvString r = m_p->getMapScriptName(); HTraceF("E:Util::getMapScriptName", "() -> %s", r.c_str()); return r; }
	bool getTransferredMap() { bool r = m_p->getTransferredMap(); HTraceF("E:Util::getTransferredMap", "() -> %d", (int)r); return r; }
	bool isWBMapScript() { bool r = m_p->isWBMapScript(); HTraceF("E:Util::isWBMapScript", "() -> %d", (int)r); return r; }
	bool isWBMapNoPlayers() { bool r = m_p->isWBMapNoPlayers(); HTraceF("E:Util::isWBMapNoPlayers", "() -> %d", (int)r); return r; }
	CvString getPlayerName(int iIndex, uint uiForm) { CvString r = m_p->getPlayerName(iIndex, uiForm); HTraceF("E:Util::getPlayerName", "(%d,%d) -> %s", (int)iIndex, (int)uiForm, r.c_str()); return r; }
	CvString getPlayerNameKey(int iIndex) { CvString r = m_p->getPlayerNameKey(iIndex); HTraceF("E:Util::getPlayerNameKey", "(%d) -> %s", (int)iIndex, r.c_str()); return r; }
	CvString getPlayerDisplayNickName(int iIndex) { CvString r = m_p->getPlayerDisplayNickName(iIndex); HTraceF("E:Util::getPlayerDisplayNickName", "(%d) -> %s", (int)iIndex, r.c_str()); return r; }
	CvString getCivDescription(int iIndex, uint uiForm) { CvString r = m_p->getCivDescription(iIndex, uiForm); HTraceF("E:Util::getCivDescription", "(%d,%d) -> %s", (int)iIndex, (int)uiForm, r.c_str()); return r; }
	CvString getCivDescriptionKey(int iIndex) { CvString r = m_p->getCivDescriptionKey(iIndex); HTraceF("E:Util::getCivDescriptionKey", "(%d) -> %s", (int)iIndex, r.c_str()); return r; }
	CvString getCivShortDesc(int iIndex, uint uiForm) { CvString r = m_p->getCivShortDesc(iIndex, uiForm); HTraceF("E:Util::getCivShortDesc", "(%d,%d) -> %s", (int)iIndex, (int)uiForm, r.c_str()); return r; }
	CvString getCivShortDescKey(int iIndex) { CvString r = m_p->getCivShortDescKey(iIndex); HTraceF("E:Util::getCivShortDescKey", "(%d) -> %s", (int)iIndex, r.c_str()); return r; }
	CvString getCivAdjective(int iIndex, uint uiForm) { CvString r = m_p->getCivAdjective(iIndex, uiForm); HTraceF("E:Util::getCivAdjective", "(%d,%d) -> %s", (int)iIndex, (int)uiForm, r.c_str()); return r; }
	CvString getCivAdjectiveKey(int iIndex) { CvString r = m_p->getCivAdjectiveKey(iIndex); HTraceF("E:Util::getCivAdjectiveKey", "(%d) -> %s", (int)iIndex, r.c_str()); return r; }
	void stripSpecialCharacters(CvString& szName) { m_p->stripSpecialCharacters(szName); HTraceF("E:Util::stripSpecialCharacters", "(%s)", szName.c_str()); }
	void InitGlobals() { m_p->InitGlobals(); HTraceF("E:Util::InitGlobals", "()"); }
	void UninitGlobals() { m_p->UninitGlobals(); HTraceF("E:Util::UninitGlobals", "()"); }
	void SetDone(bool bDone) { m_p->SetDone(bDone); HTraceF("E:Util::SetDone", "(%d)", (int)bDone); }
	bool GetDone() { bool r = m_p->GetDone(); HTraceF("E:Util::GetDone", "() -> %d", (int)r); return r; }
	bool GetAutorun() { bool r = m_p->GetAutorun(); HTraceF("E:Util::GetAutorun", "() -> %d", (int)r); return r; }
	int GetAudioTagIndex(const char* szTag, int iScriptType) { int r = m_p->GetAudioTagIndex(szTag, iScriptType); HTraceF("E:Util::GetAudioTagIndex", "(%s,%d) -> %d", (szTag ? szTag : "(null)"), (int)iScriptType, (int)r); return r; }
	bool altKey() { bool r = m_p->altKey(); HTraceF("E:Util::altKey", "() -> %d", (int)r); return r; }
	bool shiftKey() { bool r = m_p->shiftKey(); HTraceF("E:Util::shiftKey", "() -> %d", (int)r); return r; }
	bool ctrlKey() { bool r = m_p->ctrlKey(); HTraceF("E:Util::ctrlKey", "() -> %d", (int)r); return r; }
	void EnumerateFiles(EnumeratedFilesList& files, const char* szFolder, const size_t lenFolder, const char* szPattern, const size_t lenPattern, const bool bRecursive) { m_p->EnumerateFiles(files, szFolder, lenFolder, szPattern, lenPattern, bRecursive); HTraceF("E:Util::EnumerateFiles", "(?,%s,?,%s,?,%d)", (szFolder ? szFolder : "(null)"), (szPattern ? szPattern : "(null)"), (int)bRecursive); }
	void ReleaseEnumeratedFilesList(EnumeratedFilesList & files) { m_p->ReleaseEnumeratedFilesList(files); HTraceF("E:Util::ReleaseEnumeratedFilesList", "(?)"); }
	void SaveGame(SaveGameTypes eSaveGame) { m_p->SaveGame(eSaveGame); HTraceF("E:Util::SaveGame", "(%d)", (int)eSaveGame); }
	void LoadGame() { m_p->LoadGame(); HTraceF("E:Util::LoadGame", "()"); }
	void AutoSave(bool bInitial, bool bPostTurn) { m_p->AutoSave(bInitial, bPostTurn); HTraceF("E:Util::AutoSave", "(%d,%d)", (int)bInitial, (int)bPostTurn); }
	bool saveReplay() { bool r = m_p->saveReplay(); HTraceF("E:Util::saveReplay", "() -> %d", (int)r); return r; }
	void QuickSave() { m_p->QuickSave(); HTraceF("E:Util::QuickSave", "()"); }
	void QuickLoad() { m_p->QuickLoad(); HTraceF("E:Util::QuickLoad", "()"); }
	void sendPbemTurn(PlayerTypes ePlayer) { m_p->sendPbemTurn(ePlayer); HTraceF("E:Util::sendPbemTurn", "(%d)", (int)ePlayer); }
	void getPassword(PlayerTypes ePlayer) { m_p->getPassword(ePlayer); HTraceF("E:Util::getPassword", "(%d)", (int)ePlayer); }
	void RestartGame() { m_p->RestartGame(); HTraceF("E:Util::RestartGame", "()"); }
	bool getPlayerOption(PlayerOptionTypes ePlayerOption) { bool r = m_p->getPlayerOption(ePlayerOption); HTraceF("E:Util::getPlayerOption", "(%d) -> %d", (int)ePlayerOption, (int)r); return r; }
	const char* GetCacheFolderPath() { const char* r = m_p->GetCacheFolderPath(); HTraceF("E:Util::GetCacheFolderPath", "() -> %s", (r ? r : "(null)")); return r; }
	void GameplayEraChanged(PlayerTypes playerID, EraTypes newEra) { m_p->GameplayEraChanged(playerID, newEra); HTraceF("E:Util::GameplayEraChanged", "(%d,%d)", (int)playerID, (int)newEra); }
	void GameplayBridgeChanged(bool bBridge, unsigned char newBridgeStyle) { m_p->GameplayBridgeChanged(bBridge, newBridgeStyle); HTraceF("E:Util::GameplayBridgeChanged", "(%d,%d)", (int)bBridge, (int)newBridgeStyle); }
	void GameplayUnitCreated(ICvUnit1* pThisUnit) { m_p->GameplayUnitCreated(pThisUnit); HTraceF("E:Util::GameplayUnitCreated", "(?)"); }
	void GameplayUnitMoved(ICvUnit1* pThisUnit, const CvPlotIndexVector& kPlots) { m_p->GameplayUnitMoved(pThisUnit, kPlots); HTraceF("E:Util::GameplayUnitMoved", "(?,?)"); }
	void GameplayUnitTeleported(ICvUnit1* pThisUnit, ICvPlot1* pThisPlot) { m_p->GameplayUnitTeleported(pThisUnit, pThisPlot); HTraceF("E:Util::GameplayUnitTeleported", "(?,?)"); }
	void GameplayUnitDestroyed(ICvUnit1* pThisUnit) { m_p->GameplayUnitDestroyed(pThisUnit); HTraceF("E:Util::GameplayUnitDestroyed", "(?)"); }
	void GameplayUnitDestroyedInCombat(ICvUnit1* pUnit) { m_p->GameplayUnitDestroyedInCombat(pUnit); HTraceF("E:Util::GameplayUnitDestroyedInCombat", "(?)"); }
	void GameplayUnitSetDamage(ICvUnit1* pThisUnit, int iDamage, int iPreviousDamage) { m_p->GameplayUnitSetDamage(pThisUnit, iDamage, iPreviousDamage); HTraceF("E:Util::GameplayUnitSetDamage", "(?,%d,%d)", (int)iDamage, (int)iPreviousDamage); }
	void GameplayUnitFortify(ICvUnit1* pThisUnit, bool bFortify) { m_p->GameplayUnitFortify(pThisUnit, bFortify); HTraceF("E:Util::GameplayUnitFortify", "(?,%d)", (int)bFortify); }
	void GameplayUnitWork(ICvUnit1* pThisUnit, int iWorkType) { m_p->GameplayUnitWork(pThisUnit, iWorkType); HTraceF("E:Util::GameplayUnitWork", "(?,%d)", (int)iWorkType); }
	void GameplayUnitParadrop(ICvUnit1* pThisUnit) { m_p->GameplayUnitParadrop(pThisUnit); HTraceF("E:Util::GameplayUnitParadrop", "(?)"); }
	void GameplayUnitActivate(ICvUnit1* pThisUnit) { m_p->GameplayUnitActivate(pThisUnit); HTraceF("E:Util::GameplayUnitActivate", "(?)"); }
	void GameplayUnitEmbark(ICvUnit1* pThisUnit, bool bEmbark) { m_p->GameplayUnitEmbark(pThisUnit, bEmbark); HTraceF("E:Util::GameplayUnitEmbark", "(?,%d)", (int)bEmbark); }
	void GameplayUnitGarrison(ICvUnit1* pThisUnit, bool bGarrison) { m_p->GameplayUnitGarrison(pThisUnit, bGarrison); HTraceF("E:Util::GameplayUnitGarrison", "(?,%d)", (int)bGarrison); }
	void GameplayUnitShouldDimFlag(ICvUnit1* pThisUnit, bool bDim) { m_p->GameplayUnitShouldDimFlag(pThisUnit, bDim); HTraceF("E:Util::GameplayUnitShouldDimFlag", "(?,%d)", (int)bDim); }
	void GameplayUnitMarkThreatening(ICvUnit1* pThisUnit, bool bMark) { m_p->GameplayUnitMarkThreatening(pThisUnit, bMark); HTraceF("E:Util::GameplayUnitMarkThreatening", "(?,%d)", (int)bMark); }
	void GameplayUnitVisibility(ICvUnit1* pThisUnit, bool bVisible, bool bChangeInvisibility, const float fBlendTime) { m_p->GameplayUnitVisibility(pThisUnit, bVisible, bChangeInvisibility, fBlendTime); HTraceF("E:Util::GameplayUnitVisibility", "(?,%d,%d,%g)", (int)bVisible, (int)bChangeInvisibility, (double)fBlendTime); }
	uint GameplayUnitCombat(ICvCombatInfo1* pCombatInfo) { uint r = m_p->GameplayUnitCombat(pCombatInfo); HTraceF("E:Util::GameplayUnitCombat", "(?) -> %d", (int)r); return r; }
	void GameplayCityCreated(ICvCity1* pThisCity, EraTypes eCurrentEra) { m_p->GameplayCityCreated(pThisCity, eCurrentEra); HTraceF("E:Util::GameplayCityCreated", "(?,%d)", (int)eCurrentEra); }
	void GameplayCityDestroyed(ICvCity1* pThisCity, PlayerTypes eNewOwner) { m_p->GameplayCityDestroyed(pThisCity, eNewOwner); HTraceF("E:Util::GameplayCityDestroyed", "(?,%d)", (int)eNewOwner); }
	void GameplayCityCaptured(ICvCity1* pThisCity, PlayerTypes eNewOwner) { m_p->GameplayCityCaptured(pThisCity, eNewOwner); HTraceF("E:Util::GameplayCityCaptured", "(?,%d)", (int)eNewOwner); }
	void GameplayCitySetDamage(ICvCity1* pThisCity, int iDamage, int iPreviousDamage) { m_p->GameplayCitySetDamage(pThisCity, iDamage, iPreviousDamage); HTraceF("E:Util::GameplayCitySetDamage", "(?,%d,%d)", (int)iDamage, (int)iPreviousDamage); }
	void GameplayCityPopulationChanged(ICvCity1* pThisCity, int newPopulation) { m_p->GameplayCityPopulationChanged(pThisCity, newPopulation); HTraceF("E:Util::GameplayCityPopulationChanged", "(?,%d)", (int)newPopulation); }
	uint GameplayCityCombat(ICvCombatInfo1* pInfo) { uint r = m_p->GameplayCityCombat(pInfo); HTraceF("E:Util::GameplayCityCombat", "(?) -> %d", (int)r); return r; }
	void GameplayUnitMissionEnd(ICvUnit1* pThisUnit) { m_p->GameplayUnitMissionEnd(pThisUnit); HTraceF("E:Util::GameplayUnitMissionEnd", "(?)"); }
	void GameplayUnitRebased(ICvUnit1* pThisUnit, ICvPlot1* pOldPlot, ICvPlot1* pThisPlot) { m_p->GameplayUnitRebased(pThisUnit, pOldPlot, pThisPlot); HTraceF("E:Util::GameplayUnitRebased", "(?,?,?)"); }
	void GameplayUnitResetAnimationState(ICvUnit1* pThisUnit) { m_p->GameplayUnitResetAnimationState(pThisUnit); HTraceF("E:Util::GameplayUnitResetAnimationState", "(?)"); }
	void GameplayTechAcquired(TeamTypes eTeam, TechTypes eTech) { m_p->GameplayTechAcquired(eTeam, eTech); HTraceF("E:Util::GameplayTechAcquired", "(%d,%d)", (int)eTeam, (int)eTech); }
	void GameplayFeatureChanged(ICvPlot1* pThisPlot, FeatureTypes newFeature) { m_p->GameplayFeatureChanged(pThisPlot, newFeature); HTraceF("E:Util::GameplayFeatureChanged", "(?,%d)", (int)newFeature); }
	void GameplayPlotStateChange(const ICvPlot1* pThisPlot, const ResourceTypes eRevealedResource, const ImprovementTypes eRevealedImprovement, const int iRevealedImprovementState, const RouteTypes eRevealedRoute, const int iRouteState) { m_p->GameplayPlotStateChange(pThisPlot, eRevealedResource, eRevealedImprovement, iRevealedImprovementState, eRevealedRoute, iRouteState); HTraceF("E:Util::GameplayPlotStateChange", "(?,%d,%d,%d,%d,%d)", (int)eRevealedResource, (int)eRevealedImprovement, (int)iRevealedImprovementState, (int)eRevealedRoute, (int)iRouteState); }
	void GameplayPlotIconStateChange(const ICvPlot1* pThisPlot, const ResourceTypes eRevealedResource, const ImprovementTypes eRevealedImprovement, const int iRevealedImprovementState) { m_p->GameplayPlotIconStateChange(pThisPlot, eRevealedResource, eRevealedImprovement, iRevealedImprovementState); HTraceF("E:Util::GameplayPlotIconStateChange", "(?,%d,%d,%d)", (int)eRevealedResource, (int)eRevealedImprovement, (int)iRevealedImprovementState); }
	void GameplayNaturalWonderRevealed(ICvPlot1* pThisPlot) { m_p->GameplayNaturalWonderRevealed(pThisPlot); HTraceF("E:Util::GameplayNaturalWonderRevealed", "(?)"); }
	void GameplayWallCreated(ICvPlot1* pThisPlot) { m_p->GameplayWallCreated(pThisPlot); HTraceF("E:Util::GameplayWallCreated", "(?)"); }
	void GameplayDoFX(ICvPlot1* pThisPlot, int iFXType) { m_p->GameplayDoFX(pThisPlot, iFXType); HTraceF("E:Util::GameplayDoFX", "(?,%d)", (int)iFXType); }
	void GameplayFOWChanged(int x, int y, int eFOWType, bool bSetAll) { m_p->GameplayFOWChanged(x, y, eFOWType, bSetAll); HTraceF("E:Util::GameplayFOWChanged", "(%d,%d,%d,%d)", (int)x, (int)y, (int)eFOWType, (int)bSetAll); }
	void GameplayYieldMightHaveChanged(ICvPlot1* pThisPlot) { m_p->GameplayYieldMightHaveChanged(pThisPlot); HTraceF("E:Util::GameplayYieldMightHaveChanged", "(?)"); }
	void NotifyAILeadersInGame() { m_p->NotifyAILeadersInGame(); HTraceF("E:Util::NotifyAILeadersInGame", "()"); }
	void NotifySpecificAILeaderInGame(PlayerTypes ePlayer) { m_p->NotifySpecificAILeaderInGame(ePlayer); HTraceF("E:Util::NotifySpecificAILeaderInGame", "(%d)", (int)ePlayer); }
	void GameplayWarStateChanged(TeamTypes eTeam1, TeamTypes eTeam2, bool bWar) { m_p->GameplayWarStateChanged(eTeam1, eTeam2, bWar); HTraceF("E:Util::GameplayWarStateChanged", "(%d,%d,%d)", (int)eTeam1, (int)eTeam2, (int)bWar); }
	void DoClearDiplomacyTradeTable() { m_p->DoClearDiplomacyTradeTable(); HTraceF("E:Util::DoClearDiplomacyTradeTable", "()"); }
	void GameplayDiplomacyAILeaderMessage(PlayerTypes ePlayer, DiploUIStateTypes eDiploUIState, const char* szLeaderMessage, LeaderheadAnimationTypes eAction, int iData1) { m_p->GameplayDiplomacyAILeaderMessage(ePlayer, eDiploUIState, szLeaderMessage, eAction, iData1); HTraceF("E:Util::GameplayDiplomacyAILeaderMessage", "(%d,%d,%s,%d,%d)", (int)ePlayer, (int)eDiploUIState, (szLeaderMessage ? szLeaderMessage : "(null)"), (int)eAction, (int)iData1); }
	void GameplayMetTeam(TeamTypes eMyTeam, TeamTypes eTheirTeam) { m_p->GameplayMetTeam(eMyTeam, eTheirTeam); HTraceF("E:Util::GameplayMetTeam", "(%d,%d)", (int)eMyTeam, (int)eTheirTeam); }
	void NetMessageDebug(const std::string & a0) const { m_p->NetMessageDebug(a0); HTraceF("E:Util::NetMessageDebug", "(?)"); }
	void endTurnTimerLength(float lengthInSeconds) { m_p->endTurnTimerLength(lengthInSeconds); HTraceF("E:Util::endTurnTimerLength", "(%g)", (double)lengthInSeconds); }
	float endTurnTimerLength() const { float r = m_p->endTurnTimerLength(); HTraceF("E:Util::endTurnTimerLength", "() -> %g", (double)r); return r; }
	void GameplayWonderCreated(PlayerTypes ePlayerID, ICvPlot1* pThisPlot, BuildingTypes eBuildingIndex, int iState) { m_p->GameplayWonderCreated(ePlayerID, pThisPlot, eBuildingIndex, iState); HTraceF("E:Util::GameplayWonderCreated", "(%d,?,%d,%d)", (int)ePlayerID, (int)eBuildingIndex, (int)iState); }
	void GameplayWonderEdited(PlayerTypes ePlayerID, ICvPlot1* pThisPlot, BuildingTypes eBuildingIndex, int iState) { m_p->GameplayWonderEdited(ePlayerID, pThisPlot, eBuildingIndex, iState); HTraceF("E:Util::GameplayWonderEdited", "(%d,?,%d,%d)", (int)ePlayerID, (int)eBuildingIndex, (int)iState); }
	void GameplayWonderRemoved(PlayerTypes ePlayerID, ICvPlot1* pThisPlot, BuildingTypes eBuildingIndex) { m_p->GameplayWonderRemoved(ePlayerID, pThisPlot, eBuildingIndex); HTraceF("E:Util::GameplayWonderRemoved", "(%d,?,%d)", (int)ePlayerID, (int)eBuildingIndex); }
	void GameplaySpaceshipCreated(ICvPlot1* pThisPlot, int iState) { m_p->GameplaySpaceshipCreated(pThisPlot, iState); HTraceF("E:Util::GameplaySpaceshipCreated", "(?,%d)", (int)iState); }
	void GameplaySpaceshipEdited(ICvPlot1* pThisPlot, int iState) { m_p->GameplaySpaceshipEdited(pThisPlot, iState); HTraceF("E:Util::GameplaySpaceshipEdited", "(?,%d)", (int)iState); }
	void GameplaySpaceshipRemoved(ICvPlot1* pThisPlot) { m_p->GameplaySpaceshipRemoved(pThisPlot); HTraceF("E:Util::GameplaySpaceshipRemoved", "(?)"); }
	void GameplayOpenOptionsScreen() { m_p->GameplayOpenOptionsScreen(); HTraceF("E:Util::GameplayOpenOptionsScreen", "()"); }
	void GameplaySearchForPediaEntry(const char * c) { m_p->GameplaySearchForPediaEntry(c); HTraceF("E:Util::GameplaySearchForPediaEntry", "(%s)", (c ? c : "(null)")); }
	void GameplayOpenInfoCorner(int iInfoCornerID) { m_p->GameplayOpenInfoCorner(iInfoCornerID); HTraceF("E:Util::GameplayOpenInfoCorner", "(%d)", (int)iInfoCornerID); }
	void GameplayWorldAnchor(GenericWorldAnchorTypes eAnchor, bool bAdd, int iX, int iY, int iData1) { m_p->GameplayWorldAnchor(eAnchor, bAdd, iX, iY, iData1); HTraceF("E:Util::GameplayWorldAnchor", "(%d,%d,%d,%d,%d)", (int)eAnchor, (int)bAdd, (int)iX, (int)iY, (int)iData1); }
	void GameplayMinimapUnitSelect(int iX, int iY) { m_p->GameplayMinimapUnitSelect(iX, iY); HTraceF("E:Util::GameplayMinimapUnitSelect", "(%d,%d)", (int)iX, (int)iY); }
	void GameplayMinimapNotification(int iX, int iY, int iID) { m_p->GameplayMinimapNotification(iX, iY, iID); HTraceF("E:Util::GameplayMinimapNotification", "(%d,%d,%d)", (int)iX, (int)iY, (int)iID); }
	void GameplayGoldenAgeStarted() { m_p->GameplayGoldenAgeStarted(); HTraceF("E:Util::GameplayGoldenAgeStarted", "()"); }
	void GameplayGoldenAgeEnded() { m_p->GameplayGoldenAgeEnded(); HTraceF("E:Util::GameplayGoldenAgeEnded", "()"); }
	void GameplayTurnChanged(int iNewTurn) { m_p->GameplayTurnChanged(iNewTurn); HTraceF("E:Util::GameplayTurnChanged", "(%d)", (int)iNewTurn); }
	void GameplayActivePlayerChanged(PlayerTypes eNewPlayer) { m_p->GameplayActivePlayerChanged(eNewPlayer); HTraceF("E:Util::GameplayActivePlayerChanged", "(%d)", (int)eNewPlayer); }
	void PublishActivePlayer(PlayerTypes ePlayer, PlayerTypes eOldPlayer) { m_p->PublishActivePlayer(ePlayer, eOldPlayer); HTraceF("E:Util::PublishActivePlayer", "(%d,%d)", (int)ePlayer, (int)eOldPlayer); }
	void PublishNewGameTurn(int gameTurn) { m_p->PublishNewGameTurn(gameTurn); HTraceF("E:Util::PublishNewGameTurn", "(%d)", (int)gameTurn); }
	void UnlockAchievement(EAchievement eAchievement) { m_p->UnlockAchievement(eAchievement); HTraceF("E:Util::UnlockAchievement", "(%d)", (int)eAchievement); }
	bool IsAchievementUnlocked(EAchievement eAchievement) const { bool r = m_p->IsAchievementUnlocked(eAchievement); HTraceF("E:Util::IsAchievementUnlocked", "(%d) -> %d", (int)eAchievement, (int)r); return r; }
	bool GetSteamStat(ESteamStat eStat, int32 * pStat) const { bool r = m_p->GetSteamStat(eStat, pStat); HTraceF("E:Util::GetSteamStat", "(%d,?) -> %d", (int)eStat, (int)r); return r; }
	bool SetSteamStat(ESteamStat eStat, int32 nStat) { bool r = m_p->SetSteamStat(eStat, nStat); HTraceF("E:Util::SetSteamStat", "(%d,%d) -> %d", (int)eStat, (int)nStat, (int)r); return r; }
	bool IncrementSteamStat(ESteamStat eStat) { bool r = m_p->IncrementSteamStat(eStat); HTraceF("E:Util::IncrementSteamStat", "(%d) -> %d", (int)eStat, (int)r); return r; }
	bool IncrementSteamStatAndUnlock(ESteamStat eStat, int nThreshold, EAchievement eAchievement) { bool r = m_p->IncrementSteamStatAndUnlock(eStat, nThreshold, eAchievement); HTraceF("E:Util::IncrementSteamStatAndUnlock", "(%d,%d,%d) -> %d", (int)eStat, (int)nThreshold, (int)eAchievement, (int)r); return r; }
	void SetAdvisorBadAttackInterrupt(bool bValue) { m_p->SetAdvisorBadAttackInterrupt(bValue); HTraceF("E:Util::SetAdvisorBadAttackInterrupt", "(%d)", (int)bValue); }
	bool GetAdvisorBadAttackInterrupt() { bool r = m_p->GetAdvisorBadAttackInterrupt(); HTraceF("E:Util::GetAdvisorBadAttackInterrupt", "() -> %d", (int)r); return r; }
	void SetAdvisorCityAttackInterrupt(bool bValue) { m_p->SetAdvisorCityAttackInterrupt(bValue); HTraceF("E:Util::SetAdvisorCityAttackInterrupt", "(%d)", (int)bValue); }
	bool GetAdvisorCityAttackInterrupt() { bool r = m_p->GetAdvisorCityAttackInterrupt(); HTraceF("E:Util::GetAdvisorCityAttackInterrupt", "() -> %d", (int)r); return r; }
	int GetTutorialLevel() { int r = m_p->GetTutorialLevel(); HTraceF("E:Util::GetTutorialLevel", "() -> %d", (int)r); return r; }
	void ReseatPlayer(PlayerTypes p, bool bClosePlayersOldSlot) const { m_p->ReseatPlayer(p, bClosePlayersOldSlot); HTraceF("E:Util::ReseatPlayer", "(%d,%d)", (int)p, (int)bClosePlayersOldSlot); }
	bool IsNetPlayer(PlayerTypes p) const { bool r = m_p->IsNetPlayer(p); HTraceF("E:Util::IsNetPlayer", "(%d) -> %d", (int)p, (int)r); return r; }
	void SendGameDoTurnProcessed() const { m_p->SendGameDoTurnProcessed(); HTraceF("E:Util::SendGameDoTurnProcessed", "()"); }
	bool RecordVictoryInformation(int score) { bool r = m_p->RecordVictoryInformation(score); HTraceF("E:Util::RecordVictoryInformation", "(%d) -> %d", (int)score, (int)r); return r; }
	bool RecordLeaderboardScore(int score) { bool r = m_p->RecordLeaderboardScore(score); HTraceF("E:Util::RecordLeaderboardScore", "(%d) -> %d", (int)score, (int)r); return r; }
	bool TunerConnected() { bool r = m_p->TunerConnected(); HTraceF("E:Util::TunerConnected", "() -> %d", (int)r); return r; }
	bool TunerEverConnected() { bool r = m_p->TunerEverConnected(); HTraceF("E:Util::TunerEverConnected", "() -> %d", (int)r); return r; }
	void PublishEraChanges() { m_p->PublishEraChanges(); HTraceF("E:Util::PublishEraChanges", "()"); }
	void RecordGameCoreMessages(bool bRecord) { m_p->RecordGameCoreMessages(bRecord); HTraceF("E:Util::RecordGameCoreMessages", "(%d)", (int)bRecord); }
	bool IsProcessingGameCoreMessages() { bool r = m_p->IsProcessingGameCoreMessages(); HTraceF("E:Util::IsProcessingGameCoreMessages", "() -> %d", (int)r); return r; }
	void GetGameCoreLock() { m_p->GetGameCoreLock(); HTraceF("E:Util::GetGameCoreLock", "()"); }
	void ReleaseGameCoreLock() { m_p->ReleaseGameCoreLock(); HTraceF("E:Util::ReleaseGameCoreLock", "()"); }
	bool TryGameCoreLock() { bool r = m_p->TryGameCoreLock(); HTraceF("E:Util::TryGameCoreLock", "() -> %d", (int)r); return r; }
	bool HasGameCoreLock() { bool r = m_p->HasGameCoreLock(); HTraceF("E:Util::HasGameCoreLock", "() -> %d", (int)r); return r; }
	bool IsGameCoreThread() { bool r = m_p->IsGameCoreThread(); HTraceF("E:Util::IsGameCoreThread", "() -> %d", (int)r); return r; }
	bool IsGameCoreExecuting() { bool r = m_p->IsGameCoreExecuting(); HTraceF("E:Util::IsGameCoreExecuting", "() -> %d", (int)r); return r; }
	void sendPurchase(int iCity, UnitTypes eUnitType, BuildingTypes eBuildingType, ProjectTypes eProjectType, int ePurchaseYield) { m_p->sendPurchase(iCity, eUnitType, eBuildingType, eProjectType, ePurchaseYield); HTraceF("E:Util::sendPurchase", "(%d,%d,%d,%d,%d)", (int)iCity, (int)eUnitType, (int)eBuildingType, (int)eProjectType, (int)ePurchaseYield); }
	bool ReseatConnectedPlayer(PlayerTypes p) const { bool r = m_p->ReseatConnectedPlayer(p); HTraceF("E:Util::ReseatConnectedPlayer", "(%d) -> %d", (int)p, (int)r); return r; }
	void SendLeagueVoteEnact(LeagueTypes eLeague, int iResolutionID, PlayerTypes eVoter, int iNumVotes, int iChoice) { m_p->SendLeagueVoteEnact(eLeague, iResolutionID, eVoter, iNumVotes, iChoice); HTraceF("E:Util::SendLeagueVoteEnact", "(%d,%d,%d,%d,%d)", (int)eLeague, (int)iResolutionID, (int)eVoter, (int)iNumVotes, (int)iChoice); }
	void SendLeagueVoteRepeal(LeagueTypes eLeague, int iResolutionID, PlayerTypes eVoter, int iNumVotes, int iChoice) { m_p->SendLeagueVoteRepeal(eLeague, iResolutionID, eVoter, iNumVotes, iChoice); HTraceF("E:Util::SendLeagueVoteRepeal", "(%d,%d,%d,%d,%d)", (int)eLeague, (int)iResolutionID, (int)eVoter, (int)iNumVotes, (int)iChoice); }
	void SendLeagueVoteAbstain(LeagueTypes eLeague, PlayerTypes eVoter, int iNumVotes) { m_p->SendLeagueVoteAbstain(eLeague, eVoter, iNumVotes); HTraceF("E:Util::SendLeagueVoteAbstain", "(%d,%d,%d)", (int)eLeague, (int)eVoter, (int)iNumVotes); }
	void SendLeagueProposeEnact(LeagueTypes eLeague, ResolutionTypes eResolution, PlayerTypes eProposer, int iChoice) { m_p->SendLeagueProposeEnact(eLeague, eResolution, eProposer, iChoice); HTraceF("E:Util::SendLeagueProposeEnact", "(%d,%d,%d,%d)", (int)eLeague, (int)eResolution, (int)eProposer, (int)iChoice); }
	void SendLeagueProposeRepeal(LeagueTypes eLeague, int iResolutionID, PlayerTypes eProposer) { m_p->SendLeagueProposeRepeal(eLeague, iResolutionID, eProposer); HTraceF("E:Util::SendLeagueProposeRepeal", "(%d,%d,%d)", (int)eLeague, (int)iResolutionID, (int)eProposer); }
	void SendLeagueEditName(LeagueTypes eLeague, PlayerTypes ePlayer, const char* szCustomName) { m_p->SendLeagueEditName(eLeague, ePlayer, szCustomName); HTraceF("E:Util::SendLeagueEditName", "(%d,%d,%s)", (int)eLeague, (int)ePlayer, (szCustomName ? szCustomName : "(null)")); }
	void sendChangeIdeology() { m_p->sendChangeIdeology(); HTraceF("E:Util::sendChangeIdeology", "()"); }
	void TradeVisuals_NewRoute(int iRoute, int iPlayer, TradeConnectionType type, int nPlots, int* x, int* y) { m_p->TradeVisuals_NewRoute(iRoute, iPlayer, type, nPlots, x, y); HTraceF("E:Util::TradeVisuals_NewRoute", "(%d,%d,%d,%d,?,?)", (int)iRoute, (int)iPlayer, (int)type, (int)nPlots); }
	void TradeVisuals_UpdateRouteDirection(int iRoute, bool bForwards) { m_p->TradeVisuals_UpdateRouteDirection(iRoute, bForwards); HTraceF("E:Util::TradeVisuals_UpdateRouteDirection", "(%d,%d)", (int)iRoute, (int)bForwards); }
	void TradeVisuals_DestroyRoute(int iRoute, int iPlayer) { m_p->TradeVisuals_DestroyRoute(iRoute, iPlayer); HTraceF("E:Util::TradeVisuals_DestroyRoute", "(%d,%d)", (int)iRoute, (int)iPlayer); }
	void TradeVisuals_ActivatePopupRoute(int iRoute) { m_p->TradeVisuals_ActivatePopupRoute(iRoute); HTraceF("E:Util::TradeVisuals_ActivatePopupRoute", "(%d)", (int)iRoute); }
	void TradeVisuals_DeactivatePopupRoute() { m_p->TradeVisuals_DeactivatePopupRoute(); HTraceF("E:Util::TradeVisuals_DeactivatePopupRoute", "()"); }
	void FlushTurnReminders() { m_p->FlushTurnReminders(); HTraceF("E:Util::FlushTurnReminders", "()"); }
	void BeginSendBundle() { m_p->BeginSendBundle(); HTraceF("E:Util::BeginSendBundle", "()"); }
	void EndSendBundle() { m_p->EndSendBundle(); HTraceF("E:Util::EndSendBundle", "()"); }
	bool IsPlayerKicked(int iPlayerID) { bool r = m_p->IsPlayerKicked(iPlayerID); HTraceF("E:Util::IsPlayerKicked", "(%d) -> %d", (int)iPlayerID, (int)r); return r; }
	bool IsPlayerHotJoining(int iPlayerID) { bool r = m_p->IsPlayerHotJoining(iPlayerID); HTraceF("E:Util::IsPlayerHotJoining", "(%d) -> %d", (int)iPlayerID, (int)r); return r; }
	bool allAICivsProcessedThisTurn() const { bool r = m_p->allAICivsProcessedThisTurn(); HTraceF("E:Util::allAICivsProcessedThisTurn", "() -> %d", (int)r); return r; }
	void SendAICivsProcessed() const { m_p->SendAICivsProcessed(); HTraceF("E:Util::SendAICivsProcessed", "()"); }
	bool HasReceivedAICivsProcessed(PlayerTypes ePlayer) const { bool r = m_p->HasReceivedAICivsProcessed(ePlayer); HTraceF("E:Util::HasReceivedAICivsProcessed", "(%d) -> %d", (int)ePlayer, (int)r); return r; }
	int GetNumAICivsProcessed() const { int r = m_p->GetNumAICivsProcessed(); HTraceF("E:Util::GetNumAICivsProcessed", "() -> %d", (int)r); return r; }
	void VerifyPlayerSlot(PlayerTypes ePlayer) const { m_p->VerifyPlayerSlot(ePlayer); HTraceF("E:Util::VerifyPlayerSlot", "(%d)", (int)ePlayer); }
	bool ShouldValidateGameDatabase() const { bool r = m_p->ShouldValidateGameDatabase(); HTraceF("E:Util::ShouldValidateGameDatabase", "() -> %d", (int)r); return r; }
	bool DLLCALL GetEvaluatedMapScriptPath(const char* szPath, char* szEvaluatedPath, unsigned int szEvaluatedPathSize) const { bool r = m_p->GetEvaluatedMapScriptPath(szPath, szEvaluatedPath, szEvaluatedPathSize); HTraceF("E:Util::GetEvaluatedMapScriptPath", "(%s,%s,%d) -> %d", (szPath ? szPath : "(null)"), (szEvaluatedPath ? szEvaluatedPath : "(null)"), (int)szEvaluatedPathSize, (int)r); return r; }
};
class HTraceUserInterface : public ICvUserInterface2
{
public:
	ICvUserInterface2* m_p;
	HTraceUserInterface(ICvUserInterface2* p) : m_p(p) {}
	void* DLLCALL QueryInterface(GUID g) { void* r = m_p->QueryInterface(g); HTraceF("E:UI::QueryInterface", "() -> %d", r ? 1 : 0); return r ? (void*)this : NULL; }
protected:
	void DLLCALL Destroy() { HTraceF("E:UI::Destroy", "()"); delete m_p; m_p = NULL; }
public:
	void lookAtSelectionPlot(bool bRelease) { m_p->lookAtSelectionPlot(bRelease); HTraceF("E:UI::lookAtSelectionPlot", "(%d)", (int)bRelease); }
	bool CanDoInterfaceMode(InterfaceModeTypes eInterfaceMode, bool bTestVisible) { bool r = m_p->CanDoInterfaceMode(eInterfaceMode, bTestVisible); HTraceF("E:UI::CanDoInterfaceMode", "(%d,%d) -> %d", (int)eInterfaceMode, (int)bTestVisible, (int)r); return r; }
	ICvPlot1* getSelectionPlot() { ICvPlot1* r = m_p->getSelectionPlot(); HTraceF("E:UI::getSelectionPlot", "()"); return r; }
	ICvUnit1* GetHeadSelectedUnit() { ICvUnit1* r = m_p->GetHeadSelectedUnit(); HTraceF("E:UI::GetHeadSelectedUnit", "()"); return r; }
	bool DoAutoUnitCycle() { bool r = m_p->DoAutoUnitCycle(); HTraceF("E:UI::DoAutoUnitCycle", "() -> %d", (int)r); return r; }
	ICvDeal1* GetScratchDeal() { ICvDeal1* r = m_p->GetScratchDeal(); HTraceF("E:UI::GetScratchDeal", "()"); return r; }
	void SetScratchDeal(ICvDeal1* pDeal) { m_p->SetScratchDeal(pDeal); HTraceF("E:UI::SetScratchDeal", "(?)"); }
	bool isPopupUp() { bool r = m_p->isPopupUp(); HTraceF("E:UI::isPopupUp", "() -> %d", (int)r); return r; }
	bool isPopupQueued() { bool r = m_p->isPopupQueued(); HTraceF("E:UI::isPopupQueued", "() -> %d", (int)r); return r; }
	bool isDiploOrPopupWaiting() { bool r = m_p->isDiploOrPopupWaiting(); HTraceF("E:UI::isDiploOrPopupWaiting", "() -> %d", (int)r); return r; }
	bool isDiploActive() { bool r = m_p->isDiploActive(); HTraceF("E:UI::isDiploActive", "() -> %d", (int)r); return r; }
	bool IsUnitSelected(PlayerTypes playerID, int unitID) { bool r = m_p->IsUnitSelected(playerID, unitID); HTraceF("E:UI::IsUnitSelected", "(%d,%d) -> %d", (int)playerID, (int)unitID, (int)r); return r; }
	void selectUnit(ICvUnit1* pUnit, bool bClear, bool bToggle, bool bSound) { m_p->selectUnit(pUnit, bClear, bToggle, bSound); HTraceF("E:UI::selectUnit", "(?,%d,%d,%d)", (int)bClear, (int)bToggle, (int)bSound); }
	void selectGroup(ICvUnit1* pUnit, bool bShift, bool bCtrl, bool bAlt) { m_p->selectGroup(pUnit, bShift, bCtrl, bAlt); HTraceF("E:UI::selectGroup", "(?,%d,%d,%d)", (int)bShift, (int)bCtrl, (int)bAlt); }
	void selectAll(ICvPlot1* pPlot) { m_p->selectAll(pPlot); HTraceF("E:UI::selectAll", "(?)"); }
	bool RemoveFromSelectionList(ICvUnit1* pUnit) { bool r = m_p->RemoveFromSelectionList(pUnit); HTraceF("E:UI::RemoveFromSelectionList", "(?) -> %d", (int)r); return r; }
	void makeSelectionListDirty() { m_p->makeSelectionListDirty(); HTraceF("E:UI::makeSelectionListDirty", "()"); }
	bool CanSelectionListFound() { bool r = m_p->CanSelectionListFound(); HTraceF("E:UI::CanSelectionListFound", "() -> %d", (int)r); return r; }
	ICvUnit1* getLastSelectedUnit() { ICvUnit1* r = m_p->getLastSelectedUnit(); HTraceF("E:UI::getLastSelectedUnit", "()"); return r; }
	void setLastSelectedUnit(ICvUnit1* pUnit) { m_p->setLastSelectedUnit(pUnit); HTraceF("E:UI::setLastSelectedUnit", "(?)"); }
	void changePlotListColumn(int iChange) { m_p->changePlotListColumn(iChange); HTraceF("E:UI::changePlotListColumn", "(%d)", (int)iChange); }
	int getOriginalPlotIndex() { int r = m_p->getOriginalPlotIndex(); HTraceF("E:UI::getOriginalPlotIndex", "() -> %d", (int)r); return r; }
	void ClearSelectionList() { m_p->ClearSelectionList(); HTraceF("E:UI::ClearSelectionList", "()"); }
	void InsertIntoSelectionList(ICvUnit1* pUnit, bool bClear, bool bToggle, bool bGroup, bool bSound, bool bMinimalChange) { m_p->InsertIntoSelectionList(pUnit, bClear, bToggle, bGroup, bSound, bMinimalChange); HTraceF("E:UI::InsertIntoSelectionList", "(?,%d,%d,%d,%d,%d)", (int)bClear, (int)bToggle, (int)bGroup, (int)bSound, (int)bMinimalChange); }
	int GetLengthSelectionList() { int r = m_p->GetLengthSelectionList(); HTraceF("E:UI::GetLengthSelectionList", "() -> %d", (int)r); return r; }
	void VisuallyDeselectUnit(ICvUnit1* pUnit) { m_p->VisuallyDeselectUnit(pUnit); HTraceF("E:UI::VisuallyDeselectUnit", "(?)"); }
	ICvEnumerator* GetSelectedUnits() { ICvEnumerator* r = m_p->GetSelectedUnits(); HTraceF("E:UI::GetSelectedUnits", "()"); return r; }
	void selectCity(ICvCity1* pNewValue, bool bTestProduction) { m_p->selectCity(pNewValue, bTestProduction); HTraceF("E:UI::selectCity", "(?,%d)", (int)bTestProduction); }
	void selectLookAtCity(bool bAdd) { m_p->selectLookAtCity(bAdd); HTraceF("E:UI::selectLookAtCity", "(%d)", (int)bAdd); }
	void addSelectedCity(ICvCity1* pNewValue, bool bToggle) { m_p->addSelectedCity(pNewValue, bToggle); HTraceF("E:UI::addSelectedCity", "(?,%d)", (int)bToggle); }
	void clearSelectedCities() { m_p->clearSelectedCities(); HTraceF("E:UI::clearSelectedCities", "()"); }
	bool isCitySelected(ICvCity1 * pCity) { bool r = m_p->isCitySelected(pCity); HTraceF("E:UI::isCitySelected", "(?) -> %d", (int)r); return r; }
	ICvCity1* getHeadSelectedCity() { ICvCity1* r = m_p->getHeadSelectedCity(); HTraceF("E:UI::getHeadSelectedCity", "()"); return r; }
	bool isCitySelection() { bool r = m_p->isCitySelection(); HTraceF("E:UI::isCitySelection", "() -> %d", (int)r); return r; }
	IDInfo* nextSelectedCitiesNode(IDInfo* pNode) { IDInfo* r = m_p->nextSelectedCitiesNode(pNode); HTraceF("E:UI::nextSelectedCitiesNode", "(?)"); return r; }
	const IDInfo* nextSelectedCitiesNode(const IDInfo* pNode) const { const IDInfo* r = m_p->nextSelectedCitiesNode(pNode); HTraceF("E:UI::nextSelectedCitiesNode", "(?)"); return r; }
	IDInfo* headSelectedCitiesNode() { IDInfo* r = m_p->headSelectedCitiesNode(); HTraceF("E:UI::headSelectedCitiesNode", "()"); return r; }
	void updateCityScreen(ICvCity1* pOldCity) { m_p->updateCityScreen(pOldCity); HTraceF("E:UI::updateCityScreen", "(?)"); }
	uint AddMessage(uint uiParentEvent, PlayerTypes ePlayer, bool bForce, int iLength, const char* strString, LPCTSTR pszSound, InterfaceMessageTypes eType, LPCSTR pszIcon, ColorTypes eFlashColor, int iFlashX, int iFlashY, bool bShowOffScreenArrows, bool bShowOnScreenArrows) { uint r = m_p->AddMessage(uiParentEvent, ePlayer, bForce, iLength, strString, pszSound, eType, pszIcon, eFlashColor, iFlashX, iFlashY, bShowOffScreenArrows, bShowOnScreenArrows); HTraceF("E:UI::AddMessage", "(%d,%d,%d,%d,%s,%s,%d,%s,%d,%d,%d,%d,%d) -> %d", (int)uiParentEvent, (int)ePlayer, (int)bForce, (int)iLength, (strString ? strString : "(null)"), (pszSound ? pszSound : "(null)"), (int)eType, (pszIcon ? pszIcon : "(null)"), (int)eFlashColor, (int)iFlashX, (int)iFlashY, (int)bShowOffScreenArrows, (int)bShowOnScreenArrows, (int)r); return r; }
	uint AddUnitMessage(uint uiParentEvent, const IDInfo& unitID, PlayerTypes ePlayer, bool bForce, int iLength, const char* szString, LPCTSTR pszSound, InterfaceMessageTypes eType, LPCSTR pszIcon, ColorTypes eFlashColor, int iFlashX, int iFlashY, bool bShowOffScreenArrows, bool bShowOnScreenArrows) { uint r = m_p->AddUnitMessage(uiParentEvent, unitID, ePlayer, bForce, iLength, szString, pszSound, eType, pszIcon, eFlashColor, iFlashX, iFlashY, bShowOffScreenArrows, bShowOnScreenArrows); HTraceF("E:UI::AddUnitMessage", "(%d,?,%d,%d,%d,%s,%s,%d,%s,%d,%d,%d,%d,%d) -> %d", (int)uiParentEvent, (int)ePlayer, (int)bForce, (int)iLength, (szString ? szString : "(null)"), (pszSound ? pszSound : "(null)"), (int)eType, (pszIcon ? pszIcon : "(null)"), (int)eFlashColor, (int)iFlashX, (int)iFlashY, (int)bShowOffScreenArrows, (int)bShowOnScreenArrows, (int)r); return r; }
	uint AddPlotMessage(uint uiParentEvent, int iPlotID, PlayerTypes ePlayer, bool bForce, int iLength, const char* szString, LPCTSTR pszSound, InterfaceMessageTypes eType, LPCSTR pszIcon, ColorTypes eFlashColor, int iFlashX, int iFlashY, bool bShowOffScreenArrows, bool bShowOnScreenArrows) { uint r = m_p->AddPlotMessage(uiParentEvent, iPlotID, ePlayer, bForce, iLength, szString, pszSound, eType, pszIcon, eFlashColor, iFlashX, iFlashY, bShowOffScreenArrows, bShowOnScreenArrows); HTraceF("E:UI::AddPlotMessage", "(%d,%d,%d,%d,%d,%s,%s,%d,%s,%d,%d,%d,%d,%d) -> %d", (int)uiParentEvent, (int)iPlotID, (int)ePlayer, (int)bForce, (int)iLength, (szString ? szString : "(null)"), (pszSound ? pszSound : "(null)"), (int)eType, (pszIcon ? pszIcon : "(null)"), (int)eFlashColor, (int)iFlashX, (int)iFlashY, (int)bShowOffScreenArrows, (int)bShowOnScreenArrows, (int)r); return r; }
	uint AddCityMessage(uint uiParentEvent, const IDInfo& cityID, PlayerTypes ePlayer, bool bForce, int iLength, const char* szString, LPCTSTR pszSound, InterfaceMessageTypes eType, LPCSTR pszIcon, ColorTypes eFlashColor, int iFlashX, int iFlashY, bool bShowOffScreenArrows, bool bShowOnScreenArrows) { uint r = m_p->AddCityMessage(uiParentEvent, cityID, ePlayer, bForce, iLength, szString, pszSound, eType, pszIcon, eFlashColor, iFlashX, iFlashY, bShowOffScreenArrows, bShowOnScreenArrows); HTraceF("E:UI::AddCityMessage", "(%d,?,%d,%d,%d,%s,%s,%d,%s,%d,%d,%d,%d,%d) -> %d", (int)uiParentEvent, (int)ePlayer, (int)bForce, (int)iLength, (szString ? szString : "(null)"), (pszSound ? pszSound : "(null)"), (int)eType, (pszIcon ? pszIcon : "(null)"), (int)eFlashColor, (int)iFlashX, (int)iFlashY, (int)bShowOffScreenArrows, (int)bShowOnScreenArrows, (int)r); return r; }
	void clearEventMessages() { m_p->clearEventMessages(); HTraceF("E:UI::clearEventMessages", "()"); }
	void AddPopup(const CvPopupInfo& kPopup) { m_p->AddPopup(kPopup); HTraceF("E:UI::AddPopup", "(?)"); }
	void AddPopupText(int x, int y, const char * szText, float fDelay) { m_p->AddPopupText(x, y, szText, fDelay); HTraceF("E:UI::AddPopupText", "(%d,%d,%s,%g)", (int)x, (int)y, (szText ? szText : "(null)"), (double)fDelay); }
	void PublishActivePlayerTurnStart() { m_p->PublishActivePlayerTurnStart(); HTraceF("E:UI::PublishActivePlayerTurnStart", "()"); }
	void PublishActivePlayerTurnEnd() { m_p->PublishActivePlayerTurnEnd(); HTraceF("E:UI::PublishActivePlayerTurnEnd", "()"); }
	void PublishRemotePlayerTurnEnd() { m_p->PublishRemotePlayerTurnEnd(); HTraceF("E:UI::PublishRemotePlayerTurnEnd", "()"); }
	void PublishPlayerTurnStatus(CvDLLInterfaceIFaceBase::TURN_STATUS_TYPE eStatus, PlayerTypes ePlayer, const char* pszTag) { m_p->PublishPlayerTurnStatus(eStatus, ePlayer, pszTag); HTraceF("E:UI::PublishPlayerTurnStatus", "(%d,%d,%s)", (int)eStatus, (int)ePlayer, (pszTag ? pszTag : "(null)")); }
	void AddNotification(int iID, NotificationTypes type, const char * cTooltip, const char* cSummary, int iGameData, int iExtraGameData, PlayerTypes ePlayer, int iX, int iY) { m_p->AddNotification(iID, type, cTooltip, cSummary, iGameData, iExtraGameData, ePlayer, iX, iY); HTraceF("E:UI::AddNotification", "(%d,%d,%s,%s,%d,%d,%d,%d,%d)", (int)iID, (int)type, (cTooltip ? cTooltip : "(null)"), (cSummary ? cSummary : "(null)"), (int)iGameData, (int)iExtraGameData, (int)ePlayer, (int)iX, (int)iY); }
	void RemoveNotification(int iID, PlayerTypes ePlayer) { m_p->RemoveNotification(iID, ePlayer); HTraceF("E:UI::RemoveNotification", "(%d,%d)", (int)iID, (int)ePlayer); }
	void ActivateNotification(int iID, NotificationTypes type, const char* cString, int iX, int iY, int iGameIndex, int iExtraGameDataValue, PlayerTypes ePlayer) { m_p->ActivateNotification(iID, type, cString, iX, iY, iGameIndex, iExtraGameDataValue, ePlayer); HTraceF("E:UI::ActivateNotification", "(%d,%d,%s,%d,%d,%d,%d,%d)", (int)iID, (int)type, (cString ? cString : "(null)"), (int)iX, (int)iY, (int)iGameIndex, (int)iExtraGameDataValue, (int)ePlayer); }
	int getCycleSelectionCounter() { int r = m_p->getCycleSelectionCounter(); HTraceF("E:UI::getCycleSelectionCounter", "() -> %d", (int)r); return r; }
	void setCycleSelectionCounter(int iNewValue) { m_p->setCycleSelectionCounter(iNewValue); HTraceF("E:UI::setCycleSelectionCounter", "(%d)", (int)iNewValue); }
	void changeCycleSelectionCounter(int iChange) { m_p->changeCycleSelectionCounter(iChange); HTraceF("E:UI::changeCycleSelectionCounter", "(%d)", (int)iChange); }
	bool IsSelectedUnitRevealingNewPlots() const { bool r = m_p->IsSelectedUnitRevealingNewPlots(); HTraceF("E:UI::IsSelectedUnitRevealingNewPlots", "() -> %d", (int)r); return r; }
	void SetSelectedUnitRevealingNewPlots(bool bValue) { m_p->SetSelectedUnitRevealingNewPlots(bValue); HTraceF("E:UI::SetSelectedUnitRevealingNewPlots", "(%d)", (int)bValue); }
	int getEndTurnCounter() { int r = m_p->getEndTurnCounter(); HTraceF("E:UI::getEndTurnCounter", "() -> %d", (int)r); return r; }
	void setEndTurnCounter(int iNewValue) { m_p->setEndTurnCounter(iNewValue); HTraceF("E:UI::setEndTurnCounter", "(%d)", (int)iNewValue); }
	void changeEndTurnCounter(int iChange) { m_p->changeEndTurnCounter(iChange); HTraceF("E:UI::changeEndTurnCounter", "(%d)", (int)iChange); }
	bool isCombatFocus() { bool r = m_p->isCombatFocus(); HTraceF("E:UI::isCombatFocus", "() -> %d", (int)r); return r; }
	void setCombatFocus(bool bNewValue) { m_p->setCombatFocus(bNewValue); HTraceF("E:UI::setCombatFocus", "(%d)", (int)bNewValue); }
	bool isDirty(InterfaceDirtyBits eDirtyItem) { bool r = m_p->isDirty(eDirtyItem); HTraceF("E:UI::isDirty", "(%d) -> %d", (int)eDirtyItem, (int)r); return r; }
	void setDirty(InterfaceDirtyBits eDirtyItem, bool bNewValue) { m_p->setDirty(eDirtyItem, bNewValue); HTraceF("E:UI::setDirty", "(%d,%d)", (int)eDirtyItem, (int)bNewValue); }
	void makeInterfaceDirty() { m_p->makeInterfaceDirty(); HTraceF("E:UI::makeInterfaceDirty", "()"); }
	bool updateCursorType() { bool r = m_p->updateCursorType(); HTraceF("E:UI::updateCursorType", "() -> %d", (int)r); return r; }
	void lookAt(const ICvPlot1* pPlot, CameraLookAtTypes type) { m_p->lookAt(pPlot, type); HTraceF("E:UI::lookAt", "(?,%d)", (int)type); }
	void centerCamera(ICvUnit1* a0) { m_p->centerCamera(a0); HTraceF("E:UI::centerCamera", "(?)"); }
	void releaseLockedCamera() { m_p->releaseLockedCamera(); HTraceF("E:UI::releaseLockedCamera", "()"); }
	bool isFocusedWidget() { bool r = m_p->isFocusedWidget(); HTraceF("E:UI::isFocusedWidget", "() -> %d", (int)r); return r; }
	bool isFocused() { bool r = m_p->isFocused(); HTraceF("E:UI::isFocused", "() -> %d", (int)r); return r; }
	void refreshYieldVisibleMode() { m_p->refreshYieldVisibleMode(); HTraceF("E:UI::refreshYieldVisibleMode", "()"); }
	void toggleYieldVisibleMode() { m_p->toggleYieldVisibleMode(); HTraceF("E:UI::toggleYieldVisibleMode", "()"); }
	void toggleResourceVisibleMode() { m_p->toggleResourceVisibleMode(); HTraceF("E:UI::toggleResourceVisibleMode", "()"); }
	void toggleGridVisibleMode() { m_p->toggleGridVisibleMode(); HTraceF("E:UI::toggleGridVisibleMode", "()"); }
	int getOriginalPlotCount() { int r = m_p->getOriginalPlotCount(); HTraceF("E:UI::getOriginalPlotCount", "() -> %d", (int)r); return r; }
	bool isCityScreenUp() { bool r = m_p->isCityScreenUp(); HTraceF("E:UI::isCityScreenUp", "() -> %d", (int)r); return r; }
	void setCityScreenUp(bool bUp) { m_p->setCityScreenUp(bUp); HTraceF("E:UI::setCityScreenUp", "(%d)", (int)bUp); }
	void setNoSelectionListCycle(bool bValue) { m_p->setNoSelectionListCycle(bValue); HTraceF("E:UI::setNoSelectionListCycle", "(%d)", (int)bValue); }
	bool canEndTurn() const { bool r = m_p->canEndTurn(); HTraceF("E:UI::canEndTurn", "() -> %d", (int)r); return r; }
	void UpdateEndTurn() { m_p->UpdateEndTurn(); HTraceF("E:UI::UpdateEndTurn", "()"); }
	void SetEndTurnBlockingChanged(EndTurnBlockingTypes ePrevBlockingType, EndTurnBlockingTypes eNewBlockingType) { m_p->SetEndTurnBlockingChanged(ePrevBlockingType, eNewBlockingType); HTraceF("E:UI::SetEndTurnBlockingChanged", "(%d,%d)", (int)ePrevBlockingType, (int)eNewBlockingType); }
	void setInterfaceMode(InterfaceModeTypes eNewValue) { m_p->setInterfaceMode(eNewValue); HTraceF("E:UI::setInterfaceMode", "(%d)", (int)eNewValue); }
	InterfaceModeTypes getInterfaceMode() { InterfaceModeTypes r = m_p->getInterfaceMode(); HTraceF("E:UI::getInterfaceMode", "() -> %d", (int)r); return r; }
	int GetInterfaceModeValue() { int r = m_p->GetInterfaceModeValue(); HTraceF("E:UI::GetInterfaceModeValue", "() -> %d", (int)r); return r; }
	void setFlashing(PlayerTypes eWho, bool bFlashing) { m_p->setFlashing(eWho, bFlashing); HTraceF("E:UI::setFlashing", "(%d,%d)", (int)eWho, (int)bFlashing); }
	bool isFlashing(PlayerTypes eWho) { bool r = m_p->isFlashing(eWho); HTraceF("E:UI::isFlashing", "(%d) -> %d", (int)eWho, (int)r); return r; }
	void setDiplomacyLocked(bool bLocked) { m_p->setDiplomacyLocked(bLocked); HTraceF("E:UI::setDiplomacyLocked", "(%d)", (int)bLocked); }
	bool isDiplomacyLocked() { bool r = m_p->isDiplomacyLocked(); HTraceF("E:UI::isDiplomacyLocked", "() -> %d", (int)r); return r; }
	void setCanEndTurn(bool bNewValue) { m_p->setCanEndTurn(bNewValue); HTraceF("E:UI::setCanEndTurn", "(%d)", (int)bNewValue); }
	void updateEndTurnTimer(float percentComplete) const { m_p->updateEndTurnTimer(percentComplete); HTraceF("E:UI::updateEndTurnTimer", "(%g)", (double)percentComplete); }
	bool waitingForRemotePlayers() const { bool r = m_p->waitingForRemotePlayers(); HTraceF("E:UI::waitingForRemotePlayers", "() -> %d", (int)r); return r; }
	bool isHasMovedUnit() { bool r = m_p->isHasMovedUnit(); HTraceF("E:UI::isHasMovedUnit", "() -> %d", (int)r); return r; }
	void setHasMovedUnit(bool bNewValue) { m_p->setHasMovedUnit(bNewValue); HTraceF("E:UI::setHasMovedUnit", "(%d)", (int)bNewValue); }
	bool isForcePopup() { bool r = m_p->isForcePopup(); HTraceF("E:UI::isForcePopup", "() -> %d", (int)r); return r; }
	void setForcePopup(bool bNewValue) { m_p->setForcePopup(bNewValue); HTraceF("E:UI::setForcePopup", "(%d)", (int)bNewValue); }
	void lookAtCityOffset(int iCity) { m_p->lookAtCityOffset(iCity); HTraceF("E:UI::lookAtCityOffset", "(%d)", (int)iCity); }
	int getPlotListColumn() { int r = m_p->getPlotListColumn(); HTraceF("E:UI::getPlotListColumn", "() -> %d", (int)r); return r; }
	void verifyPlotListColumn() { m_p->verifyPlotListColumn(); HTraceF("E:UI::verifyPlotListColumn", "()"); }
	int getPlotListOffset() { int r = m_p->getPlotListOffset(); HTraceF("E:UI::getPlotListOffset", "() -> %d", (int)r); return r; }
	void exitingToMainMenu(const char* szLoadFile) { m_p->exitingToMainMenu(szLoadFile); HTraceF("E:UI::exitingToMainMenu", "(%s)", (szLoadFile ? szLoadFile : "(null)")); }
	bool isInAdvancedStart() const { bool r = m_p->isInAdvancedStart(); HTraceF("E:UI::isInAdvancedStart", "() -> %d", (int)r); return r; }
	void setInAdvancedStart(bool bAdvancedStart) { m_p->setInAdvancedStart(bAdvancedStart); HTraceF("E:UI::setInAdvancedStart", "(%d)", (int)bAdvancedStart); }
	void setBusy(bool bBusy) { m_p->setBusy(bBusy); HTraceF("E:UI::setBusy", "(%d)", (int)bBusy); }
	void UpdateCountryBorder(ICvPlot1* pThisPlot) { m_p->UpdateCountryBorder(pThisPlot); HTraceF("E:UI::UpdateCountryBorder", "(?)"); }
	void UpdateAllCountryBorders() { m_p->UpdateAllCountryBorders(); HTraceF("E:UI::UpdateAllCountryBorders", "()"); }
	void DebugCityRoutePlots(ICvPlot1* pPlot, bool bOn) { m_p->DebugCityRoutePlots(pPlot, bOn); HTraceF("E:UI::DebugCityRoutePlots", "(?,%d)", (int)bOn); }
	void DirectionAction(DirectionTypes eDirection) { m_p->DirectionAction(eDirection); HTraceF("E:UI::DirectionAction", "(%d)", (int)eDirection); }
	void SetSpecificCityInfoDirty(ICvCity1* pCity, CityUpdateTypes eUpdateType) { m_p->SetSpecificCityInfoDirty(pCity, eUpdateType); HTraceF("E:UI::SetSpecificCityInfoDirty", "(?,%d)", (int)eUpdateType); }
	void AddHexToUIRange(ICvPlot1* pThisPlot) { m_p->AddHexToUIRange(pThisPlot); HTraceF("E:UI::AddHexToUIRange", "(?)"); }
	void OpenEndGameMenu() { m_p->OpenEndGameMenu(); HTraceF("E:UI::OpenEndGameMenu", "()"); }
	void doTurn() { m_p->doTurn(); HTraceF("E:UI::doTurn", "()"); }
	bool IsOptionNoRewardPopups() { bool r = m_p->IsOptionNoRewardPopups(); HTraceF("E:UI::IsOptionNoRewardPopups", "() -> %d", (int)r); return r; }
	bool IsAIRequestingConcessions() const { bool r = m_p->IsAIRequestingConcessions(); HTraceF("E:UI::IsAIRequestingConcessions", "() -> %d", (int)r); return r; }
	void SetAIRequestingConcessions(bool bValue) { m_p->SetAIRequestingConcessions(bValue); HTraceF("E:UI::SetAIRequestingConcessions", "(%d)", (int)bValue); }
	bool IsHumanMakingDemand() const { bool r = m_p->IsHumanMakingDemand(); HTraceF("E:UI::IsHumanMakingDemand", "() -> %d", (int)r); return r; }
	void SetHumanMakingDemand(bool bValue) { m_p->SetHumanMakingDemand(bValue); HTraceF("E:UI::SetHumanMakingDemand", "(%d)", (int)bValue); }
	int GetStartDiploRepeatCount() const { int r = m_p->GetStartDiploRepeatCount(); HTraceF("E:UI::GetStartDiploRepeatCount", "() -> %d", (int)r); return r; }
	void SetStartDiploRepeatCount(int iValue) { m_p->SetStartDiploRepeatCount(iValue); HTraceF("E:UI::SetStartDiploRepeatCount", "(%d)", (int)iValue); }
	void ChangeStartDiploRepeatCount(int iChange) { m_p->ChangeStartDiploRepeatCount(iChange); HTraceF("E:UI::ChangeStartDiploRepeatCount", "(%d)", (int)iChange); }
	int GetOfferTradeRepeatCount() const { int r = m_p->GetOfferTradeRepeatCount(); HTraceF("E:UI::GetOfferTradeRepeatCount", "() -> %d", (int)r); return r; }
	void SetOfferTradeRepeatCount(int iValue) { m_p->SetOfferTradeRepeatCount(iValue); HTraceF("E:UI::SetOfferTradeRepeatCount", "(%d)", (int)iValue); }
	void ChangeOfferTradeRepeatCount(int iChange) { m_p->ChangeOfferTradeRepeatCount(iChange); HTraceF("E:UI::ChangeOfferTradeRepeatCount", "(%d)", (int)iChange); }
	void OpenTechTree() { m_p->OpenTechTree(); HTraceF("E:UI::OpenTechTree", "()"); }
	void OpenPlayerDealScreen(PlayerTypes ePlayer) { m_p->OpenPlayerDealScreen(ePlayer); HTraceF("E:UI::OpenPlayerDealScreen", "(%d)", (int)ePlayer); }
	bool IsPolicyNotificationSeen() const { bool r = m_p->IsPolicyNotificationSeen(); HTraceF("E:UI::IsPolicyNotificationSeen", "() -> %d", (int)r); return r; }
	void SetPolicyNotificationSeen(bool bValue) { m_p->SetPolicyNotificationSeen(bValue); HTraceF("E:UI::SetPolicyNotificationSeen", "(%d)", (int)bValue); }
	bool IsForceDiscussionModeQuitOnBack() const { bool r = m_p->IsForceDiscussionModeQuitOnBack(); HTraceF("E:UI::IsForceDiscussionModeQuitOnBack", "() -> %d", (int)r); return r; }
	void SetForceDiscussionModeQuitOnBack(bool bValue) { m_p->SetForceDiscussionModeQuitOnBack(bValue); HTraceF("E:UI::SetForceDiscussionModeQuitOnBack", "(%d)", (int)bValue); }
	void SetTempString(CvString strString) { m_p->SetTempString(strString); HTraceF("E:UI::SetTempString", "(%s)", strString.c_str()); }
	void PublishEndTurnDirty() const { m_p->PublishEndTurnDirty(); HTraceF("E:UI::PublishEndTurnDirty", "()"); }
	void AddDeferredWonderCommand(WonderCommandType eCommandType, ICvCity1* pThisCity, BuildingTypes eBuildingIndex, int iState) { m_p->AddDeferredWonderCommand(eCommandType, pThisCity, eBuildingIndex, iState); HTraceF("E:UI::AddDeferredWonderCommand", "(%d,?,%d,%d)", (int)eCommandType, (int)eBuildingIndex, (int)iState); }
	bool IsLoadedGame() const { bool r = m_p->IsLoadedGame(); HTraceF("E:UI::IsLoadedGame", "() -> %d", (int)r); return r; }
	void ToggleStrategicView() { m_p->ToggleStrategicView(); HTraceF("E:UI::ToggleStrategicView", "()"); }
	bool IsPopupQueueEmpty() { bool r = m_p->IsPopupQueueEmpty(); HTraceF("E:UI::IsPopupQueueEmpty", "() -> %d", (int)r); return r; }
	bool IsModalStackEmpty() { bool r = m_p->IsModalStackEmpty(); HTraceF("E:UI::IsModalStackEmpty", "() -> %d", (int)r); return r; }
	bool IsDontShowPopups() const { bool r = m_p->IsDontShowPopups(); HTraceF("E:UI::IsDontShowPopups", "() -> %d", (int)r); return r; }
	void SetDontShowPopups(bool bValue) { m_p->SetDontShowPopups(bValue); HTraceF("E:UI::SetDontShowPopups", "(%d)", (int)bValue); }
	bool IsDealInTransit() { bool r = m_p->IsDealInTransit(); HTraceF("E:UI::IsDealInTransit", "() -> %d", (int)r); return r; }
	void SetDealInTransit(bool bValue) { m_p->SetDealInTransit(bValue); HTraceF("E:UI::SetDealInTransit", "(%d)", (int)bValue); }
	bool IsSPAutoEndTurnEnabled() { bool r = m_p->IsSPAutoEndTurnEnabled(); HTraceF("E:UI::IsSPAutoEndTurnEnabled", "() -> %d", (int)r); return r; }
	void SetSPAutoEndTurnEnabled(bool bEnable) { m_p->SetSPAutoEndTurnEnabled(bEnable); HTraceF("E:UI::SetSPAutoEndTurnEnabled", "(%d)", (int)bEnable); }
	bool IsMPAutoEndTurnEnabled() { bool r = m_p->IsMPAutoEndTurnEnabled(); HTraceF("E:UI::IsMPAutoEndTurnEnabled", "() -> %d", (int)r); return r; }
	void SetMPAutoEndTurnEnabled(bool bEnable) { m_p->SetMPAutoEndTurnEnabled(bEnable); HTraceF("E:UI::SetMPAutoEndTurnEnabled", "(%d)", (int)bEnable); }
	bool IsSPQuickCombatEnabled() { bool r = m_p->IsSPQuickCombatEnabled(); HTraceF("E:UI::IsSPQuickCombatEnabled", "() -> %d", (int)r); return r; }
	void SetSPQuickCombatEnabled(bool bEnable) { m_p->SetSPQuickCombatEnabled(bEnable); HTraceF("E:UI::SetSPQuickCombatEnabled", "(%d)", (int)bEnable); }
	bool IsMPQuickCombatEnabled() { bool r = m_p->IsMPQuickCombatEnabled(); HTraceF("E:UI::IsMPQuickCombatEnabled", "() -> %d", (int)r); return r; }
	void SetMPQuickCombatEnabled(bool bEnable) { m_p->SetMPQuickCombatEnabled(bEnable); HTraceF("E:UI::SetMPQuickCombatEnabled", "(%d)", (int)bEnable); }
	void PublishRemotePlayerTurnStart() { m_p->PublishRemotePlayerTurnStart(); HTraceF("E:UI::PublishRemotePlayerTurnStart", "()"); }
	void AddPopup(int iPopupType, int iIntArraySize, const int * pIntArray, int iBoolArraySize, const bool * pBoolArray) { m_p->AddPopup(iPopupType, iIntArraySize, pIntArray, iBoolArraySize, pBoolArray); HTraceF("E:UI::AddPopup", "(%d,%d,?,%d,?)", (int)iPopupType, (int)iIntArraySize, (int)iBoolArraySize); }
};
