#include "CvGameCoreDLLPCH.h"
#include "HumanizedJournal.h"
#include "CvDllNetMessageHandler.h"
#include "CvDealClasses.h"
#include "CvDiplomacyRequests.h"
#include "CvPreGame.h"
#include "CvDllPlayer.h"
#include "CvDllUnit.h"
#include "CvDllGame.h"
#include "CvDllGameDeals.h"
#include "CvDllMap.h"
#include "CvDllTeam.h"
#include "CvDllDeal.h"
#include "CvTechClasses.h"
#include "CvPolicyClasses.h"
#include "CvCityCitizens.h"
#include "CvTradeClasses.h"
#include "CvTreasury.h"
#include <time.h>

namespace
{
const int MAP_FIELDS = 5;
const unsigned char JOURNAL_MAGIC[8] = {'H', 'J', 'R', 'N', 'L', '0', '0', '1'};
const int JOURNAL_FORMAT = 1;
const int NUM_KEYS = MAX_PLAYERS + 1;

enum RecordType
{
	HJR_START = 1,
	HJR_COMMAND,
	HJR_QUERY,
	HJR_TURN,
	HJR_LOAD,
	HJR_SAVE,
	HJR_RNG,
	HJR_FLOW,
	HJR_AILOG,
	HJR_STATS,
	HJR_INITIAL,
	HJR_COMBAT,
};

enum ReplayState
{
	HJS_RUNNING,
	HJS_FINISHED,
	HJS_NEEDS_RELOAD,
};

struct Record
{
	unsigned char ucType;
	std::vector<int> ints;
	std::string bytes;
};

struct QueryChange
{
	unsigned int uiUpdate;
	int iOrdinal;
	int iValue;
};

class VectorStream : public FDataStream
{
public:
	VectorStream() : m_pRead(NULL), m_uiSize(0) {}
	VectorStream(const unsigned char* pData, unsigned int uiSize) : m_pRead(pData), m_uiSize(uiSize) {}
	unsigned int ReadIt(unsigned int uiCount, void* pBuffer)
	{
		unsigned int uiLeft = (m_uiPosition < m_uiSize) ? m_uiSize - m_uiPosition : 0;
		if(uiCount > uiLeft)
		{
			memset((unsigned char*)pBuffer + uiLeft, 0, uiCount - uiLeft);
			uiCount = uiLeft;
		}
		if(uiCount)
			memcpy(pBuffer, m_pRead + m_uiPosition, uiCount);
		m_uiPosition += uiCount;
		return uiCount;
	}
	unsigned int WriteIt(unsigned int uiCount, const void* pBuffer)
	{
		if(m_uiPosition + uiCount > m_data.size())
			m_data.resize(m_uiPosition + uiCount);
		if(uiCount)
			memcpy(&m_data[m_uiPosition], pBuffer, uiCount);
		m_uiPosition += uiCount;
		return uiCount;
	}
	void Skip(unsigned int uiCount)
	{
		m_uiPosition += uiCount;
	}
	void Rewind()
	{
		m_uiPosition = 0;
	}
	bool AtEnd() const
	{
		return m_pRead ? m_uiPosition >= m_uiSize : true;
	}
	void FastFwd()
	{
		m_uiPosition = m_pRead ? m_uiSize : (unsigned int)m_data.size();
	}
	unsigned int GetEOF() const
	{
		return m_pRead ? m_uiSize : (unsigned int)m_data.size();
	}
	void RaiseException(std::exception&) const
	{
	}

	std::vector<unsigned char> m_data;

private:
	const unsigned char* m_pRead;
	unsigned int m_uiSize;
};

bool s_bEnabled = false;
bool s_bStarted = false;
LONG s_lSnapshotThread = 0;
unsigned int s_uiUpdate = 0;
unsigned int s_uiStep = 0;
int s_iUpdateDepth = 0;
int s_iCommandDepth = 0;
int s_iSaveOrdinal = 0;
int s_iAutoSaveCalls = 0;
int s_iAutoSaveCall = -1;
std::vector<unsigned char> s_data;
std::vector<int> s_map;
int s_aiLast[HumanizedJournal::NUM_HJQ][NUM_KEYS];
int s_aiOrdinal[HumanizedJournal::NUM_HJQ][NUM_KEYS];

bool s_bReplay = false;
bool s_bInjecting = false;
int s_iState = HJS_RUNNING;
std::vector<Record> s_replay;
std::vector<size_t> s_commands;
size_t s_uiNextCommand = 0;
std::vector<size_t> s_turns;
size_t s_uiNextTurn = 0;
std::vector<QueryChange> s_queries[HumanizedJournal::NUM_HJQ][NUM_KEYS];
size_t s_auiNextQuery[HumanizedJournal::NUM_HJQ][NUM_KEYS];
int s_aiValue[HumanizedJournal::NUM_HJQ][NUM_KEYS];
std::string s_strPreGame;
std::string s_strInitial;
unsigned int s_uiInitialPreGame = 0;
int s_iReplayHandicap = -1;
unsigned long s_ulLastRngCalls = 0;
int s_aiLastFlow[2] = {-1, -1};
std::map<unsigned int, std::pair<int, int> > s_rngByUpdate;
int s_iFirstRngDivergence = -1;
unsigned int s_uiEndUpdate = 0;
std::vector<std::vector<int> > s_reloadSources;
size_t s_uiNextReload = 0;
int s_aiReload[3] = {-1, -1, -1};
int s_iReloadAutoMoves = -1;
int s_iFirstDivergence = -1;
int s_iDropped = 0;
int s_iMissedQueries = 0;
int s_iInjected = 0;
int s_iLateCommands = 0;

volatile LONG s_lLockOwner = 0;
int s_iLockDepth = 0;

struct JournalGuard
{
	JournalGuard()
	{
		LONG lMe = (LONG)GetCurrentThreadId();
		if(s_lLockOwner == lMe)
		{
			s_iLockDepth++;
			return;
		}
		while(InterlockedCompareExchange(&s_lLockOwner, lMe, 0) != 0)
			Sleep(0);
		s_iLockDepth = 1;
	}
	~JournalGuard()
	{
		if(--s_iLockDepth == 0)
			InterlockedExchange(&s_lLockOwner, 0);
	}
};

typedef unsigned long (__cdecl* ZCompressBoundFn)(unsigned long);
typedef int (__cdecl* ZCompress2Fn)(unsigned char*, unsigned long*, const unsigned char*, unsigned long, int);
typedef int (__cdecl* ZUncompressFn)(unsigned char*, unsigned long*, const unsigned char*, unsigned long);

FARPROC ZLibProc(const char* szName)
{
	HMODULE hZLib = GetModuleHandleA("zlib1.dll");
	if(!hZLib)
		hZLib = LoadLibraryA("zlib1.dll");
	return hZLib ? GetProcAddress(hZLib, szName) : NULL;
}

bool Deflate(const std::vector<unsigned char>& in, std::vector<unsigned char>& out)
{
	ZCompressBoundFn pfnBound = (ZCompressBoundFn)ZLibProc("compressBound");
	ZCompress2Fn pfnCompress = (ZCompress2Fn)ZLibProc("compress2");
	if(!pfnBound || !pfnCompress || in.empty())
		return false;
	unsigned long ulSize = pfnBound((unsigned long)in.size());
	out.resize(ulSize);
	if(pfnCompress(&out[0], &ulSize, &in[0], (unsigned long)in.size(), 6) != 0)
		return false;
	out.resize(ulSize);
	return true;
}

bool Inflate(const unsigned char* pIn, unsigned int uiIn, unsigned int uiOut, std::string& out)
{
	ZUncompressFn pfnUncompress = (ZUncompressFn)ZLibProc("uncompress");
	if(!pfnUncompress || !uiIn || !uiOut)
		return false;
	std::vector<unsigned char> buffer(uiOut);
	unsigned long ulSize = uiOut;
	if(pfnUncompress(&buffer[0], &ulSize, pIn, uiIn) != 0 || ulSize != uiOut)
		return false;
	out.append((const char*)&buffer[0], uiOut);
	return true;
}

void PutVar(unsigned int uiValue)
{
	while(uiValue >= 0x80)
	{
		s_data.push_back((unsigned char)((uiValue & 0x7F) | 0x80));
		uiValue >>= 7;
	}
	s_data.push_back((unsigned char)uiValue);
}

void Append(unsigned char ucType, const int* piInts, int iCount, const void* pBytes, unsigned int uiBytes)
{
	JournalGuard kGuard;
	s_data.push_back(ucType);
	PutVar((unsigned int)iCount);
	for(int i = 0; i < iCount; i++)
		PutVar(((unsigned int)piInts[i] << 1) ^ (unsigned int)(piInts[i] >> 31));
	PutVar(uiBytes);
	if(uiBytes)
		s_data.insert(s_data.end(), (const unsigned char*)pBytes, (const unsigned char*)pBytes + uiBytes);
}

bool GetVar(const unsigned char* pData, unsigned int uiSize, unsigned int& uiPos, unsigned int& uiValue)
{
	uiValue = 0;
	for(int iShift = 0; iShift < 35; iShift += 7)
	{
		if(uiPos >= uiSize)
			return false;
		unsigned char uc = pData[uiPos++];
		uiValue |= (unsigned int)(uc & 0x7F) << iShift;
		if(!(uc & 0x80))
			return true;
	}
	return false;
}

bool Parse(const unsigned char* pData, unsigned int uiSize, std::vector<Record>& records)
{
	unsigned int uiPos = 0;
	while(uiPos < uiSize)
	{
		Record kRecord;
		kRecord.ucType = pData[uiPos++];
		unsigned int uiCount = 0;
		if(!GetVar(pData, uiSize, uiPos, uiCount))
			return false;
		for(unsigned int i = 0; i < uiCount; i++)
		{
			unsigned int u = 0;
			if(!GetVar(pData, uiSize, uiPos, u))
				return false;
			kRecord.ints.push_back((int)((u >> 1) ^ (0U - (u & 1))));
		}
		unsigned int uiBytes = 0;
		if(!GetVar(pData, uiSize, uiPos, uiBytes) || uiBytes > uiSize - uiPos)
			return false;
		kRecord.bytes.assign((const char*)pData + uiPos, uiBytes);
		uiPos += uiBytes;
		records.push_back(kRecord);
	}
	return true;
}

int Now()
{
	return (int)time(NULL);
}

int KeyIndex(int iArg)
{
	return (iArg >= 0 && iArg < MAX_PLAYERS) ? iArg : MAX_PLAYERS;
}

void Log(const char* szFormat, ...)
{
	if(!GC.getLogging())
		return;
	FILogFile* pLog = LOGFILEMGR.GetLog("HumanizedJournal.log", FILogFile::kDontTimeStamp);
	if(!pLog)
		return;
	char szBuffer[1024];
	va_list args;
	va_start(args, szFormat);
	vsprintf_s(szBuffer, szFormat, args);
	va_end(args);
	pLog->Msg(szBuffer);
}

unsigned int Mix(unsigned int uiHash, int iValue)
{
	uiHash ^= (unsigned int)iValue;
	return uiHash * 16777619U;
}

unsigned int PlayerHash(CvPlayer& kPlayer)
{
	unsigned int uiHash = 2166136261U;
	uiHash = Mix(uiHash, kPlayer.GetTreasury()->GetGoldTimes100());
	uiHash = Mix(uiHash, kPlayer.getJONSCultureTimes100());
	uiHash = Mix(uiHash, kPlayer.GetScienceTimes100());
	uiHash = Mix(uiHash, kPlayer.getNumCities());
	uiHash = Mix(uiHash, kPlayer.getNumUnits());
	uiHash = Mix(uiHash, kPlayer.getTotalPopulation());
	int iLoop = 0;
	for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		uiHash = Mix(uiHash, pCity->GetID());
		uiHash = Mix(uiHash, pCity->getPopulation());
		uiHash = Mix(uiHash, pCity->getFood());
		uiHash = Mix(uiHash, pCity->getProduction());
	}
	for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
	{
		uiHash = Mix(uiHash, pUnit->GetID());
		uiHash = Mix(uiHash, pUnit->getX());
		uiHash = Mix(uiHash, pUnit->getY());
		uiHash = Mix(uiHash, pUnit->getDamage());
	}
	return uiHash;
}

