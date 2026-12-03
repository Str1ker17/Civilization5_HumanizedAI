#include "HostPCH.h"
#include "HostLua.h"
#include "HostNet.h"

void HLog(const char* szFormat, ...);

static lua_State* s_L = NULL;
static std::string s_strGame;
static Database::Connection* s_pDb = NULL;
static ICvGameContext1* s_pContext = NULL;
static FILE* s_pLuaLog = NULL;
static bool s_bRegistered = false;
static std::map<std::string, std::string> s_files;
static std::map<std::string, int> s_filePriority;
static std::map<lua_State*, int> s_threads;

static std::string Lower(const std::string& s)
{
	std::string r = s;
	for(size_t i = 0; i < r.size(); i++)
		r[i] = (char)tolower((unsigned char)r[i]);
	return r;
}

static void IndexDir(const std::string& strDir, int iPriority)
{
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((strDir + "\\*").c_str(), &fd);
	if(h == INVALID_HANDLE_VALUE)
		return;
	do
	{
		std::string name = fd.cFileName;
		if(name == "." || name == "..")
			continue;
		std::string path = strDir + "\\" + name;
		if(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			IndexDir(path, iPriority);
			continue;
		}
		std::string key = Lower(name);
		if(key.size() < 4 || key.compare(key.size() - 4, 4, ".lua") != 0)
			continue;
		std::map<std::string, int>::iterator it = s_filePriority.find(key);
		if(it == s_filePriority.end() || it->second < iPriority)
		{
			s_filePriority[key] = iPriority;
			s_files[key] = path;
		}
	}
	while(FindNextFileA(h, &fd));
	FindClose(h);
}

