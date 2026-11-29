#pragma once

struct HostSaveLoadOptions
{
	bool bHumansToAI;
	bool bForceSinglePlayer;
	std::string strResaveRaw;
};

bool HostSaveFileInit(const std::string& strGameDir);
bool HostSaveFileWrite(const std::string& strPath, ICvGameContext1* pContext, ICvGame1* pGame, ICvPreGame1* pPreGame);
bool HostSaveFileLoad(const std::string& strPath, ICvGameContext1* pContext, ICvGame1* pGame, ICvPreGame1* pPreGame, const HostSaveLoadOptions& kOptions);
bool HostSaveFileIsLoaded();
bool HostAllTurnsDone(ICvGame1* pGame);