void Inject(const Record& kRecord)
{
	const std::vector<int>& v = kRecord.ints;
	int a[16];
	for(int i = 0; i < 16; i++)
		a[i] = (4 + i < (int)v.size()) ? v[4 + i] : 0;
	const char* s = kRecord.bytes.c_str();
	const PlayerTypes p0 = (PlayerTypes)a[0];
	CvDllNetMessageHandler h;
	s_bInjecting = true;
	s_iInjected++;
	switch(v[3])
	{
	case HumanizedJournal::HJC_ADVANCED_START_ACTION: h.ResponseAdvancedStartAction(p0, (AdvancedStartActionTypes)a[1], a[2], a[3], a[4], a[5] != 0); break;
	case HumanizedJournal::HJC_AUTO_MISSION: h.ResponseAutoMission(p0, a[1]); break;
	case HumanizedJournal::HJC_BARBARIAN_RANSOM: h.ResponseBarbarianRansom(p0, a[1], a[2]); break;
	case HumanizedJournal::HJC_CHANGE_WAR: h.ResponseChangeWar(p0, (TeamTypes)a[1], a[2] != 0); break;
	case HumanizedJournal::HJC_IGNORE_WARNING: h.ResponseIgnoreWarning(p0, (TeamTypes)a[1]); break;
	case HumanizedJournal::HJC_CITY_BUY_PLOT: h.ResponseCityBuyPlot(p0, a[1], a[2], a[3]); break;
	case HumanizedJournal::HJC_CITY_DO_TASK: h.ResponseCityDoTask(p0, a[1], (TaskTypes)a[2], a[3], a[4], a[5] != 0, a[6] != 0, a[7] != 0, a[8] != 0); break;
	case HumanizedJournal::HJC_CITY_POP_ORDER: h.ResponseCityPopOrder(p0, a[1], a[2]); break;
	case HumanizedJournal::HJC_CITY_PURCHASE: h.ResponseCityPurchase(p0, a[1], (UnitTypes)a[2], (BuildingTypes)a[3], (ProjectTypes)a[4]); break;
	case HumanizedJournal::HJC_CITY_PURCHASE_YIELD: h.ResponseCityPurchase(p0, a[1], (UnitTypes)a[2], (BuildingTypes)a[3], (ProjectTypes)a[4], a[5]); break;
	case HumanizedJournal::HJC_CITY_PUSH_ORDER: h.ResponseCityPushOrder(p0, a[1], (OrderTypes)a[2], a[3], a[4] != 0, a[5] != 0, a[6] != 0); break;
	case HumanizedJournal::HJC_CITY_SWAP_ORDER: h.ResponseCitySwapOrder(p0, a[1], a[2]); break;
	case HumanizedJournal::HJC_CHOOSE_ELECTION: h.ResponseChooseElection(p0, a[1], a[2]); break;
	case HumanizedJournal::HJC_DESTROY_UNIT: h.ResponseDestroyUnit(p0, a[1]); break;
	case HumanizedJournal::HJC_DIPLOMACY_FROM_UI: h.ResponseDiplomacyFromUI(p0, (PlayerTypes)a[1], (FromUIDiploEventTypes)a[2], a[3], a[4]); break;
	case HumanizedJournal::HJC_DIPLO_VOTE: h.ResponseDiploVote(p0, (PlayerTypes)a[1]); break;
	case HumanizedJournal::HJC_DO_COMMAND: h.ResponseDoCommand(p0, a[1], (CommandTypes)a[2], a[3], a[4], a[5] != 0); break;
	case HumanizedJournal::HJC_EXTENDED_GAME: h.ResponseExtendedGame(p0); break;
	case HumanizedJournal::HJC_FOUND_PANTHEON: h.ResponseFoundPantheon(p0, (BeliefTypes)a[1]); break;
	case HumanizedJournal::HJC_FOUND_RELIGION: h.ResponseFoundReligion(p0, (ReligionTypes)a[1], s, (BeliefTypes)a[2], (BeliefTypes)a[3], (BeliefTypes)a[4], (BeliefTypes)a[5], a[6], a[7]); break;
	case HumanizedJournal::HJC_ENHANCE_RELIGION: h.ResponseEnhanceReligion(p0, (ReligionTypes)a[1], s, (BeliefTypes)a[2], (BeliefTypes)a[3], a[4], a[5]); break;
	case HumanizedJournal::HJC_MOVE_SPY: h.ResponseMoveSpy(p0, a[1], a[2], a[3], a[4] != 0); break;
	case HumanizedJournal::HJC_STAGE_COUP: h.ResponseStageCoup(p0, a[1]); break;
	case HumanizedJournal::HJC_FAITH_PURCHASE: h.ResponseFaithPurchase(p0, (FaithPurchaseTypes)a[1], a[2]); break;
	case HumanizedJournal::HJC_LEAGUE_VOTE_ENACT: h.ResponseLeagueVoteEnact((LeagueTypes)a[0], a[1], (PlayerTypes)a[2], a[3], a[4]); break;
	case HumanizedJournal::HJC_LEAGUE_VOTE_REPEAL: h.ResponseLeagueVoteRepeal((LeagueTypes)a[0], a[1], (PlayerTypes)a[2], a[3], a[4]); break;
	case HumanizedJournal::HJC_LEAGUE_VOTE_ABSTAIN: h.ResponseLeagueVoteAbstain((LeagueTypes)a[0], (PlayerTypes)a[1], a[2]); break;
	case HumanizedJournal::HJC_LEAGUE_PROPOSE_ENACT: h.ResponseLeagueProposeEnact((LeagueTypes)a[0], (ResolutionTypes)a[1], (PlayerTypes)a[2], a[3]); break;
	case HumanizedJournal::HJC_LEAGUE_PROPOSE_REPEAL: h.ResponseLeagueProposeRepeal((LeagueTypes)a[0], a[1], (PlayerTypes)a[2]); break;
	case HumanizedJournal::HJC_LEAGUE_EDIT_NAME: h.ResponseLeagueEditName((LeagueTypes)a[0], (PlayerTypes)a[1], s); break;
	case HumanizedJournal::HJC_SET_SWAPPABLE_GREAT_WORK: h.ResponseSetSwappableGreatWork(p0, a[1], a[2]); break;
	case HumanizedJournal::HJC_SWAP_GREAT_WORKS: h.ResponseSwapGreatWorks(p0, a[1], (PlayerTypes)a[2], a[3]); break;
	case HumanizedJournal::HJC_MOVE_GREAT_WORKS: h.ResponseMoveGreatWorks(p0, a[1], a[2], a[3], a[4], a[5], a[6]); break;
	case HumanizedJournal::HJC_CHANGE_IDEOLOGY: h.ResponseChangeIdeology(p0); break;
	case HumanizedJournal::HJC_GIFT_UNIT: h.ResponseGiftUnit(p0, (PlayerTypes)a[1], a[2]); break;
	case HumanizedJournal::HJC_LAUNCH_SPACESHIP: h.ResponseLaunchSpaceship(p0, (VictoryTypes)a[1]); break;
	case HumanizedJournal::HJC_LIBERATE_PLAYER: h.ResponseLiberatePlayer(p0, (PlayerTypes)a[1], a[2]); break;
	case HumanizedJournal::HJC_MINOR_BULLY_GOLD: h.ResponseMinorCivBullyGold(p0, (PlayerTypes)a[1], a[2]); break;
	case HumanizedJournal::HJC_MINOR_BULLY_UNIT: h.ResponseMinorCivBullyUnit(p0, (PlayerTypes)a[1], (UnitTypes)a[2]); break;
	case HumanizedJournal::HJC_MINOR_GIFT_GOLD: h.ResponseMinorCivGiftGold(p0, (PlayerTypes)a[1], a[2]); break;
	case HumanizedJournal::HJC_MINOR_GIFT_TILE: h.ResponseMinorCivGiftTileImprovement(p0, (PlayerTypes)a[1], a[2], a[3]); break;
	case HumanizedJournal::HJC_MINOR_BUYOUT: h.ResponseMinorCivBuyout(p0, (PlayerTypes)a[1]); break;
	case HumanizedJournal::HJC_MINOR_NO_UNIT_SPAWNING: h.ResponseMinorNoUnitSpawning(p0, (PlayerTypes)a[1], a[2] != 0); break;
	case HumanizedJournal::HJC_PLAYER_DEAL_FINALIZED: h.ResponsePlayerDealFinalized(p0, (PlayerTypes)a[1], (PlayerTypes)a[2], a[3] != 0); break;
	case HumanizedJournal::HJC_PLAYER_OPTION: h.ResponsePlayerOption(p0, (PlayerOptionTypes)a[1], a[2] != 0); break;
	case HumanizedJournal::HJC_PLEDGE_MINOR_PROTECTION: h.ResponsePledgeMinorProtection(p0, (PlayerTypes)a[1], a[2] != 0, a[3] != 0); break;
	case HumanizedJournal::HJC_PUSH_MISSION: h.ResponsePushMission(p0, a[1], (MissionTypes)a[2], a[3], a[4], a[5], a[6] != 0); break;
	case HumanizedJournal::HJC_GREAT_PERSON_CHOICE: h.ResponseGreatPersonChoice(p0, (UnitTypes)a[1]); break;
	case HumanizedJournal::HJC_MAYA_BONUS_CHOICE: h.ResponseMayaBonusChoice(p0, (UnitTypes)a[1]); break;
	case HumanizedJournal::HJC_FAITH_GREAT_PERSON_CHOICE: h.ResponseFaithGreatPersonChoice(p0, (UnitTypes)a[1]); break;
	case HumanizedJournal::HJC_GOODY_CHOICE: h.ResponseGoodyChoice(p0, a[1], a[2], (GoodyTypes)a[3], a[4]); break;
	case HumanizedJournal::HJC_ARCHAEOLOGY_CHOICE: h.ResponseArchaeologyChoice(p0, (ArchaeologyChoiceType)a[1]); break;
	case HumanizedJournal::HJC_IDEOLOGY_CHOICE: h.ResponseIdeologyChoice(p0, (PolicyBranchTypes)a[1]); break;
	case HumanizedJournal::HJC_RENAME_CITY: h.ResponseRenameCity(p0, a[1], s); break;
	case HumanizedJournal::HJC_RENAME_UNIT: h.ResponseRenameUnit(p0, a[1], s); break;
	case HumanizedJournal::HJC_RESEARCH: h.ResponseResearch(p0, (TechTypes)a[1], a[2], a[3] != 0); break;
	case HumanizedJournal::HJC_RESEARCH_STEAL: h.ResponseResearch(p0, (TechTypes)a[1], a[2], (PlayerTypes)a[3], a[4] != 0); break;
	case HumanizedJournal::HJC_RETURN_CIVILIAN: h.ResponseReturnCivilian(p0, (PlayerTypes)a[1], a[2], a[3] != 0); break;
	case HumanizedJournal::HJC_SELL_BUILDING: h.ResponseSellBuilding(p0, a[1], (BuildingTypes)a[2]); break;
	case HumanizedJournal::HJC_SET_CITY_AI_FOCUS: h.ResponseSetCityAIFocus(p0, a[1], (CityAIFocusTypes)a[2]); break;
	case HumanizedJournal::HJC_SET_CITY_AVOID_GROWTH: h.ResponseSetCityAvoidGrowth(p0, a[1], a[2] != 0); break;
	case HumanizedJournal::HJC_SWAP_UNITS: h.ResponseSwapUnits(p0, a[1], (MissionTypes)a[2], a[3], a[4], a[5], a[6] != 0); break;
	case HumanizedJournal::HJC_UPDATE_CITY_CITIZENS: h.ResponseUpdateCityCitizens(p0, a[1]); break;
	case HumanizedJournal::HJC_UPDATE_POLICIES: h.ResponseUpdatePolicies(p0, a[1] != 0, a[2], a[3] != 0); break;
	case HumanizedJournal::HJC_DEAL_PROPOSED:
	{
		CvDeal kDeal;
		VectorStream kStream((const unsigned char*)kRecord.bytes.data(), (unsigned int)kRecord.bytes.size());
		kStream >> kDeal;
		CvDllGameDeals kDeals(GC.getGame().GetGameDeals());
		CvDllDeal kDllDeal(&kDeal);
		kDeals.AddProposedDeal(&kDllDeal);
		break;
	}
	case HumanizedJournal::HJC_DEAL_FINALIZE:
	{
		CvDllGameDeals kDeals(GC.getGame().GetGameDeals());
		kDeals.FinalizeDeal(p0, (PlayerTypes)a[1], a[2] != 0);
		break;
	}
	case HumanizedJournal::HJC_SET_TURN_ACTIVE: CvDllPlayer(&GET_PLAYER(p0)).SetTurnActive(a[1] != 0, a[2] != 0); break;
	case HumanizedJournal::HJC_DISCONNECTED: CvDllPlayer(&GET_PLAYER(p0)).Disconnected(); break;
	case HumanizedJournal::HJC_RECONNECTED: CvDllPlayer(&GET_PLAYER(p0)).Reconnected(); break;
	case HumanizedJournal::HJC_DIPLO_REQUEST_COMPLETE: CvDllPlayer(&GET_PLAYER(p0)).ActiveDiplomacyRequestComplete(); break;
	case HumanizedJournal::HJC_BUSY_UNIT_UPDATES: CvDllPlayer(&GET_PLAYER(p0)).SetBusyUnitUpdatesRemaining(a[1]); break;
	case HumanizedJournal::HJC_UNIT_DO_COMMAND:
	{
		CvUnit* pUnit = GET_PLAYER(p0).getUnit(a[1]);
		if(pUnit)
			CvDllUnit(pUnit).DoCommand((CommandTypes)a[2], a[3], a[4]);
		break;
	}
	case HumanizedJournal::HJC_CHANGE_NUM_GAME_TURN_ACTIVE: CvDllGame(&GC.getGame()).ChangeNumGameTurnActive(a[0], kRecord.bytes.c_str()); break;
	case HumanizedJournal::HJC_SET_PAUSE_PLAYER: CvDllGame(&GC.getGame()).SetPausePlayer(p0); break;
	case HumanizedJournal::HJC_SET_LAST_TURN_AI_PROCESSED: CvDllGame(&GC.getGame()).SetLastTurnAICivsProcessed(); break;
	case HumanizedJournal::HJC_SET_FORCE_ENDING_TURN: GC.getGame().SetForceEndingTurn(a[0] != 0); break;
	case HumanizedJournal::HJC_LUA_RAND: HumanizedJournal::LuaRand(a[0], a[1], s); break;
	default: Log("replay: unknown command %d", v[3]); break;
	}
	s_bInjecting = false;
}