static void IndexGameFiles()
{
	std::string assets = s_strGame + "\\Assets";
	IndexDir(assets + "\\Gameplay", 1);
	IndexDir(assets + "\\Maps", 1);
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((assets + "\\DLC\\*").c_str(), &fd);
	if(h != INVALID_HANDLE_VALUE)
	{
		do
		{
			std::string name = fd.cFileName;
			if(name == "." || name == ".." || !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
				continue;
			if(_stricmp(name.c_str(), "Expansion") == 0)
				continue;
			int iPriority = (_stricmp(name.c_str(), "Expansion2") == 0) ? 3 : 2;
			IndexDir(assets + "\\DLC\\" + name + "\\Gameplay", iPriority);
			IndexDir(assets + "\\DLC\\" + name + "\\Maps", iPriority);
		}
		while(FindNextFileA(h, &fd));
		FindClose(h);
	}
	HLog("lua index %d files\n", (int)s_files.size());
}

static int Traceback(lua_State* L)
{
	lua_getfield(L, LUA_GLOBALSINDEX, "debug");
	if(!lua_istable(L, -1))
	{
		lua_pop(L, 1);
		return 1;
	}
	lua_getfield(L, -1, "traceback");
	lua_pushvalue(L, 1);
	lua_pushinteger(L, 2);
	lua_call(L, 2, 1);
	return 1;
}

static bool PCall(lua_State* L, int nArgs, int nRet)
{
	int base = lua_gettop(L) - nArgs;
	lua_pushcfunction(L, Traceback);
	lua_insert(L, base);
	int r = lua_pcall(L, nArgs, nRet, base);
	lua_remove(L, base);
	if(r != 0)
	{
		const char* msg = lua_tostring(L, -1);
		HLog("lua error: %s\n", msg ? msg : "?");
		if(s_pLuaLog)
		{
			fprintf(s_pLuaLog, "error: %s\n", msg ? msg : "?");
			fflush(s_pLuaLog);
		}
		lua_pop(L, 1);
		return false;
	}
	return true;
}

static bool LoadChunk(lua_State* L, const std::string& path, const std::string& chunkName)
{
	FILE* f = fopen(path.c_str(), "rb");
	if(!f)
		return false;
	std::string data;
	char buf[65536];
	size_t n;
	while((n = fread(buf, 1, sizeof(buf), f)) > 0)
		data.append(buf, n);
	fclose(f);
	size_t skip = 0;
	if(data.size() >= 3 && (unsigned char)data[0] == 0xEF && (unsigned char)data[1] == 0xBB && (unsigned char)data[2] == 0xBF)
		skip = 3;
	if(luaL_loadbuffer(L, data.c_str() + skip, data.size() - skip, ("@" + chunkName).c_str()) != 0)
	{
		const char* msg = lua_tostring(L, -1);
		HLog("lua load error: %s\n", msg ? msg : "?");
		lua_pop(L, 1);
		return false;
	}
	return true;
}

static std::string FindFile(const char* szName)
{
	std::string name = szName;
	std::string direct = s_strGame + "\\" + name;
	if(GetFileAttributesA(direct.c_str()) != INVALID_FILE_ATTRIBUTES)
		return direct;
	size_t slash = name.find_last_of("\\/");
	std::string base = Lower(slash == std::string::npos ? name : name.substr(slash + 1));
	if(base.size() < 4 || base.compare(base.size() - 4, 4, ".lua") != 0)
		base += ".lua";
	std::map<std::string, std::string>::const_iterator it = s_files.find(base);
	if(it != s_files.end())
		return it->second;
	return std::string();
}

static int l_print(lua_State* L)
{
	int n = lua_gettop(L);
	std::string line;
	lua_getglobal(L, "tostring");
	for(int i = 1; i <= n; i++)
	{
		lua_pushvalue(L, -1);
		lua_pushvalue(L, i);
		lua_call(L, 1, 1);
		const char* s = lua_tostring(L, -1);
		if(i > 1)
			line += "\t";
		line += s ? s : "";
		lua_pop(L, 1);
	}
	lua_pop(L, 1);
	if(s_pLuaLog)
	{
		fprintf(s_pLuaLog, "%s\n", line.c_str());
		fflush(s_pLuaLog);
	}
	return 0;
}

static int l_include(lua_State* L)
{
	const char* szName = luaL_checkstring(L, 1);
	std::string path = FindFile(szName);
	if(path.empty())
	{
		HLog("include %s: not found\n", szName);
		lua_pushboolean(L, 0);
		return 1;
	}
	if(s_pLuaLog)
	{
		fprintf(s_pLuaLog, "include %s -> %s\n", szName, path.c_str());
		fflush(s_pLuaLog);
	}
	if(!LoadChunk(L, path, path.substr(s_strGame.size() + 1)))
		return luaL_error(L, "include %s failed", szName);
	lua_call(L, 0, 0);
	lua_pushboolean(L, 1);
	return 1;
}

static int l_IsNilOrWhitespace(lua_State* L)
{
	if(lua_isnoneornil(L, 1))
	{
		lua_pushboolean(L, 1);
		return 1;
	}
	size_t len = 0;
	const char* s = lua_tolstring(L, 1, &len);
	bool bBlank = true;
	for(size_t i = 0; s && i < len; i++)
	{
		if(!isspace((unsigned char)s[i]))
		{
			bBlank = false;
			break;
		}
	}
	lua_pushboolean(L, bBlank ? 1 : 0);
	return 1;
}

static int l_Lookup(lua_State* L)
{
	const char* szKey = luaL_checkstring(L, 1);
	Localization::String str = Localization::Lookup(szKey);
	const char* szText = str.toUTF8();
	lua_pushstring(L, szText ? szText : szKey);
	return 1;
}

static int l_ToUpper(lua_State* L)
{
	std::string s = luaL_checkstring(L, 1);
	for(size_t i = 0; i < s.size(); i++)
		s[i] = (char)toupper((unsigned char)s[i]);
	lua_pushstring(L, s.c_str());
	return 1;
}

static int l_ToLower(lua_State* L)
{
	lua_pushstring(L, Lower(luaL_checkstring(L, 1)).c_str());
	return 1;
}

static int l_GetFileName(lua_State* L)
{
	std::string s = luaL_checkstring(L, 1);
	size_t slash = s.find_last_of("\\/");
	lua_pushstring(L, (slash == std::string::npos ? s : s.substr(slash + 1)).c_str());
	return 1;
}

static int l_GetFileNameWithoutExtension(lua_State* L)
{
	std::string s = luaL_checkstring(L, 1);
	size_t slash = s.find_last_of("\\/");
	if(slash != std::string::npos)
		s = s.substr(slash + 1);
	size_t dot = s.find_last_of('.');
	if(dot != std::string::npos)
		s = s.substr(0, dot);
	lua_pushstring(L, s.c_str());
	return 1;
}

static int l_table_fill(lua_State* L)
{
	int iValue = 1;
	int n = 0;
	if(lua_gettop(L) >= 3 && lua_istable(L, 1))
	{
		iValue = 2;
		n = (int)luaL_checkinteger(L, 3);
		lua_pushvalue(L, 1);
	}
	else
	{
		n = (int)luaL_checkinteger(L, 2);
		lua_createtable(L, n > 0 ? n : 0, 0);
	}
	for(int i = 1; i <= n; i++)
	{
		lua_pushvalue(L, iValue);
		lua_rawseti(L, -2, i);
	}
	return 1;
}

static int l_math_clamp(lua_State* L)
{
	lua_Number v = luaL_checknumber(L, 1);
	lua_Number lo = luaL_checknumber(L, 2);
	lua_Number hi = luaL_checknumber(L, 3);
	if(v < lo)
		v = lo;
	if(v > hi)
		v = hi;
	lua_pushnumber(L, v);
	return 1;
}

static int l_DBQueryStep(lua_State* L)
{
	Database::Results* pResults = (Database::Results*)lua_touserdata(L, lua_upvalueindex(1));
	if(!pResults || !pResults->Step())
		return 0;
	Database::Scripting::Lua::PushDatabaseRow(L, pResults);
	return 1;
}

static int l_DBQuery(lua_State* L)
{
	const char* szSQL = luaL_checkstring(L, 1);
	const int nArgs = lua_gettop(L);
	Database::Results* pResults = Database::Scripting::Lua::PushDatabaseQuery(L, s_pDb, szSQL);
	if(!pResults)
		return luaL_error(L, "DB.Query failed: %s", szSQL);
	for(int i = 2; i <= nArgs; i++)
	{
		switch(lua_type(L, i))
		{
		case LUA_TNUMBER:
		{
			lua_Number d = lua_tonumber(L, i);
			if(d == (lua_Number)(int)d)
				pResults->Bind(i - 1, (int)d);
			else
				pResults->Bind(i - 1, (double)d);
			break;
		}
		case LUA_TBOOLEAN:
			pResults->Bind(i - 1, lua_toboolean(L, i) ? 1 : 0);
			break;
		case LUA_TSTRING:
			pResults->Bind(i - 1, lua_tostring(L, i));
			break;
		default:
			pResults->BindNULL(i - 1);
			break;
		}
	}
	lua_pushlightuserdata(L, pResults);
	lua_pushvalue(L, -2);
	lua_pushcclosure(L, l_DBQueryStep, 2);
	return 1;
}

static void AddLibFunction(lua_State* L, const char* szLib, const char* szName, lua_CFunction f)
{
	lua_getglobal(L, szLib);
	lua_pushcfunction(L, f);
	lua_setfield(L, -2, szName);
	lua_pop(L, 1);
}

static void RegisterTable(lua_State* L, const char* szName, const luaL_Reg* pFuncs)
{
	lua_newtable(L);
	for(; pFuncs->name; pFuncs++)
	{
		lua_pushcfunction(L, pFuncs->func);
		lua_setfield(L, -2, pFuncs->name);
	}
	lua_setglobal(L, szName);
}

static void PushGameDefines(lua_State* L)
{
	lua_newtable(L);
	Database::Results kResults;
	if(s_pDb->Execute(kResults, "SELECT Name, Value FROM Defines"))
	{
		while(kResults.Step())
		{
			const char* szName = kResults.GetText(0);
			switch(kResults.ColumnType(1))
			{
			case Database::COLTYPE_INT:
				lua_pushinteger(L, kResults.GetInt(1));
				break;
			case Database::COLTYPE_FLOAT:
				lua_pushnumber(L, kResults.GetDouble(1));
				break;
			case Database::COLTYPE_TEXT:
				lua_pushstring(L, kResults.GetText(1));
				break;
			default:
				lua_pushnil(L);
				break;
			}
			lua_setfield(L, -2, szName);
		}
	}
	lua_setglobal(L, "GameDefines");
}

static void EnsureRegistered()
{
	if(s_bRegistered)
		return;
	s_bRegistered = true;
	Database::Scripting::Lua::PushDatabase(s_L, *s_pDb);
	lua_setglobal(s_L, "GameInfo");
	PushGameDefines(s_L);
	ICvScriptSystemUtility1* pUtil = s_pContext->GetScriptSystemUtility();
	if(pUtil)
		pUtil->RegisterScriptLibraries(s_L);
}

class HostArgs : public ICvEngineScriptSystemArgs1
{
public:
	struct Arg
	{
		ArgType eType;
		bool b;
		int i;
		float f;
		std::string s;
	};
	std::vector<Arg> m_args;

	unsigned int Add(ArgType eType)
	{
		Arg a;
		a.eType = eType;
		a.b = false;
		a.i = 0;
		a.f = 0.0f;
		m_args.push_back(a);
		return (unsigned int)m_args.size() - 1;
	}
	unsigned int Push(bool bValue) { unsigned int i = Add(ARGTYPE_BOOL); m_args[i].b = bValue; return i; }
	unsigned int Push(const char* szValue, size_t lenValue) { unsigned int i = Add(ARGTYPE_STRING); m_args[i].s.assign(szValue, lenValue); return i; }
	unsigned int Push(int iValue) { unsigned int i = Add(ARGTYPE_INT); m_args[i].i = iValue; return i; }
	unsigned int Push(float fValue) { unsigned int i = Add(ARGTYPE_FLOAT); m_args[i].f = fValue; return i; }
	unsigned int PushNULL() { return Add(ARGTYPE_NULL); }
	unsigned int Count() { return (unsigned int)m_args.size(); }
	ArgType GetType(unsigned int i) { return i < m_args.size() ? m_args[i].eType : ARGTYPE_NONE; }
	bool GetBool(unsigned int i, bool& v) { if(i >= m_args.size()) return false; v = m_args[i].b; return true; }
	bool GetFloat(unsigned int i, float& v) { if(i >= m_args.size()) return false; v = m_args[i].f; return true; }
	bool GetInt(unsigned int i, int& v) { if(i >= m_args.size()) return false; v = m_args[i].i; return true; }
	bool GetString(unsigned int i, char*& v) { if(i >= m_args.size()) return false; v = const_cast<char*>(m_args[i].s.c_str()); return true; }
};

class HostScript : public ICvEngineScriptSystem1
{
public:
	lua_State* CreateLuaThread(const char* szName)
	{
		EnsureRegistered();
		lua_State* T = lua_newthread(s_L);
		s_threads[T] = luaL_ref(s_L, LUA_REGISTRYINDEX);
		HLog("lua thread %s\n", szName ? szName : "");
		return T;
	}
	void FreeLuaThread(lua_State* T)
	{
		std::map<lua_State*, int>::iterator it = s_threads.find(T);
		if(it != s_threads.end())
		{
			luaL_unref(s_L, LUA_REGISTRYINDEX, it->second);
			s_threads.erase(it);
		}
	}
	bool LoadFile(lua_State* L, const char* szFilename)
	{
		std::string path = FindFile(szFilename);
		HLog("lua load %s -> %s\n", szFilename, path.c_str());
		if(path.empty() || !LoadChunk(L, path, szFilename))
			return false;
		return PCall(L, 0, 0);
	}
	ICvEngineScriptSystemArgs1* CreateArgs() { return new HostArgs(); }
	ICvEngineScriptSystemArgs1* CreateArgs(uint) { return new HostArgs(); }
	void DestroyArgs(ICvEngineScriptSystemArgs1* pArgs) { delete pArgs; }
	bool CallCFunction(lua_State* L, lua_CFunction func, void* args)
	{
		int r = lua_cpcall(L, func, args);
		if(r != 0)
		{
			const char* msg = lua_tostring(L, -1);
			HLog("lua cpcall error: %s\n", msg ? msg : "?");
			lua_pop(L, 1);
			return false;
		}
		return true;
	}
	bool CallFunction(lua_State* L, unsigned int nArgs, unsigned int nRet) { return PCall(L, (int)nArgs, (int)nRet); }
	bool CallHook(const char*, ICvEngineScriptSystemArgs1*, bool&) { return false; }
	bool CallAccumulator(const char*, ICvEngineScriptSystemArgs1*, int&) { return false; }
	bool CallAccumulator(const char*, ICvEngineScriptSystemArgs1*, float&) { return false; }
	bool CallTestAll(const char*, ICvEngineScriptSystemArgs1*, bool&) { return false; }
	bool CallTestAny(const char*, ICvEngineScriptSystemArgs1*, bool&) { return false; }
};

static HostScript s_script;

static int l_HostNetSend(lua_State* L)
{
	int a[9];
	for(int i = 0; i < 9; i++)
		a[i] = (int)luaL_optinteger(L, 2 + i, 0);
	HostNetQueue((HostNetType)luaL_checkint(L, 1), a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], luaL_optstring(L, 11, NULL));
	return 0;
}

