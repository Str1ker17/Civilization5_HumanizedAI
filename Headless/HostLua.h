#pragma once

void HostLuaInit(const std::string& strGameDir, Database::Connection* pDb, ICvGameContext1* pContext, const std::string& strLogPath);
ICvEngineScriptSystem1* HostLuaGetScriptSystem();
bool HostLuaRun(const char* szCode);
void HostTurnComplete();