void InjectDue(bool bLate)
{
	while(s_uiNextCommand < s_commands.size())
	{
		const Record& kRecord = s_replay[s_commands[s_uiNextCommand]];
		if(kRecord.ucType == HJR_LOAD)
		{
			if(kRecord.ints[0] != (int)s_uiUpdate)
				return;
			s_uiNextCommand++;
			s_iReloadAutoMoves = kRecord.ints.size() >= 4 ? kRecord.ints[3] : -1;
			s_aiReload[0] = s_aiReload[1] = s_aiReload[2] = -1;
			if(s_uiNextReload < s_reloadSources.size())
			{
				const std::vector<int>& source = s_reloadSources[s_uiNextReload++];
				for(int i = 0; i < 3 && i < (int)source.size(); i++)
					s_aiReload[i] = source[i];
			}
			s_iState = HJS_NEEDS_RELOAD;
			return;
		}
		const unsigned int uiAt = (unsigned int)kRecord.ints[0];
		const bool bInside = kRecord.ints[1] != 0;
		if(uiAt > s_uiUpdate || (uiAt == s_uiUpdate && bInside != bLate))
			return;
		if(uiAt < s_uiUpdate || bInside)
			s_iLateCommands++;
		s_uiNextCommand++;
		Inject(kRecord);
	}
}

