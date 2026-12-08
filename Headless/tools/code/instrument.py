#!/usr/bin/env python3
import glob
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import genif

SRC = sys.argv[1]
INC = os.path.join(SRC, 'CvGameCoreDLLUtil', 'include')

SKIP = {'QueryInterface', 'Destroy', 'IncrementReference', 'DecrementReference', 'GetReferenceCount',
        'Allocate', 'Free', 'GetSingleton', 'InitializeSingleton', 'DestroySingleton', 'GetHeap', 'Debug_GetHeap',
        'GetInstance'}

DECL = 'void HTraceF(const char* name, const char* fmt, ...);\n'

DEF_RE = re.compile(r'^([A-Za-z_][^\n;{}#/()]*?)\b(CvDll\w+)::(~?\w+)\(([^)]*)\)\s*(const)?\s*\n\{', re.M)


def instrument_file(path):
    text = open(path, encoding='latin-1').read()
    if 'HTraceF' in text:
        return 0
    n = [0]

    def repl(m):
        cls, name, params = m.group(2), m.group(3), m.group(4).strip()
        if name in SKIP or name.startswith('~') or name == cls or 'operator' in m.group(0):
            return m.group(0)
        plist = []
        if params and params != 'void':
            plist = [genif.parse_param(p, i) for i, p in enumerate(genif.split_params(params))]
        fmts, args = [], []
        for t, nm in plist:
            f, a = genif.fmt_arg(t, nm)
            fmts.append(f)
            if a:
                args.append(a)
        n[0] += 1
        call = '\tHTraceF("D:%s::%s", "(%s)"%s);\n' % (cls, name, ','.join(fmts), ''.join(', ' + a for a in args))
        return m.group(0) + '\n' + call
    text = DEF_RE.sub(repl, text)
    text = re.sub(r'(#include\s+"CvGameCoreDLLPCH.h"\s*\n)', lambda m: m.group(1) + DECL, text, count=1)
    open(path, 'w', encoding='latin-1').write(text)
    return n[0]


SCRIPT_SPECIAL = {}

ENGINE_SPECIAL = {
    'GetScriptSystem': 'ICvEngineScriptSystem1* GetScriptSystem() { ICvEngineScriptSystem1* r = m_p->GetScriptSystem(); HTraceF("E:Util::GetScriptSystem", "() -> %d", r ? 1 : 0); return HTraceWrapScript(r); }',
}

TRACE_CORE = r'''
extern "C" HRESULT __stdcall SHGetFolderPathA(HWND hwnd, int csidl, HANDLE hToken, DWORD dwFlags, LPSTR pszPath);
#include <map>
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
			fprintf(s_htFile, "%u t%u %s\n", timeGetTime() - s_htStart, GetCurrentThreadId(), line.c_str());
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
	fprintf(s_htFile, "%u t%u %s\n", timeGetTime() - s_htStart, GetCurrentThreadId(), text);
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
'''


def main():
    total = 0
    for f in sorted(glob.glob(os.path.join(SRC, 'CvDll*.cpp'))):
        total += instrument_file(f)
    eng = genif.gen_proxy(os.path.join(INC, 'ICvDLLUtility.h'),
                          ['ICvEngineUtility1', 'ICvEngineUtility2', 'ICvEngineUtility3', 'ICvEngineUtility4'],
                          'HTraceEngineUtility', 'E:Util', ENGINE_SPECIAL)
    ui = genif.gen_proxy(os.path.join(INC, 'ICvDLLUserInterface.h'), ['ICvUserInterface1', 'ICvUserInterface2'],
                         'HTraceUserInterface', 'E:UI', {})
    scr = genif.gen_proxy(os.path.join(INC, 'ICvDLLScriptSystem.h'), ['ICvEngineScriptSystem1'],
                          'HTraceScriptSystem', 'E:Lua', {'QueryInterface': ''})
    scr = scr.replace('\tvoid DLLCALL Destroy() { HTraceF("E:Lua::Destroy", "()"); delete m_p; m_p = NULL; }', '')
    out = [TRACE_CORE, scr,
           'static HTraceScriptSystem* s_htScript = NULL;',
           'ICvEngineScriptSystem1* HTraceWrapScript(ICvEngineScriptSystem1* p) { if(!p) return NULL; if(!s_htScript || s_htScript->m_p != p) s_htScript = new HTraceScriptSystem(p); return s_htScript; }',
           eng, ui, '']
    open(os.path.join(SRC, 'HTraceGen.hxx'), 'w').write('\n'.join(out))
    print('instrumented', total, 'adapter methods')


main()