static int l_HostNetEndTurn(lua_State*)
{
	HostTurnComplete();
	return 0;
}

ICvEngineScriptSystem1* HostLuaGetScriptSystem()
{
	return &s_script;
}

void HostLuaInit(const std::string& strGameDir, Database::Connection* pDb, ICvGameContext1* pContext, const std::string& strLogPath)
{
	s_strGame = strGameDir;
	s_pDb = pDb;
	s_pContext = pContext;
	s_pLuaLog = fopen(strLogPath.c_str(), "w");
	IndexGameFiles();
	s_L = luaL_newstate();
	luaL_openlibs(s_L);
	AddLibFunction(s_L, "table", "fill", l_table_fill);
	AddLibFunction(s_L, "math", "clamp", l_math_clamp);
	lua_pushcfunction(s_L, l_print);
	lua_setglobal(s_L, "print");
	lua_pushcfunction(s_L, l_include);
	lua_setglobal(s_L, "include");
	static const luaL_Reg localeFuncs[] =
	{
		{"IsNilOrWhitespace", l_IsNilOrWhitespace},
		{"ConvertTextKey", l_Lookup},
		{"Lookup", l_Lookup},
		{"ToUpper", l_ToUpper},
		{"ToLower", l_ToLower},
		{NULL, NULL}
	};
	RegisterTable(s_L, "Locale", localeFuncs);
	static const luaL_Reg pathFuncs[] =
	{
		{"GetFileName", l_GetFileName},
		{"GetFileNameWithoutExtension", l_GetFileNameWithoutExtension},
		{NULL, NULL}
	};
	RegisterTable(s_L, "Path", pathFuncs);
	lua_newtable(s_L);
	lua_setglobal(s_L, "MapModData");
	static const luaL_Reg dbFuncs[] =
	{
		{"Query", l_DBQuery},
		{NULL, NULL}
	};
	RegisterTable(s_L, "DB", dbFuncs);
	static const luaL_Reg netFuncs[] =
	{
		{"Send", l_HostNetSend},
		{"EndTurn", l_HostNetEndTurn},
		{NULL, NULL}
	};
	RegisterTable(s_L, "HostNet", netFuncs);
	lua_newtable(s_L);
	for(int i = 0; i < NUM_NET_TYPES; i++)
	{
		lua_pushinteger(s_L, i);
		lua_setfield(s_L, -2, HostNetName(i));
	}
	lua_setglobal(s_L, "HostNetType");
}

bool HostLuaRun(const char* szCode)
{
	EnsureRegistered();
	if(luaL_loadstring(s_L, szCode) != 0)
	{
		HLog("lua compile error: %s\n", lua_tostring(s_L, -1));
		lua_pop(s_L, 1);
		return false;
	}
	return PCall(s_L, 0, 0);
}