void ResetQueries()
{
	for(int q = 0; q < HumanizedJournal::NUM_HJQ; q++)
	{
		for(int k = 0; k < NUM_KEYS; k++)
		{
			s_aiLast[q][k] = 0;
			s_aiOrdinal[q][k] = 0;
			s_aiValue[q][k] = 0;
		}
	}
}

void NextStep()
{
	s_uiStep++;
	for(int q = 0; q < HumanizedJournal::NUM_HJQ; q++)
	{
		for(int k = 0; k < NUM_KEYS; k++)
			s_aiOrdinal[q][k] = 0;
	}
}

bool Query(HumanizedJournal::QueryType eQuery, int iArg, bool bReal)
{
	if(!s_bEnabled)
		return bReal;
	const int iKey = KeyIndex(iArg);
	if(s_iUpdateDepth == 0 && s_iCommandDepth == 0)
		return s_bReplay ? s_aiValue[eQuery][iKey] != 0 : bReal;
	const int iOrdinal = s_aiOrdinal[eQuery][iKey]++;
	if(s_bReplay)
	{
		std::vector<QueryChange>& changes = s_queries[eQuery][iKey];
		size_t& uiNext = s_auiNextQuery[eQuery][iKey];
		while(uiNext < changes.size() && (changes[uiNext].uiUpdate < s_uiStep || (changes[uiNext].uiUpdate == s_uiStep && changes[uiNext].iOrdinal <= iOrdinal)))
		{
			if(changes[uiNext].uiUpdate != s_uiStep || changes[uiNext].iOrdinal != iOrdinal)
			{
				s_iMissedQueries++;
				Log("replay: query %d(%d) recorded at step %u #%d = %d, applied at step %u #%d update %u", (int)eQuery, iArg, changes[uiNext].uiUpdate, changes[uiNext].iOrdinal, changes[uiNext].iValue, s_uiStep, iOrdinal, s_uiUpdate);
			}
			s_aiValue[eQuery][iKey] = changes[uiNext].iValue;
			uiNext++;
		}
		bReal = s_aiValue[eQuery][iKey] != 0;
	}
	const int iValue = bReal ? 1 : 0;
	if(iValue != s_aiLast[eQuery][iKey])
	{
		s_aiLast[eQuery][iKey] = iValue;
		int aiInts[5] = {(int)s_uiStep, (int)eQuery, iArg, iOrdinal, iValue};
		Append(HJR_QUERY, aiInts, 5, NULL, 0);
	}
	return bReal;
}

bool RecordCommand(HumanizedJournal::CommandType eType, const int* piArgs, int iArgs, const void* pBytes, unsigned int uiBytes)
{
	if(s_bReplay && !s_bInjecting)
	{
		s_iDropped++;
		return false;
	}
	NextStep();
	int aiInts[4 + 16];
	aiInts[0] = (int)s_uiUpdate;
	aiInts[1] = (s_iUpdateDepth > 0) ? 1 : 0;
	aiInts[2] = Now();
	aiInts[3] = (int)eType;
	while(iArgs > 0 && piArgs[iArgs - 1] == 0)
		iArgs--;
	for(int i = 0; i < iArgs; i++)
		aiInts[4 + i] = piArgs[i];
	Append(HJR_COMMAND, aiInts, 4 + iArgs, pBytes, uiBytes);
	return true;
}
}

