#pragma once

struct HostSaveLoadOptions
{
	bool bHumansToAI;
	bool bForceSinglePlayer;
	int iSeat;
	int iGameType;
	std::string strResaveRaw;
};

bool HostSaveFileInit(const std::string& strGameDir);
bool HostSaveFileWrite(const std::string& strPath, ICvGameContext1* pContext, ICvGame1* pGame, ICvPreGame1* pPreGame);
bool HostSaveFileWriteBody(const std::string& strPath, ICvGameContext1* pContext, ICvPreGame1* pPreGame, const std::vector<unsigned char>& body);
bool HostSaveFileLoad(const std::string& strPath, ICvGameContext1* pContext, ICvGame1* pGame, ICvPreGame1* pPreGame, const HostSaveLoadOptions& kOptions);
bool HostSaveFileIsLoaded();
bool HostReadPreGame(ICvPreGame1* pPreGame, const unsigned char* pData, unsigned int uiSize);
bool HostAllTurnsDone(ICvGame1* pGame);