namespace HumanizedJournal
{
bool IsEnabled()
{
	return s_bEnabled;
}

bool IsReplaying()
{
	return s_bReplay;
}

void Reset()
{
	JournalGuard kGuard;
	s_bEnabled = false;
	s_bStarted = false;
	s_uiUpdate = 0;
	s_uiStep = 0;
	s_iUpdateDepth = 0;
	s_iCommandDepth = 0;
	s_ulLastRngCalls = 0;
	s_aiLastFlow[0] = s_aiLastFlow[1] = -1;
	s_data.clear();
	s_map.clear();
	for(int q = 0; q < HumanizedJournal::NUM_HJQ; q++)
	{
		for(int k = 0; k < NUM_KEYS; k++)
		{
			s_aiLast[q][k] = 0;
			s_aiOrdinal[q][k] = 0;
		}
	}
}

HandicapTypes InitHandicap(HandicapTypes eHandicap)
{
	return (s_bReplay && s_iReplayHandicap >= 0) ? (HandicapTypes)s_iReplayHandicap : eHandicap;
}

void Start(HandicapTypes eHandicap)
{
	Reset();
	s_bEnabled = true;
	VectorStream kPreGame;
	CvPreGame::write(kPreGame);
	int aiInts[3] = {JOURNAL_FORMAT, Now(), (int)eHandicap};
	Append(HJR_START, aiInts, 3, kPreGame.m_data.empty() ? NULL : &kPreGame.m_data[0], (unsigned int)kPreGame.m_data.size());
}

void Read(FDataStream& kStream)
{
	unsigned char aucMagic[8];
	kStream.ReadIt(8, aucMagic);
	unsigned int uiEnabled = 0;
	unsigned int uiUpdate = 0;
	unsigned int uiStep = 0;
	unsigned int uiSize = 0;
	kStream >> uiEnabled;
	kStream >> uiUpdate;
	kStream >> uiStep;
	kStream >> uiSize;
	std::vector<unsigned char> data(uiSize);
	if(uiSize)
		kStream.ReadIt(uiSize, &data[0]);
	JournalGuard kGuard;
	s_data.swap(data);
	s_map.clear();
	s_bEnabled = uiEnabled != 0 && memcmp(aucMagic, JOURNAL_MAGIC, 8) == 0;
	s_uiUpdate = uiUpdate;
	s_uiStep = uiStep;
	s_bStarted = true;
	s_iUpdateDepth = 0;
	s_iCommandDepth = 0;
	if(!s_bEnabled)
		return;
	for(int q = 0; q < HumanizedJournal::NUM_HJQ; q++)
	{
		for(int k = 0; k < NUM_KEYS; k++)
		{
			s_aiLast[q][k] = 0;
			s_aiOrdinal[q][k] = 0;
		}
	}
	int aiInts[4] = {(int)s_uiUpdate, Now(), (int)s_uiStep, ProcessPlayerAutoMoves() ? 1 : 0};
	Append(HJR_LOAD, aiInts, 4, NULL, 0);
}

void Write(FDataStream& kStream)
{
	std::vector<unsigned char> data;
	unsigned int uiEnabled = 0;
	unsigned int uiUpdate = 0;
	unsigned int uiStep = 0;
	{
		JournalGuard kGuard;
		if(s_bEnabled && s_lSnapshotThread != (LONG)GetCurrentThreadId())
		{
			int aiInts[5] = {(int)s_uiUpdate, (s_iUpdateDepth > 0) ? 1 : 0, Now(), s_iSaveOrdinal++, s_iAutoSaveCall};
			Append(HJR_SAVE, aiInts, 5, NULL, 0);
		}
		data = s_data;
		uiEnabled = s_bEnabled ? 1 : 0;
		uiUpdate = s_uiUpdate;
		uiStep = s_uiStep;
	}
	unsigned int uiSize = (unsigned int)data.size();
	kStream.WriteIt(8, JOURNAL_MAGIC);
	kStream << uiEnabled;
	kStream << uiUpdate;
	kStream << uiStep;
	kStream << uiSize;
	if(uiSize)
		kStream.WriteIt(uiSize, &data[0]);
}

int* HealedCounter()
{
	static int s_aiHealed[MAX_PLAYERS];
	return s_aiHealed;
}

void AppendStats()
{
	const int iTurn = GC.getGame().getGameTurn();
	for(int i = 0; i < MAX_MAJOR_CIVS; i++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)i);
		if(!kPlayer.isAlive())
			continue;
		int iLuxuries = 0;
		for(int iR = 0; iR < GC.getNumResourceInfos(); iR++)
		{
			CvResourceInfo* pkResource = GC.getResourceInfo((ResourceTypes)iR);
			if(pkResource && pkResource->getResourceUsage() == RESOURCEUSAGE_LUXURY && kPlayer.getNumResourceAvailable((ResourceTypes)iR, true) > 0)
				iLuxuries++;
		}
		int iFood = 0;
		int iProduction = 0;
		int iWorked = 0;
		int iSpecialists = 0;
		int iLoop = 0;
		int aiRoles[6] = {0, 0, 0, 0, 0, 0};
		const int iSiege = GC.getInfoTypeForString("UNITCOMBAT_SIEGE", true);
		const int iMounted = GC.getInfoTypeForString("UNITCOMBAT_MOUNTED", true);
		const int iArmor = GC.getInfoTypeForString("UNITCOMBAT_ARMOR", true);
		for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
		{
			if(!pUnit->IsCombatUnit() && !pUnit->IsCanAttackRanged())
				continue;
			const int iCombat = (int)pUnit->getUnitCombatType();
			const int iRole = pUnit->getDomainType() == DOMAIN_AIR ? 5 : pUnit->getDomainType() == DOMAIN_SEA ? 4 : iCombat == iSiege ? 2 : (iCombat == iMounted || iCombat == iArmor) ? 3 : pUnit->isRanged() ? 1 : 0;
			aiRoles[iRole]++;
		}
		for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			iFood += pCity->foodDifference();
			iProduction += pCity->getYieldRate(YIELD_PRODUCTION, false);
			iWorked += pCity->GetCityCitizens()->GetNumCitizensWorkingPlots();
			iSpecialists += pCity->GetCityCitizens()->GetTotalSpecialistCount();
		}
		int aiPlayer[] =
		{
			iTurn, i, 0, 1,
			kPlayer.isHuman() ? 1 : 0, kPlayer.getNumCities(), kPlayer.getTotalPopulation(), iFood, iProduction, kPlayer.GetScience(),
			kPlayer.GetTreasury()->GetGold(), kPlayer.calculateGoldRate(), kPlayer.GetTotalJONSCulturePerTurn(), kPlayer.GetTotalFaithPerTurn(),
			kPlayer.GetHappiness(), kPlayer.GetUnhappiness(), kPlayer.GetExcessHappiness(), iLuxuries, kPlayer.GetHappinessFromResources(),
			kPlayer.GetHappinessFromCities(), kPlayer.GetHappinessFromBuildings(), kPlayer.GetHappinessFromPolicies(), kPlayer.GetHappinessFromMinorCivs(),
			GET_TEAM(kPlayer.getTeam()).GetTeamTechs()->GetNumTechsKnown(), kPlayer.GetPlayerPolicies()->GetNumPoliciesOwned(),
			kPlayer.GetNumUnitsWithUnitAI(UNITAI_WORKER), kPlayer.getNumMilitaryUnits(), kPlayer.GetCurrentEra(), kPlayer.getGoldenAgeTurns(),
			kPlayer.GetTrade()->GetNumTradeRoutesUsed(false), iWorked, iSpecialists, (int)kPlayer.GetPlayerTechs()->GetCurrentResearch(),
			kPlayer.GetTreasury()->GetExpensePerTurnUnitMaintenance(), kPlayer.calculateMilitaryMight(), aiRoles[0], aiRoles[1], aiRoles[2], aiRoles[3], aiRoles[4], aiRoles[5]
		};
		Append(HJR_STATS, aiPlayer, sizeof(aiPlayer) / sizeof(aiPlayer[0]), NULL, 0);
		for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			int iOrder = pCity->getProductionUnit() != NO_UNIT ? 1 : pCity->getProductionBuilding() != NO_BUILDING ? 2 : pCity->getProductionProject() != NO_PROJECT ? 3 : pCity->getProductionProcess() != NO_PROCESS ? 4 : 0;
			int iItem = iOrder == 1 ? (int)pCity->getProductionUnit() : iOrder == 2 ? (int)pCity->getProductionBuilding() : iOrder == 3 ? (int)pCity->getProductionProject() : iOrder == 4 ? (int)pCity->getProductionProcess() : -1;
			int aiCity[] =
			{
				iTurn, i, 1, 1,
				pCity->GetID(), pCity->getX(), pCity->getY(), pCity->isCapital() ? 1 : 0, pCity->getPopulation(), pCity->foodDifference(),
				pCity->getFood(), pCity->growthThreshold(), pCity->getYieldRate(YIELD_PRODUCTION, false), pCity->getYieldRate(YIELD_SCIENCE, false),
				pCity->getYieldRate(YIELD_GOLD, false), pCity->getJONSCulturePerTurn(), pCity->GetFaithPerTurn(), pCity->GetLocalHappiness(),
				pCity->GetCityCitizens()->GetNumCitizensWorkingPlots(), pCity->GetCityCitizens()->GetTotalSpecialistCount(), (int)pCity->GetCityCitizens()->GetFocusType(),
				iOrder, iItem, pCity->getProduction(), pCity->getProductionNeeded()
			};
			CvString strName = pCity->getName();
			Append(HJR_STATS, aiCity, sizeof(aiCity) / sizeof(aiCity[0]), strName.c_str(), (unsigned int)strName.length());
		}
	}
}

void AppendMap()
{
	const int iTurn = GC.getGame().getGameTurn();
	CvMap& kMap = GC.getMap();
	const int iPlots = kMap.numPlots();
	const bool bFull = (int)s_map.size() != iPlots * MAP_FIELDS;
	s_map.resize(iPlots * MAP_FIELDS, 0);
	std::vector<int> changes;
	changes.push_back(iTurn);
	changes.push_back(-1);
	changes.push_back(3);
	changes.push_back(1);
	changes.push_back(kMap.getGridWidth());
	for(int iP = 0; iP < iPlots; iP++)
	{
		const CvPlot* pPlot = kMap.plotByIndexUnchecked(iP);
		const int aiNow[MAP_FIELDS] = {(int)pPlot->getOwner(), (int)pPlot->getImprovementType(), (pPlot->IsImprovementPillaged() ? 1 : 0) | (pPlot->IsRoutePillaged() ? 2 : 0), (int)pPlot->getRouteType(), (int)pPlot->getFeatureType()};
		int* piPrev = &s_map[iP * MAP_FIELDS];
		bool bChanged = bFull;
		for(int f = 0; f < MAP_FIELDS; f++)
		{
			bChanged = bChanged || piPrev[f] != aiNow[f];
			piPrev[f] = aiNow[f];
		}
		if(!bChanged)
			continue;
		changes.push_back(iP);
		changes.insert(changes.end(), aiNow, aiNow + MAP_FIELDS);
	}
	if(changes.size() > 5)
		Append(HJR_STATS, &changes[0], (int)changes.size(), NULL, 0);
	for(int i = 0; i < MAX_PLAYERS; i++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)i);
		if(!kPlayer.isAlive())
			continue;
		int iLoop = 0;
		std::vector<int> units;
		units.push_back(iTurn);
		units.push_back(i);
		units.push_back(4);
		units.push_back(1);
		for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
		{
			const CvPlot* pPlot = pUnit->plot();
			units.push_back(pUnit->GetID());
			units.push_back((int)pUnit->getUnitType());
			units.push_back(pPlot ? pPlot->GetPlotIndex() : -1);
			units.push_back(pUnit->getDamage());
		}
		if(units.size() > 4)
			Append(HJR_STATS, &units[0], (int)units.size(), NULL, 0);
		if(i >= MAX_MAJOR_CIVS)
			continue;
		for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			CvCityCitizens* pCitizens = pCity->GetCityCitizens();
			std::vector<int> worked;
			worked.push_back(iTurn);
			worked.push_back(i);
			worked.push_back(2);
			worked.push_back(1);
			worked.push_back(pCity->GetID());
			for(int iI = 1; iI < NUM_CITY_PLOTS; iI++)
			{
				CvPlot* pPlot = pCitizens->GetCityPlotFromIndex(iI);
				if(pPlot && pCitizens->IsWorkingPlot(pPlot))
					worked.push_back(pPlot->GetPlotIndex());
			}
			Append(HJR_STATS, &worked[0], (int)worked.size(), NULL, 0);
		}
	}
}

void TurnStart()
{
	if(!s_bEnabled)
		return;
	CvGame& kGame = GC.getGame();
	std::vector<int> ints;
	ints.push_back((int)s_uiUpdate);
	ints.push_back(kGame.getGameTurn());
	ints.push_back((int)kGame.getJonRand().getSeed());
	ints.push_back((int)kGame.getJonRand().getCallCount());
	ints.push_back((int)kGame.getMapRand().getSeed());
	unsigned int uiHash = 2166136261U;
	for(int i = 0; i < MAX_PLAYERS; i++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)i);
		if(!kPlayer.isAlive())
			continue;
		unsigned int uiPlayer = PlayerHash(kPlayer);
		uiHash = Mix(uiHash, (int)uiPlayer);
		ints.push_back(i);
		ints.push_back((int)uiPlayer);
	}
	ints.insert(ints.begin() + 2, (int)uiHash);
	{
		JournalGuard kGuard;
		Append(HJR_TURN, &ints[0], (int)ints.size(), NULL, 0);
		AppendStats();
		for(int iP = 0; iP < MAX_MAJOR_CIVS; iP++)
		{
			if(!GET_PLAYER((PlayerTypes)iP).isAlive())
				continue;
			AiLog((PlayerTypes)iP, CvString::format("stats, healed, %d", HealedCounter()[iP]).c_str());
			HealedCounter()[iP] = 0;
		}
		AppendMap();
	}
	if(!s_bReplay)
		return;
	if(s_uiNextTurn >= s_turns.size())
	{
		Log("replay: turn %d has no recorded turn", kGame.getGameTurn());
		return;
	}
	const Record& kRecord = s_replay[s_turns[s_uiNextTurn++]];
	bool bSame = kRecord.ints.size() == ints.size();
	for(size_t i = 1; bSame && i < ints.size(); i++)
		bSame = kRecord.ints[i] == ints[i];
	if(bSame)
	{
		if(kRecord.ints[0] != ints[0])
			Log("replay: turn %d update %d, recorded %d", kGame.getGameTurn(), ints[0], kRecord.ints[0]);
		return;
	}
	if(s_iFirstDivergence < 0)
		s_iFirstDivergence = kGame.getGameTurn();
	Log("replay: turn %d diverged: recorded turn %d update %d hash %08x seed %08x calls %d, replay update %d hash %08x seed %08x calls %d",
	    kGame.getGameTurn(), kRecord.ints.size() > 1 ? kRecord.ints[1] : -1, kRecord.ints[0], kRecord.ints.size() > 2 ? kRecord.ints[2] : 0,
	    kRecord.ints.size() > 3 ? kRecord.ints[3] : 0, kRecord.ints.size() > 4 ? kRecord.ints[4] : 0, ints[0], ints[2], ints[3], ints[4]);
	for(size_t i = 6; i + 1 < kRecord.ints.size() && i + 1 < ints.size(); i += 2)
	{
		if(kRecord.ints[i] != ints[i] || kRecord.ints[i + 1] != ints[i + 1])
			Log("replay:   player %d recorded %08x, replay player %d %08x", kRecord.ints[i], kRecord.ints[i + 1], ints[i], ints[i + 1]);
	}
}

bool CanAdvanceTurn()
{
	return Query(HJQ_CAN_ADVANCE_TURN, -1, gDLL->CanAdvanceTurn());
}

bool HasReceivedTurnComplete(PlayerTypes ePlayer)
{
	return Query(HJQ_TURN_COMPLETE, ePlayer, gDLL->HasReceivedTurnComplete(ePlayer));
}

bool HasReceivedTurnAllComplete(PlayerTypes ePlayer)
{
	return Query(HJQ_TURN_ALL_COMPLETE, ePlayer, gDLL->HasReceivedTurnAllComplete(ePlayer));
}

bool HasReceivedTurnAllCompleteFromAllPlayers()
{
	return Query(HJQ_TURN_ALL_COMPLETE_FROM_ALL, -1, gDLL->HasReceivedTurnAllCompleteFromAllPlayers());
}

bool AllAICivsProcessedThisTurn()
{
	return Query(HJQ_AI_CIVS_PROCESSED, -1, gDLL->allAICivsProcessedThisTurn());
}

bool HasSentTurnComplete()
{
	return Query(HJQ_SENT_TURN_COMPLETE, -1, gDLL->HasSentTurnComplete());
}

bool IsDiploActive()
{
	return Query(HJQ_DIPLO_ACTIVE, -1, GC.GetEngineUserInterface()->isDiploActive());
}

bool CanEndTurn()
{
	return Query(HJQ_CAN_END_TURN, -1, GC.GetEngineUserInterface()->canEndTurn());
}

bool IsMPAutoEndTurnEnabled()
{
	return Query(HJQ_MP_AUTO_END_TURN, -1, GC.GetEngineUserInterface()->IsMPAutoEndTurnEnabled());
}

bool SendTurnUnready()
{
	return Query(HJQ_TURN_UNREADY, -1, gDLL->sendTurnUnready());
}

void Event(int eType, PlayerTypes ePlayer, int a0, int a1, int a2, int a3, int a4, int a5)
{
	if(!s_bEnabled)
		return;
	std::vector<int> args;
	args.push_back(a0);
	args.push_back(a1);
	args.push_back(a2);
	args.push_back(a3);
	args.push_back(a4);
	args.push_back(a5);
	GC.getGame().addReplayEvent(eType, ePlayer, args);
}

void Combat(const CvCombatInfo& kInfo)
{
	if(!s_bEnabled)
		return;
	const CvUnit* pAttacker = kInfo.getUnit(BATTLE_UNIT_ATTACKER);
	const CvCity* pAttackerCity = kInfo.getCity(BATTLE_UNIT_ATTACKER);
	const CvUnit* pDefender = kInfo.getUnit(BATTLE_UNIT_DEFENDER);
	const CvCity* pDefenderCity = kInfo.getCity(BATTLE_UNIT_DEFENDER);
	const CvPlot* pPlot = kInfo.getPlot();
	const int iFlags = (kInfo.getAttackIsRanged() ? 1 : 0) | (kInfo.getAttackIsBombingMission() ? 2 : 0) | (kInfo.getAttackIsAirSweep() ? 4 : 0) | (kInfo.getAttackIsNuclear() ? 8 : 0) | (pDefenderCity ? 16 : 0) | (pAttackerCity ? 32 : 0) | (kInfo.getDefenderCaptured() ? 64 : 0);
	int aiInts[] =
	{
		GC.getGame().getGameTurn(),
		pAttacker ? (int)pAttacker->getOwner() : pAttackerCity ? (int)pAttackerCity->getOwner() : -1,
		pAttacker ? (int)pAttacker->getUnitType() : -1,
		pAttacker ? pAttacker->GetID() : pAttackerCity ? pAttackerCity->GetID() : -1,
		pAttacker ? pAttacker->plot()->GetPlotIndex() : pAttackerCity ? pAttackerCity->plot()->GetPlotIndex() : -1,
		pAttacker ? pAttacker->getDamage() : pAttackerCity ? pAttackerCity->getDamage() : 0,
		kInfo.getFinalDamage(BATTLE_UNIT_ATTACKER),
		pAttacker ? pAttacker->GetMaxHitPoints() : pAttackerCity ? pAttackerCity->GetMaxHitPoints() : 0,
		pDefender ? (int)pDefender->getOwner() : pDefenderCity ? (int)pDefenderCity->getOwner() : -1,
		pDefender ? (int)pDefender->getUnitType() : -1,
		pDefender ? pDefender->GetID() : pDefenderCity ? pDefenderCity->GetID() : -1,
		pDefender ? pDefender->getDamage() : pDefenderCity ? pDefenderCity->getDamage() : 0,
		kInfo.getFinalDamage(BATTLE_UNIT_DEFENDER),
		pDefender ? pDefender->GetMaxHitPoints() : pDefenderCity ? pDefenderCity->GetMaxHitPoints() : 0,
		pPlot ? pPlot->GetPlotIndex() : -1,
		iFlags
	};
	Append(HJR_COMBAT, aiInts, sizeof(aiInts) / sizeof(aiInts[0]), NULL, 0);
}

void Healed(PlayerTypes ePlayer, int iHP)
{
	if(ePlayer >= 0 && ePlayer < MAX_PLAYERS)
		HealedCounter()[ePlayer] += iHP;
}

void AiLog(PlayerTypes ePlayer, const char* szLine)
{
	if(!s_bEnabled || szLine == NULL)
		return;
	int aiInts[] = {GC.getGame().getGameTurn(), (int)ePlayer};
	Append(HJR_AILOG, aiInts, 2, szLine, (unsigned int)strlen(szLine));
}

bool& ProcessPlayerAutoMoves()
{
	static bool s_bProcessPlayerAutoMoves = false;
	return s_bProcessPlayerAutoMoves;
}

void AppendInitial()
{
	VectorStream kPreGame;
	CvPreGame::write(kPreGame);
	VectorStream kBody;
	s_lSnapshotThread = (LONG)GetCurrentThreadId();
	CvDllGame(&GC.getGame()).Write(kBody);
	CvDllMap(&GC.getMap()).Write(kBody);
	for(int i = 0; i < MAX_TEAMS; i++)
		CvDllTeam(&GET_TEAM((TeamTypes)i)).Write(kBody);
	for(int i = 0; i < MAX_PLAYERS; i++)
		CvDllPlayer(&GET_PLAYER((PlayerTypes)i)).Write(kBody);
	CvDllGame(&GC.getGame()).WriteSupportingClassData(kBody);
	s_lSnapshotThread = 0;
	std::vector<unsigned char> packed;
	const bool bPacked = Deflate(kBody.m_data, packed);
	const std::vector<unsigned char>& body = bPacked ? packed : kBody.m_data;
	std::vector<unsigned char> bytes(kPreGame.m_data);
	bytes.insert(bytes.end(), body.begin(), body.end());
	int aiInts[5] = {(int)s_uiUpdate, (int)kPreGame.m_data.size(), (int)kBody.m_data.size(), GC.getGame().getGameTurn(), bPacked ? (int)packed.size() : 0};
	Append(HJR_INITIAL, aiInts, 5, bytes.empty() ? NULL : &bytes[0], (unsigned int)bytes.size());
}

void GameStarted()
{
	if(s_bEnabled && !s_bStarted && !s_bReplay)
		AppendInitial();
	s_bStarted = true;
}

int LuaRand(int iKind, int iMax, const char* szLog)
{
	if(s_bEnabled && s_bStarted && s_iUpdateDepth == 0 && s_iCommandDepth == 0)
	{
		int aiArgs[2] = {iKind, iMax};
		if(!RecordCommand(HJC_LUA_RAND, aiArgs, 2, szLog, szLog ? (unsigned int)strlen(szLog) : 0))
			return 0;
	}
	if(iKind == 1)
		return GC.getGame().getMapRandNum(iMax, szLog);
	return GC.getGame().getJonRand().get((unsigned short)iMax, szLog);
}

void AutoSave(bool bInitial, bool bPostTurn)
{
	const int iPrevious = s_iAutoSaveCall;
	s_iAutoSaveCall = (s_bEnabled && s_iUpdateDepth > 0) ? s_iAutoSaveCalls++ : -1;
	gDLL->AutoSave(bInitial, bPostTurn);
	s_iAutoSaveCall = iPrevious;
}

bool External(CommandType eType, int iValue)
{
	if(!s_bEnabled || s_iUpdateDepth > 0 || s_iCommandDepth > 0)
		return true;
	return RecordCommand(eType, &iValue, 1, NULL, 0);
}

bool DealProposed(const CvDeal& kDeal)
{
	if(!s_bEnabled || s_iCommandDepth > 0)
		return true;
	VectorStream kStream;
	kStream << kDeal;
	return RecordCommand(HJC_DEAL_PROPOSED, NULL, 0, kStream.m_data.empty() ? NULL : &kStream.m_data[0], (unsigned int)kStream.m_data.size());
}

UpdateScope::UpdateScope()
{
	if(!s_bEnabled)
		return;
	if(s_iUpdateDepth == 0 && s_bReplay && s_iState == HJS_RUNNING)
		InjectDue(false);
	if(s_iUpdateDepth++ > 0)
		return;
	s_uiUpdate++;
	s_iSaveOrdinal = 0;
	s_iAutoSaveCalls = 0;
	NextStep();
}

UpdateScope::~UpdateScope()
{
	if(!s_bEnabled || s_iUpdateDepth == 0)
		return;
	if(--s_iUpdateDepth > 0)
		return;
	CvGame& kGame = GC.getGame();
	const PlayerTypes eActive = kGame.getActivePlayer();
	if(eActive != NO_PLAYER)
	{
		const CvPlayer& kActive = GET_PLAYER(eActive);
		int iFlags = (kActive.isTurnActive() ? 1 : 0) | (kActive.isEndTurn() ? 2 : 0) | (kActive.isAutoMoves() ? 4 : 0) | (kActive.hasProcessedAutoMoves() ? 8 : 0) |
		             (kActive.hasBusyUnit() ? 16 : 0) | (kActive.hasBusyCity() ? 32 : 0) | (kActive.HasActiveDiplomacyRequests() ? 64 : 0) | (kActive.hasReadyUnit() ? 128 : 0);
		int iActive = kGame.getNumGameTurnActive();
		if(iFlags != s_aiLastFlow[0] || iActive != s_aiLastFlow[1])
		{
			s_aiLastFlow[0] = iFlags;
			s_aiLastFlow[1] = iActive;
			int aiInts[3] = {(int)s_uiUpdate, iFlags, iActive};
			Append(HJR_FLOW, aiInts, 3, NULL, 0);
		}
	}
	const CvRandom& kRand = kGame.getJonRand();
	if(kRand.getCallCount() != s_ulLastRngCalls)
	{
		s_ulLastRngCalls = kRand.getCallCount();
		int aiInts[3] = {(int)s_uiUpdate, (int)kRand.getSeed(), (int)kRand.getCallCount()};
		Append(HJR_RNG, aiInts, 3, NULL, 0);
		if(s_bReplay && s_iFirstRngDivergence < 0)
		{
			std::map<unsigned int, std::pair<int, int> >::const_iterator it = s_rngByUpdate.find(s_uiUpdate);
			if(it == s_rngByUpdate.end() || it->second.first != aiInts[1] || it->second.second != aiInts[2])
			{
				s_iFirstRngDivergence = (int)s_uiUpdate;
				Log("replay: random state first differs after update %u turn %d: recorded %08x calls %d, replay %08x calls %d", s_uiUpdate, GC.getGame().getGameTurn(),
				    it == s_rngByUpdate.end() ? 0 : it->second.first, it == s_rngByUpdate.end() ? -1 : it->second.second, aiInts[1], aiInts[2]);
			}
		}
	}
	if(s_bReplay && s_iState == HJS_RUNNING)
		InjectDue(true);
}

CommandScope::CommandScope(CommandType eType, int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8, const char* szText)
	: m_bAccepted(true)
{
	if(!s_bEnabled)
		return;
	if(s_iCommandDepth++ > 0)
		return;
	int aiArgs[9] = {a0, a1, a2, a3, a4, a5, a6, a7, a8};
	m_bAccepted = RecordCommand(eType, aiArgs, 9, szText, szText ? (unsigned int)strlen(szText) : 0);
}

CommandScope::~CommandScope()
{
	if(s_iCommandDepth > 0)
		s_iCommandDepth--;
}
}

extern "C" unsigned int HumanizedJournalReplayBegin(const unsigned char* pData, unsigned int uiSize)
{
	s_replay.clear();
	s_commands.clear();
	s_turns.clear();
	s_strPreGame.clear();
	s_strInitial.clear();
	s_uiInitialPreGame = 0;
	s_iReplayHandicap = -1;
	s_rngByUpdate.clear();
	s_iFirstRngDivergence = -1;
	for(int q = 0; q < HumanizedJournal::NUM_HJQ; q++)
	{
		for(int k = 0; k < NUM_KEYS; k++)
		{
			s_queries[q][k].clear();
			s_auiNextQuery[q][k] = 0;
		}
	}
	ResetQueries();
	s_uiNextCommand = 0;
	s_uiNextTurn = 0;
	s_uiEndUpdate = 0;
	s_reloadSources.clear();
	s_uiNextReload = 0;
	s_iFirstDivergence = -1;
	s_iDropped = 0;
	s_iMissedQueries = 0;
	s_iInjected = 0;
	s_iLateCommands = 0;
	s_iState = HJS_RUNNING;
	if(!Parse(pData, uiSize, s_replay))
		return 0;
	for(size_t i = 0; i < s_replay.size(); i++)
	{
		const Record& kRecord = s_replay[i];
		switch(kRecord.ucType)
		{
		case HJR_START:
			if(s_strPreGame.empty())
			{
				s_strPreGame = kRecord.bytes;
				s_iReplayHandicap = kRecord.ints.size() >= 3 ? kRecord.ints[2] : -1;
			}
			break;
		case HJR_INITIAL:
			if(s_strInitial.empty() && kRecord.ints.size() >= 5)
			{
				const unsigned int uiPreGame = (unsigned int)kRecord.ints[1];
				const unsigned int uiBody = (unsigned int)kRecord.ints[2];
				const unsigned int uiPacked = (unsigned int)kRecord.ints[4];
				if(uiPreGame + (uiPacked ? uiPacked : uiBody) == kRecord.bytes.size())
				{
					s_strInitial.assign(kRecord.bytes, 0, uiPreGame);
					if(!uiPacked)
						s_strInitial.append(kRecord.bytes, uiPreGame, uiBody);
					else if(!Inflate((const unsigned char*)kRecord.bytes.data() + uiPreGame, uiPacked, uiBody, s_strInitial))
						s_strInitial.clear();
					s_uiInitialPreGame = s_strInitial.empty() ? 0 : uiPreGame;
				}
				if(s_strInitial.empty())
					Log("replay: initial state record unreadable");
			}
			break;
		case HJR_COMMAND:
			if(kRecord.ints.size() >= 4)
				s_commands.push_back(i);
			break;
		case HJR_LOAD:
			if(!kRecord.ints.empty())
			{
				s_commands.push_back(i);
				std::vector<int> source;
				for(size_t j = i; j-- > 0;)
				{
					if(s_replay[j].ucType == HJR_SAVE && s_replay[j].ints.size() >= 2)
					{
						source.push_back(s_replay[j].ints[0]);
						source.push_back(s_replay[j].ints[1]);
						source.push_back(s_replay[j].ints.size() >= 5 ? s_replay[j].ints[4] : -1);
						break;
					}
				}
				s_reloadSources.push_back(source);
			}
			break;
		case HJR_QUERY:
			if(kRecord.ints.size() >= 5 && kRecord.ints[1] >= 0 && kRecord.ints[1] < HumanizedJournal::NUM_HJQ)
			{
				QueryChange kChange;
				kChange.uiUpdate = (unsigned int)kRecord.ints[0];
				kChange.iOrdinal = kRecord.ints[3];
				kChange.iValue = kRecord.ints[4];
				s_queries[kRecord.ints[1]][KeyIndex(kRecord.ints[2])].push_back(kChange);
			}
			break;
		case HJR_TURN:
			s_turns.push_back(i);
			break;
		case HJR_SAVE:
			if(!kRecord.ints.empty())
				s_uiEndUpdate = (unsigned int)kRecord.ints[0];
			break;
		case HJR_RNG:
			if(kRecord.ints.size() >= 3)
				s_rngByUpdate[(unsigned int)kRecord.ints[0]] = std::make_pair(kRecord.ints[1], kRecord.ints[2]);
			break;
		}
	}
	s_bReplay = true;
	return (unsigned int)s_replay.size();
}

extern "C" unsigned int HumanizedJournalPreGame(unsigned char* pOut, unsigned int uiCapacity)
{
	if(pOut && uiCapacity >= s_strPreGame.size() && !s_strPreGame.empty())
		memcpy(pOut, s_strPreGame.data(), s_strPreGame.size());
	return (unsigned int)s_strPreGame.size();
}

extern "C" unsigned int HumanizedJournalInitial(unsigned char* pOut, unsigned int uiCapacity, unsigned int* puiPreGame)
{
	if(puiPreGame)
		*puiPreGame = s_uiInitialPreGame;
	if(pOut && uiCapacity >= s_strInitial.size() && !s_strInitial.empty())
		memcpy(pOut, s_strInitial.data(), s_strInitial.size());
	return (unsigned int)s_strInitial.size();
}

extern "C" int HumanizedJournalReplayState(int* piInfo)
{
	int iState = s_iState;
	if(iState == HJS_RUNNING && s_uiNextCommand >= s_commands.size() && s_uiUpdate >= s_uiEndUpdate && s_iUpdateDepth == 0)
		iState = HJS_FINISHED;
	if(piInfo)
	{
		piInfo[0] = (int)s_uiUpdate;
		piInfo[1] = (int)s_uiEndUpdate;
		piInfo[2] = s_iFirstDivergence;
		piInfo[3] = s_iInjected;
		piInfo[4] = (int)(s_commands.size() - s_uiNextCommand);
		piInfo[5] = s_iDropped;
		piInfo[6] = s_iMissedQueries;
		piInfo[7] = s_iLateCommands;
		piInfo[8] = s_aiReload[0];
		piInfo[9] = s_aiReload[1];
		piInfo[10] = s_aiReload[2];
	}
	return iState;
}

extern "C" void HumanizedJournalReplayResume()
{
	if(s_iReloadAutoMoves >= 0)
		HumanizedJournal::ProcessPlayerAutoMoves() = s_iReloadAutoMoves != 0;
	for(int q = 0; q < HumanizedJournal::NUM_HJQ; q++)
	{
		for(int k = 0; k < NUM_KEYS; k++)
			s_aiValue[q][k] = 0;
	}
	s_iState = HJS_RUNNING;
}

extern "C" unsigned int HumanizedJournalExport(unsigned char* pOut, unsigned int uiCapacity)
{
	if(pOut && uiCapacity >= s_data.size() && !s_data.empty())
		memcpy(pOut, &s_data[0], s_data.size());
	return (unsigned int)s_data.size();
}

extern "C" int HumanizedJournalSnapshotWanted(int* piUpdate, int* piCall)
{
	if(!s_bReplay || s_iAutoSaveCall < 0)
		return 0;
	for(size_t i = s_uiNextReload; i < s_reloadSources.size(); i++)
	{
		const std::vector<int>& source = s_reloadSources[i];
		if(source.size() >= 3 && source[0] == (int)s_uiUpdate && source[1] == 1 && source[2] == s_iAutoSaveCall)
		{
			if(piUpdate)
				*piUpdate = (int)s_uiUpdate;
			if(piCall)
				*piCall = s_iAutoSaveCall;
			return 1;
		}
	}
	return 0;
}
