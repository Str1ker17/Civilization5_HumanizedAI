#pragma once

void HStub(const char* szName);

class HostEngineStub : public ICvEngineUtility4
{
public:
	CvDLLInterfaceIFaceBase* getInterfaceIFace() { HStub("Engine::getInterfaceIFace"); return NULL; }
	ICvEngineScriptSystem1* GetScriptSystem() { HStub("Engine::GetScriptSystem"); return NULL; }
	void reset() { HStub("Engine::reset"); }
	void DoMapSetup(int iWorldNumPlots) { HStub("Engine::DoMapSetup"); }
	void DoTurn() { HStub("Engine::DoTurn"); }
	bool IsHost() const { HStub("Engine::IsHost"); return false; }
	bool IsPlayerConnected(PlayerTypes playerId) { HStub("Engine::IsPlayerConnected"); return false; }
	Database::Connection* GetModsDatabase() { HStub("Engine::GetModsDatabase"); return NULL; }
	bool IsModActivated(const char* szModID) { HStub("Engine::IsModActivated"); return false; }
	bool IsModActivated(const char* szModID, int iVersion) { HStub("Engine::IsModActivated"); return false; }
	bool IsDLCValid(const GUID& kID) const { HStub("Engine::IsDLCValid"); return false; }
	int getAssignedNetworkID(int iPlayerID) { HStub("Engine::getAssignedNetworkID"); return 0; }
	bool IsPitbossHost() const { HStub("Engine::IsPitbossHost"); return false; }
	CvString GetPitbossSmtpHost() const { HStub("Engine::GetPitbossSmtpHost"); return CvString(); }
	CvString GetPitbossSmtpLogin() const { HStub("Engine::GetPitbossSmtpLogin"); return CvString(); }
	CvString GetPitbossSmtpPassword() const { HStub("Engine::GetPitbossSmtpPassword"); return CvString(); }
	CvString GetPitbossEmail() const { HStub("Engine::GetPitbossEmail"); return CvString(); }
	void netMessageDebugLog(const std::string & logMessage) const { HStub("Engine::netMessageDebugLog"); }
	void sendPlayerInfo(PlayerTypes eActivePlayer) { HStub("Engine::sendPlayerInfo"); }
	void sendGameInfo(const CvString& szGameName, const CvString& szAdminPassword) { HStub("Engine::sendGameInfo"); }
	void sendPlayerOption(PlayerOptionTypes eOption, bool bValue) { HStub("Engine::sendPlayerOption"); }
	void sendExtendedGame() { HStub("Engine::sendExtendedGame"); }
	void SendFoundPantheon(PlayerTypes ePlayer, BeliefTypes eBelief) { HStub("Engine::SendFoundPantheon"); }
	void SendFoundReligion(PlayerTypes ePlayer, ReligionTypes eReligion, const char* szCustomName, BeliefTypes eBelief1, BeliefTypes eBelief2, BeliefTypes eBelief3, BeliefTypes eBelief4, int iCityX, int iCityY) { HStub("Engine::SendFoundReligion"); }
	void SendEnhanceReligion(PlayerTypes ePlayer, ReligionTypes eReligion, const char* szCustomName, BeliefTypes eBelief1, BeliefTypes eBelief2, int iCityX, int iCityY) { HStub("Engine::SendEnhanceReligion"); }
	void SendMoveSpy(PlayerTypes ePlayer, int iSpyIndex, int iTargetPlayer, int iTargetCity, bool bAsDiplomat) { HStub("Engine::SendMoveSpy"); }
	void SendStageCoup(PlayerTypes eSpyPlayer, int iSpyIndex) { HStub("Engine::SendStageCoup"); }
	void SendFaithPurchase(PlayerTypes ePlayer, FaithPurchaseTypes eFaithPurchaseType, int iFaithPurchaseIndex) { HStub("Engine::SendFaithPurchase"); }
	void sendAutoMoves() { HStub("Engine::sendAutoMoves"); }
	void sendTurnComplete() { HStub("Engine::sendTurnComplete"); }
	bool HasSentTurnComplete() { HStub("Engine::HasSentTurnComplete"); return false; }
	bool HasReceivedTurnComplete(PlayerTypes ePlayer) { HStub("Engine::HasReceivedTurnComplete"); return false; }
	bool HasSentTurnAllComplete() { HStub("Engine::HasSentTurnAllComplete"); return false; }
	bool HasReceivedTurnAllComplete(PlayerTypes ePlayer) { HStub("Engine::HasReceivedTurnAllComplete"); return false; }
	bool HasReceivedTurnAllCompleteFromAllPlayers() { HStub("Engine::HasReceivedTurnAllCompleteFromAllPlayers"); return false; }
	bool sendTurnUnready() { HStub("Engine::sendTurnUnready"); return false; }
	void sendPushMission(int iUnitID, MissionTypes eMission, int iData1, int iData2, int iFlags, bool bShift) { HStub("Engine::sendPushMission"); }
	void sendAutoMission(int iUnitID) { HStub("Engine::sendAutoMission"); }
	void sendDoCommand(int iUnitID, CommandTypes eCommand, int iData1, int iData2, bool bAlt) { HStub("Engine::sendDoCommand"); }
	void sendPushOrder(int iCityID, OrderTypes eOrder, int iData, bool bAlt, bool bShift, bool bCtrl) { HStub("Engine::sendPushOrder"); }
	void sendPopOrder(int iCity, int iNum) { HStub("Engine::sendPopOrder"); }
	void sendSwapOrder(int iCity, int iNum0) { HStub("Engine::sendSwapOrder"); }
	void sendPurchase(int iCity, UnitTypes eUnitType, BuildingTypes eBuildingType, ProjectTypes eProjectType) { HStub("Engine::sendPurchase"); }
	void sendDoTask(int iCity, TaskTypes eTask, int iData1, int iData2, bool bOption, bool bAlt, bool bShift, bool bCtrl) { HStub("Engine::sendDoTask"); }
	void sendResearch(TechTypes eTech, int iDiscover, PlayerTypes ePlayerToStealFrom, bool bShift) { HStub("Engine::sendResearch"); }
	void sendChat(const CvString& szChatString, ChatTargetTypes eTargetType, PlayerTypes toWho) { HStub("Engine::sendChat"); }
	void sendPing(int iX, int iY) { HStub("Engine::sendPing"); }
	void sendPause(int iPauseID) { HStub("Engine::sendPause"); }
	void sendChangeWar(TeamTypes iRivalTeam, bool bWar) { HStub("Engine::sendChangeWar"); }
	void sendIgnoreWarning(TeamTypes iRivalTeam) { HStub("Engine::sendIgnoreWarning"); }
	void SendPledgeMinorProtection(PlayerTypes eMinor, bool bValue) { HStub("Engine::SendPledgeMinorProtection"); }
	void SendMinorNoUnitSpawning(PlayerTypes eMinor, bool bValue) { HStub("Engine::SendMinorNoUnitSpawning"); }
	void SendLiberateMinor(PlayerTypes eMinor, int iCityID) { HStub("Engine::SendLiberateMinor"); }
	void sendUpdatePolicies(bool bNOTPolicyBranch, int iID, bool bValue) { HStub("Engine::sendUpdatePolicies"); }
	void SendDiploVote(PlayerTypes eVotePlayer) { HStub("Engine::SendDiploVote"); }
	void sendLaunch(PlayerTypes ePlayer, VictoryTypes eVictory) { HStub("Engine::sendLaunch"); }
	void sendAdvancedStartAction(AdvancedStartActionTypes eAction, PlayerTypes ePlayer, int iX, int iY, int iData, bool bAdd) { HStub("Engine::sendAdvancedStartAction"); }
	void sendMinorCivQuestNoInterest(PlayerTypes eMinor, bool bPeace) { HStub("Engine::sendMinorCivQuestNoInterest"); }
	void sendMinorCivQuestCompleted(PlayerTypes eMinor, bool bPeace) { HStub("Engine::sendMinorCivQuestCompleted"); }
	void sendMinorCivIntrusion(PlayerTypes eMinor, int iOptionChosen) { HStub("Engine::sendMinorCivIntrusion"); }
	void sendMinorCivEnterTerritory(PlayerTypes eMinor) { HStub("Engine::sendMinorCivEnterTerritory"); }
	void sendBarbarianRansom(int iOptionChosen, int iUnitID) { HStub("Engine::sendBarbarianRansom"); }
	void sendGiftUnit(PlayerTypes eMinor, int iUnitID) { HStub("Engine::sendGiftUnit"); }
	void sendReturnCivilian(bool bReturn, PlayerTypes ePlayer, int iUnitID) { HStub("Engine::sendReturnCivilian"); }
	void SendUpdateCityCitizens(int iCityID) { HStub("Engine::SendUpdateCityCitizens"); }
	void SendSellBuilding(int iCityID, BuildingTypes eBuilding) { HStub("Engine::SendSellBuilding"); }
	void SendRenameCity(int iCityID, CvString szNewName) { HStub("Engine::SendRenameCity"); }
	void SendRenameUnit(int iUnitID, CvString szNewName) { HStub("Engine::SendRenameUnit"); }
	void sendPlayerHurry(HurryTypes eHurry) { HStub("Engine::sendPlayerHurry"); }
	void sendSwapUnits(int iUnitID, MissionTypes eMission, int iData1, int iData2, int iFlags, bool bShift) { HStub("Engine::sendSwapUnits"); }
	void sendCityBuyPlot(int iCityID, int iX, int iY) { HStub("Engine::sendCityBuyPlot"); }
	void sendMinorPledgeProtection(PlayerTypes eMajor, PlayerTypes eMinor, bool bProtect, bool bPledgeNowBroken) { HStub("Engine::sendMinorPledgeProtection"); }
	void sendMinorGiftGold(PlayerTypes eMinor, int iGold) { HStub("Engine::sendMinorGiftGold"); }
	void sendMinorGiftTileImprovement(PlayerTypes eMajor, PlayerTypes eMinor, int iPlotX, int iPlotY) { HStub("Engine::sendMinorGiftTileImprovement"); }
	void sendMinorBullyGold(PlayerTypes eBully, PlayerTypes eMinor, int iGold) { HStub("Engine::sendMinorBullyGold"); }
	void sendMinorBullyUnit(PlayerTypes eBully, PlayerTypes eMinor, UnitTypes eUnitType) { HStub("Engine::sendMinorBullyUnit"); }
	void sendMinorBuyout(PlayerTypes eMajor, PlayerTypes eMinor) { HStub("Engine::sendMinorBuyout"); }
	void sendGreatPersonChoice(PlayerTypes ePlayer, UnitTypes eUnit) { HStub("Engine::sendGreatPersonChoice"); }
	void sendMayaBonusChoice(PlayerTypes ePlayer, UnitTypes eUnit) { HStub("Engine::sendMayaBonusChoice"); }
	void sendFaithGreatPersonChoice(PlayerTypes ePlayer, UnitTypes eUnit) { HStub("Engine::sendFaithGreatPersonChoice"); }
	void sendSetCityAIFocus(int iCityID, CityAIFocusTypes eFocus) { HStub("Engine::sendSetCityAIFocus"); }
	void sendSetCityAvoidGrowth(int iCityID, bool bAvoidGrowth) { HStub("Engine::sendSetCityAvoidGrowth"); }
	void sendUnitSyncCheck(PlayerTypes playerId, int unitId, FMemoryStream & syncArchiveData, const std::vector<std::pair<std::string, std::string> > & a3) const { HStub("Engine::sendUnitSyncCheck"); }
	void sendPlotSyncCheck(PlayerTypes playerId, short plotX, short plotY, FMemoryStream & syncArchiveData, const std::vector<std::pair<std::string, std::string> > & a4) const { HStub("Engine::sendPlotSyncCheck"); }
	void sendCitySyncCheck(PlayerTypes playerId, int cityId, FMemoryStream & syncArchiveData, const std::vector<std::pair<std::string, std::string> > & a3) const { HStub("Engine::sendCitySyncCheck"); }
	void sendRandomNumberGeneratorSyncCheck(PlayerTypes playerId, ICvRandom1* pRandomNumberGenerator) const { HStub("Engine::sendRandomNumberGeneratorSyncCheck"); }
	void sendPlayerSyncCheck(PlayerTypes playerId, FMemoryStream & syncData, const std::vector<std::pair<std::string, std::string> > & a2) const { HStub("Engine::sendPlayerSyncCheck"); }
	void sendFromUIDiploEvent(PlayerTypes eOtherPlayer, FromUIDiploEventTypes eEvent, int iArg1, int iArg2) { HStub("Engine::sendFromUIDiploEvent"); }
	void sendNetDealAccepted(PlayerTypes fromPlayer, PlayerTypes toPlayer, ICvDeal1* pDeal, int iDealValueToMe, int iValueImOffering, int iValueTheyreOffering) const { HStub("Engine::sendNetDealAccepted"); }
	void sendNetDemandAccepted(PlayerTypes fromPlayer, PlayerTypes toPlayer, ICvDeal1* pDeal) const { HStub("Engine::sendNetDemandAccepted"); }
	void sendTurnReminder(PlayerTypes toPlayer) { HStub("Engine::sendTurnReminder"); }
	void sendGoodyChoice(PlayerTypes ePlayerID, int iPlotX, int iPlotY, GoodyTypes eGoody, int iUnitID) { HStub("Engine::sendGoodyChoice"); }
	void sendSetSwappableGreatWork(PlayerTypes ePlayer, int iWorkClass, int iWorkIndex) { HStub("Engine::sendSetSwappableGreatWork"); }
	void sendSwapGreatWorks(PlayerTypes ePlayer1, int iWork1, PlayerTypes ePlayer2, int iWork2) { HStub("Engine::sendSwapGreatWorks"); }
	void sendMoveGreatWorks(PlayerTypes ePlayer, int iCity1, int iBuildingClass1, int iWorkIndex1, int iCity2, int iBuildingClass2, int iWorkIndex2) { HStub("Engine::sendMoveGreatWorks"); }
	void netDisconnect() { HStub("Engine::netDisconnect"); }
	void sendPlayerInitialAIProcessed() const { HStub("Engine::sendPlayerInitialAIProcessed"); }
	void hotJoinComplete() const { HStub("Engine::hotJoinComplete"); }
	bool allAIProcessedThisTurn() const { HStub("Engine::allAIProcessedThisTurn"); return false; }
	int getMillisecsPerTurn() { HStub("Engine::getMillisecsPerTurn"); return 0; }
	float getSecsPerTurn() { HStub("Engine::getSecsPerTurn"); return 0.0f; }
	int getTurnsPerSecond() { HStub("Engine::getTurnsPerSecond"); return 0; }
	int getTurnsPerMinute() { HStub("Engine::getTurnsPerMinute"); return 0; }
	bool CanAdvanceTurn() { HStub("Engine::CanAdvanceTurn"); return false; }
	void openSlot(PlayerTypes eID) { HStub("Engine::openSlot"); }
	void closeSlot(PlayerTypes eID) { HStub("Engine::closeSlot"); }
	CvString getMapScriptName() { HStub("Engine::getMapScriptName"); return CvString(); }
	bool getTransferredMap() { HStub("Engine::getTransferredMap"); return false; }
	bool isWBMapScript() { HStub("Engine::isWBMapScript"); return false; }
	bool isWBMapNoPlayers() { HStub("Engine::isWBMapNoPlayers"); return false; }
	CvString getPlayerName(int iIndex, uint uiForm) { HStub("Engine::getPlayerName"); return CvString(); }
	CvString getPlayerNameKey(int iIndex) { HStub("Engine::getPlayerNameKey"); return CvString(); }
	CvString getPlayerDisplayNickName(int iIndex) { HStub("Engine::getPlayerDisplayNickName"); return CvString(); }
	CvString getCivDescription(int iIndex, uint uiForm) { HStub("Engine::getCivDescription"); return CvString(); }
	CvString getCivDescriptionKey(int iIndex) { HStub("Engine::getCivDescriptionKey"); return CvString(); }
	CvString getCivShortDesc(int iIndex, uint uiForm) { HStub("Engine::getCivShortDesc"); return CvString(); }
	CvString getCivShortDescKey(int iIndex) { HStub("Engine::getCivShortDescKey"); return CvString(); }
	CvString getCivAdjective(int iIndex, uint uiForm) { HStub("Engine::getCivAdjective"); return CvString(); }
	CvString getCivAdjectiveKey(int iIndex) { HStub("Engine::getCivAdjectiveKey"); return CvString(); }
	void stripSpecialCharacters(CvString& szName) { HStub("Engine::stripSpecialCharacters"); }
	void InitGlobals() { HStub("Engine::InitGlobals"); }
	void UninitGlobals() { HStub("Engine::UninitGlobals"); }
	void SetDone(bool bDone) { HStub("Engine::SetDone"); }
	bool GetDone() { HStub("Engine::GetDone"); return false; }
	bool GetAutorun() { HStub("Engine::GetAutorun"); return false; }
	int GetAudioTagIndex(const char* szTag, int iScriptType) { HStub("Engine::GetAudioTagIndex"); return 0; }
	bool altKey() { HStub("Engine::altKey"); return false; }
	bool shiftKey() { HStub("Engine::shiftKey"); return false; }
	bool ctrlKey() { HStub("Engine::ctrlKey"); return false; }
	void EnumerateFiles(EnumeratedFilesList& files, const char* szFolder, const size_t lenFolder, const char* szPattern, const size_t lenPattern, const bool bRecursive) { HStub("Engine::EnumerateFiles"); }
	void ReleaseEnumeratedFilesList(EnumeratedFilesList & files) { HStub("Engine::ReleaseEnumeratedFilesList"); }
	void SaveGame(SaveGameTypes eSaveGame) { HStub("Engine::SaveGame"); }
	void LoadGame() { HStub("Engine::LoadGame"); }
	void AutoSave(bool bInitial, bool bPostTurn) { HStub("Engine::AutoSave"); }
	bool saveReplay() { HStub("Engine::saveReplay"); return false; }
	void QuickSave() { HStub("Engine::QuickSave"); }
	void QuickLoad() { HStub("Engine::QuickLoad"); }
	void sendPbemTurn(PlayerTypes ePlayer) { HStub("Engine::sendPbemTurn"); }
	void getPassword(PlayerTypes ePlayer) { HStub("Engine::getPassword"); }
	void RestartGame() { HStub("Engine::RestartGame"); }
	bool getPlayerOption(PlayerOptionTypes ePlayerOption) { HStub("Engine::getPlayerOption"); return false; }
	const char* GetCacheFolderPath() { HStub("Engine::GetCacheFolderPath"); return NULL; }
	void GameplayEraChanged(PlayerTypes playerID, EraTypes newEra) { HStub("Engine::GameplayEraChanged"); }
	void GameplayBridgeChanged(bool bBridge, unsigned char newBridgeStyle) { HStub("Engine::GameplayBridgeChanged"); }
	void GameplayUnitCreated(ICvUnit1* pThisUnit) { HStub("Engine::GameplayUnitCreated"); }
	void GameplayUnitMoved(ICvUnit1* pThisUnit, const CvPlotIndexVector& kPlots) { HStub("Engine::GameplayUnitMoved"); }
	void GameplayUnitTeleported(ICvUnit1* pThisUnit, ICvPlot1* pThisPlot) { HStub("Engine::GameplayUnitTeleported"); }
	void GameplayUnitDestroyed(ICvUnit1* pThisUnit) { HStub("Engine::GameplayUnitDestroyed"); }
	void GameplayUnitDestroyedInCombat(ICvUnit1* pUnit) { HStub("Engine::GameplayUnitDestroyedInCombat"); }
	void GameplayUnitSetDamage(ICvUnit1* pThisUnit, int iDamage, int iPreviousDamage) { HStub("Engine::GameplayUnitSetDamage"); }
	void GameplayUnitFortify(ICvUnit1* pThisUnit, bool bFortify) { HStub("Engine::GameplayUnitFortify"); }
	void GameplayUnitWork(ICvUnit1* pThisUnit, int iWorkType) { HStub("Engine::GameplayUnitWork"); }
	void GameplayUnitParadrop(ICvUnit1* pThisUnit) { HStub("Engine::GameplayUnitParadrop"); }
	void GameplayUnitActivate(ICvUnit1* pThisUnit) { HStub("Engine::GameplayUnitActivate"); }
	void GameplayUnitEmbark(ICvUnit1* pThisUnit, bool bEmbark) { HStub("Engine::GameplayUnitEmbark"); }
	void GameplayUnitGarrison(ICvUnit1* pThisUnit, bool bGarrison) { HStub("Engine::GameplayUnitGarrison"); }
	void GameplayUnitShouldDimFlag(ICvUnit1* pThisUnit, bool bDim) { HStub("Engine::GameplayUnitShouldDimFlag"); }
	void GameplayUnitMarkThreatening(ICvUnit1* pThisUnit, bool bMark) { HStub("Engine::GameplayUnitMarkThreatening"); }
	void GameplayUnitVisibility(ICvUnit1* pThisUnit, bool bVisible, bool bChangeInvisibility, const float fBlendTime) { HStub("Engine::GameplayUnitVisibility"); }
	uint GameplayUnitCombat(ICvCombatInfo1* pCombatInfo) { HStub("Engine::GameplayUnitCombat"); return 0; }
	void GameplayCityCreated(ICvCity1* pThisCity, EraTypes eCurrentEra) { HStub("Engine::GameplayCityCreated"); }
	void GameplayCityDestroyed(ICvCity1* pThisCity, PlayerTypes eNewOwner) { HStub("Engine::GameplayCityDestroyed"); }
	void GameplayCityCaptured(ICvCity1* pThisCity, PlayerTypes eNewOwner) { HStub("Engine::GameplayCityCaptured"); }
	void GameplayCitySetDamage(ICvCity1* pThisCity, int iDamage, int iPreviousDamage) { HStub("Engine::GameplayCitySetDamage"); }
	void GameplayCityPopulationChanged(ICvCity1* pThisCity, int newPopulation) { HStub("Engine::GameplayCityPopulationChanged"); }
	uint GameplayCityCombat(ICvCombatInfo1* pInfo) { HStub("Engine::GameplayCityCombat"); return 0; }
	void GameplayUnitMissionEnd(ICvUnit1* pThisUnit) { HStub("Engine::GameplayUnitMissionEnd"); }
	void GameplayUnitRebased(ICvUnit1* pThisUnit, ICvPlot1* pOldPlot, ICvPlot1* pThisPlot) { HStub("Engine::GameplayUnitRebased"); }
	void GameplayUnitResetAnimationState(ICvUnit1* pThisUnit) { HStub("Engine::GameplayUnitResetAnimationState"); }
	void GameplayTechAcquired(TeamTypes eTeam, TechTypes eTech) { HStub("Engine::GameplayTechAcquired"); }
	void GameplayFeatureChanged(ICvPlot1* pThisPlot, FeatureTypes newFeature) { HStub("Engine::GameplayFeatureChanged"); }
	void GameplayPlotStateChange(const ICvPlot1* pThisPlot, const ResourceTypes eRevealedResource, const ImprovementTypes eRevealedImprovement, const int iRevealedImprovementState, const RouteTypes eRevealedRoute, const int iRouteState) { HStub("Engine::GameplayPlotStateChange"); }
	void GameplayPlotIconStateChange(const ICvPlot1* pThisPlot, const ResourceTypes eRevealedResource, const ImprovementTypes eRevealedImprovement, const int iRevealedImprovementState) { HStub("Engine::GameplayPlotIconStateChange"); }
	void GameplayNaturalWonderRevealed(ICvPlot1* pThisPlot) { HStub("Engine::GameplayNaturalWonderRevealed"); }
	void GameplayWallCreated(ICvPlot1* pThisPlot) { HStub("Engine::GameplayWallCreated"); }
	void GameplayDoFX(ICvPlot1* pThisPlot, int iFXType) { HStub("Engine::GameplayDoFX"); }
	void GameplayFOWChanged(int x, int y, int eFOWType, bool bSetAll) { HStub("Engine::GameplayFOWChanged"); }
	void GameplayYieldMightHaveChanged(ICvPlot1* pThisPlot) { HStub("Engine::GameplayYieldMightHaveChanged"); }
	void NotifyAILeadersInGame() { HStub("Engine::NotifyAILeadersInGame"); }
	void NotifySpecificAILeaderInGame(PlayerTypes ePlayer) { HStub("Engine::NotifySpecificAILeaderInGame"); }
	void GameplayWarStateChanged(TeamTypes eTeam1, TeamTypes eTeam2, bool bWar) { HStub("Engine::GameplayWarStateChanged"); }
	void DoClearDiplomacyTradeTable() { HStub("Engine::DoClearDiplomacyTradeTable"); }
	void GameplayDiplomacyAILeaderMessage(PlayerTypes ePlayer, DiploUIStateTypes eDiploUIState, const char* szLeaderMessage, LeaderheadAnimationTypes eAction, int iData1) { HStub("Engine::GameplayDiplomacyAILeaderMessage"); }
	void GameplayMetTeam(TeamTypes eMyTeam, TeamTypes eTheirTeam) { HStub("Engine::GameplayMetTeam"); }
	void NetMessageDebug(const std::string & a0) const { HStub("Engine::NetMessageDebug"); }
	void endTurnTimerLength(float lengthInSeconds) { HStub("Engine::endTurnTimerLength"); }
	float endTurnTimerLength() const { HStub("Engine::endTurnTimerLength"); return 0.0f; }
	void GameplayWonderCreated(PlayerTypes ePlayerID, ICvPlot1* pThisPlot, BuildingTypes eBuildingIndex, int iState) { HStub("Engine::GameplayWonderCreated"); }
	void GameplayWonderEdited(PlayerTypes ePlayerID, ICvPlot1* pThisPlot, BuildingTypes eBuildingIndex, int iState) { HStub("Engine::GameplayWonderEdited"); }
	void GameplayWonderRemoved(PlayerTypes ePlayerID, ICvPlot1* pThisPlot, BuildingTypes eBuildingIndex) { HStub("Engine::GameplayWonderRemoved"); }
	void GameplaySpaceshipCreated(ICvPlot1* pThisPlot, int iState) { HStub("Engine::GameplaySpaceshipCreated"); }
	void GameplaySpaceshipEdited(ICvPlot1* pThisPlot, int iState) { HStub("Engine::GameplaySpaceshipEdited"); }
	void GameplaySpaceshipRemoved(ICvPlot1* pThisPlot) { HStub("Engine::GameplaySpaceshipRemoved"); }
	void GameplayOpenOptionsScreen() { HStub("Engine::GameplayOpenOptionsScreen"); }
	void GameplaySearchForPediaEntry(const char * c) { HStub("Engine::GameplaySearchForPediaEntry"); }
	void GameplayOpenInfoCorner(int iInfoCornerID) { HStub("Engine::GameplayOpenInfoCorner"); }
	void GameplayWorldAnchor(GenericWorldAnchorTypes eAnchor, bool bAdd, int iX, int iY, int iData1) { HStub("Engine::GameplayWorldAnchor"); }
	void GameplayMinimapUnitSelect(int iX, int iY) { HStub("Engine::GameplayMinimapUnitSelect"); }
	void GameplayMinimapNotification(int iX, int iY, int iID) { HStub("Engine::GameplayMinimapNotification"); }
	void GameplayGoldenAgeStarted() { HStub("Engine::GameplayGoldenAgeStarted"); }
	void GameplayGoldenAgeEnded() { HStub("Engine::GameplayGoldenAgeEnded"); }
	void GameplayTurnChanged(int iNewTurn) { HStub("Engine::GameplayTurnChanged"); }
	void GameplayActivePlayerChanged(PlayerTypes eNewPlayer) { HStub("Engine::GameplayActivePlayerChanged"); }
	void PublishActivePlayer(PlayerTypes ePlayer, PlayerTypes eOldPlayer) { HStub("Engine::PublishActivePlayer"); }
	void PublishNewGameTurn(int gameTurn) { HStub("Engine::PublishNewGameTurn"); }
	void UnlockAchievement(EAchievement eAchievement) { HStub("Engine::UnlockAchievement"); }
	bool IsAchievementUnlocked(EAchievement eAchievement) const { HStub("Engine::IsAchievementUnlocked"); return false; }
	bool GetSteamStat(ESteamStat eStat, int32 * pStat) const { HStub("Engine::GetSteamStat"); return false; }
	bool SetSteamStat(ESteamStat eStat, int32 nStat) { HStub("Engine::SetSteamStat"); return false; }
	bool IncrementSteamStat(ESteamStat eStat) { HStub("Engine::IncrementSteamStat"); return false; }
	bool IncrementSteamStatAndUnlock(ESteamStat eStat, int nThreshold, EAchievement eAchievement) { HStub("Engine::IncrementSteamStatAndUnlock"); return false; }
	void SetAdvisorBadAttackInterrupt(bool bValue) { HStub("Engine::SetAdvisorBadAttackInterrupt"); }
	bool GetAdvisorBadAttackInterrupt() { HStub("Engine::GetAdvisorBadAttackInterrupt"); return false; }
	void SetAdvisorCityAttackInterrupt(bool bValue) { HStub("Engine::SetAdvisorCityAttackInterrupt"); }
	bool GetAdvisorCityAttackInterrupt() { HStub("Engine::GetAdvisorCityAttackInterrupt"); return false; }
	int GetTutorialLevel() { HStub("Engine::GetTutorialLevel"); return 0; }
	void ReseatPlayer(PlayerTypes p, bool bClosePlayersOldSlot) const { HStub("Engine::ReseatPlayer"); }
	bool IsNetPlayer(PlayerTypes p) const { HStub("Engine::IsNetPlayer"); return false; }
	void SendGameDoTurnProcessed() const { HStub("Engine::SendGameDoTurnProcessed"); }
	bool RecordVictoryInformation(int score) { HStub("Engine::RecordVictoryInformation"); return false; }
	bool RecordLeaderboardScore(int score) { HStub("Engine::RecordLeaderboardScore"); return false; }
	bool TunerConnected() { HStub("Engine::TunerConnected"); return false; }
	bool TunerEverConnected() { HStub("Engine::TunerEverConnected"); return false; }
	void PublishEraChanges() { HStub("Engine::PublishEraChanges"); }
	void RecordGameCoreMessages(bool bRecord) { HStub("Engine::RecordGameCoreMessages"); }
	bool IsProcessingGameCoreMessages() { HStub("Engine::IsProcessingGameCoreMessages"); return false; }
	void GetGameCoreLock() { HStub("Engine::GetGameCoreLock"); }
	void ReleaseGameCoreLock() { HStub("Engine::ReleaseGameCoreLock"); }
	bool TryGameCoreLock() { HStub("Engine::TryGameCoreLock"); return false; }
	bool HasGameCoreLock() { HStub("Engine::HasGameCoreLock"); return false; }
	bool IsGameCoreThread() { HStub("Engine::IsGameCoreThread"); return false; }
	bool IsGameCoreExecuting() { HStub("Engine::IsGameCoreExecuting"); return false; }
	void sendPurchase(int iCity, UnitTypes eUnitType, BuildingTypes eBuildingType, ProjectTypes eProjectType, int ePurchaseYield) { HStub("Engine::sendPurchase"); }
	bool ReseatConnectedPlayer(PlayerTypes p) const { HStub("Engine::ReseatConnectedPlayer"); return false; }
	void SendLeagueVoteEnact(LeagueTypes eLeague, int iResolutionID, PlayerTypes eVoter, int iNumVotes, int iChoice) { HStub("Engine::SendLeagueVoteEnact"); }
	void SendLeagueVoteRepeal(LeagueTypes eLeague, int iResolutionID, PlayerTypes eVoter, int iNumVotes, int iChoice) { HStub("Engine::SendLeagueVoteRepeal"); }
	void SendLeagueVoteAbstain(LeagueTypes eLeague, PlayerTypes eVoter, int iNumVotes) { HStub("Engine::SendLeagueVoteAbstain"); }
	void SendLeagueProposeEnact(LeagueTypes eLeague, ResolutionTypes eResolution, PlayerTypes eProposer, int iChoice) { HStub("Engine::SendLeagueProposeEnact"); }
	void SendLeagueProposeRepeal(LeagueTypes eLeague, int iResolutionID, PlayerTypes eProposer) { HStub("Engine::SendLeagueProposeRepeal"); }
	void SendLeagueEditName(LeagueTypes eLeague, PlayerTypes ePlayer, const char* szCustomName) { HStub("Engine::SendLeagueEditName"); }
	void sendChangeIdeology() { HStub("Engine::sendChangeIdeology"); }
	void TradeVisuals_NewRoute(int iRoute, int iPlayer, TradeConnectionType type, int nPlots, int* x, int* y) { HStub("Engine::TradeVisuals_NewRoute"); }
	void TradeVisuals_UpdateRouteDirection(int iRoute, bool bForwards) { HStub("Engine::TradeVisuals_UpdateRouteDirection"); }
	void TradeVisuals_DestroyRoute(int iRoute, int iPlayer) { HStub("Engine::TradeVisuals_DestroyRoute"); }
	void TradeVisuals_ActivatePopupRoute(int iRoute) { HStub("Engine::TradeVisuals_ActivatePopupRoute"); }
	void TradeVisuals_DeactivatePopupRoute() { HStub("Engine::TradeVisuals_DeactivatePopupRoute"); }
	void FlushTurnReminders() { HStub("Engine::FlushTurnReminders"); }
	void BeginSendBundle() { HStub("Engine::BeginSendBundle"); }
	void EndSendBundle() { HStub("Engine::EndSendBundle"); }
	bool IsPlayerKicked(int iPlayerID) { HStub("Engine::IsPlayerKicked"); return false; }
	bool IsPlayerHotJoining(int iPlayerID) { HStub("Engine::IsPlayerHotJoining"); return false; }
	bool allAICivsProcessedThisTurn() const { HStub("Engine::allAICivsProcessedThisTurn"); return false; }
	void SendAICivsProcessed() const { HStub("Engine::SendAICivsProcessed"); }
	bool HasReceivedAICivsProcessed(PlayerTypes ePlayer) const { HStub("Engine::HasReceivedAICivsProcessed"); return false; }
	int GetNumAICivsProcessed() const { HStub("Engine::GetNumAICivsProcessed"); return 0; }
	void VerifyPlayerSlot(PlayerTypes ePlayer) const { HStub("Engine::VerifyPlayerSlot"); }
	bool ShouldValidateGameDatabase() const { HStub("Engine::ShouldValidateGameDatabase"); return false; }
	bool DLLCALL GetEvaluatedMapScriptPath(const char* szPath, char* szEvaluatedPath, unsigned int szEvaluatedPathSize) const { HStub("Engine::GetEvaluatedMapScriptPath"); return false; }
};

class HostUIStub : public ICvUserInterface2
{
public:
	void lookAtSelectionPlot(bool bRelease) { HStub("UI::lookAtSelectionPlot"); }
	bool CanDoInterfaceMode(InterfaceModeTypes eInterfaceMode, bool bTestVisible) { HStub("UI::CanDoInterfaceMode"); return false; }
	ICvPlot1* getSelectionPlot() { HStub("UI::getSelectionPlot"); return NULL; }
	ICvUnit1* GetHeadSelectedUnit() { HStub("UI::GetHeadSelectedUnit"); return NULL; }
	bool DoAutoUnitCycle() { HStub("UI::DoAutoUnitCycle"); return false; }
	ICvDeal1* GetScratchDeal() { HStub("UI::GetScratchDeal"); return NULL; }
	void SetScratchDeal(ICvDeal1* pDeal) { HStub("UI::SetScratchDeal"); }
	bool isPopupUp() { HStub("UI::isPopupUp"); return false; }
	bool isPopupQueued() { HStub("UI::isPopupQueued"); return false; }
	bool isDiploOrPopupWaiting() { HStub("UI::isDiploOrPopupWaiting"); return false; }
	bool isDiploActive() { HStub("UI::isDiploActive"); return false; }
	bool IsUnitSelected(PlayerTypes playerID, int unitID) { HStub("UI::IsUnitSelected"); return false; }
	void selectUnit(ICvUnit1* pUnit, bool bClear, bool bToggle, bool bSound) { HStub("UI::selectUnit"); }
	void selectGroup(ICvUnit1* pUnit, bool bShift, bool bCtrl, bool bAlt) { HStub("UI::selectGroup"); }
	void selectAll(ICvPlot1* pPlot) { HStub("UI::selectAll"); }
	bool RemoveFromSelectionList(ICvUnit1* pUnit) { HStub("UI::RemoveFromSelectionList"); return false; }
	void makeSelectionListDirty() { HStub("UI::makeSelectionListDirty"); }
	bool CanSelectionListFound() { HStub("UI::CanSelectionListFound"); return false; }
	ICvUnit1* getLastSelectedUnit() { HStub("UI::getLastSelectedUnit"); return NULL; }
	void setLastSelectedUnit(ICvUnit1* pUnit) { HStub("UI::setLastSelectedUnit"); }
	void changePlotListColumn(int iChange) { HStub("UI::changePlotListColumn"); }
	int getOriginalPlotIndex() { HStub("UI::getOriginalPlotIndex"); return 0; }
	void ClearSelectionList() { HStub("UI::ClearSelectionList"); }
	void InsertIntoSelectionList(ICvUnit1* pUnit, bool bClear, bool bToggle, bool bGroup, bool bSound, bool bMinimalChange) { HStub("UI::InsertIntoSelectionList"); }
	int GetLengthSelectionList() { HStub("UI::GetLengthSelectionList"); return 0; }
	void VisuallyDeselectUnit(ICvUnit1* pUnit) { HStub("UI::VisuallyDeselectUnit"); }
	ICvEnumerator* GetSelectedUnits() { HStub("UI::GetSelectedUnits"); return NULL; }
	void selectCity(ICvCity1* pNewValue, bool bTestProduction) { HStub("UI::selectCity"); }
	void selectLookAtCity(bool bAdd) { HStub("UI::selectLookAtCity"); }
	void addSelectedCity(ICvCity1* pNewValue, bool bToggle) { HStub("UI::addSelectedCity"); }
	void clearSelectedCities() { HStub("UI::clearSelectedCities"); }
	bool isCitySelected(ICvCity1 * pCity) { HStub("UI::isCitySelected"); return false; }
	ICvCity1* getHeadSelectedCity() { HStub("UI::getHeadSelectedCity"); return NULL; }
	bool isCitySelection() { HStub("UI::isCitySelection"); return false; }
	IDInfo* nextSelectedCitiesNode(IDInfo* pNode) { HStub("UI::nextSelectedCitiesNode"); return NULL; }
	const IDInfo* nextSelectedCitiesNode(const IDInfo* pNode) const { HStub("UI::nextSelectedCitiesNode"); return NULL; }
	IDInfo* headSelectedCitiesNode() { HStub("UI::headSelectedCitiesNode"); return NULL; }
	void updateCityScreen(ICvCity1* pOldCity) { HStub("UI::updateCityScreen"); }
	uint AddMessage(uint uiParentEvent, PlayerTypes ePlayer, bool bForce, int iLength, const char* strString, LPCTSTR pszSound, InterfaceMessageTypes eType, LPCSTR pszIcon, ColorTypes eFlashColor, int iFlashX, int iFlashY, bool bShowOffScreenArrows, bool bShowOnScreenArrows) { HStub("UI::AddMessage"); return 0; }
	uint AddUnitMessage(uint uiParentEvent, const IDInfo& unitID, PlayerTypes ePlayer, bool bForce, int iLength, const char* szString, LPCTSTR pszSound, InterfaceMessageTypes eType, LPCSTR pszIcon, ColorTypes eFlashColor, int iFlashX, int iFlashY, bool bShowOffScreenArrows, bool bShowOnScreenArrows) { HStub("UI::AddUnitMessage"); return 0; }
	uint AddPlotMessage(uint uiParentEvent, int iPlotID, PlayerTypes ePlayer, bool bForce, int iLength, const char* szString, LPCTSTR pszSound, InterfaceMessageTypes eType, LPCSTR pszIcon, ColorTypes eFlashColor, int iFlashX, int iFlashY, bool bShowOffScreenArrows, bool bShowOnScreenArrows) { HStub("UI::AddPlotMessage"); return 0; }
	uint AddCityMessage(uint uiParentEvent, const IDInfo& cityID, PlayerTypes ePlayer, bool bForce, int iLength, const char* szString, LPCTSTR pszSound, InterfaceMessageTypes eType, LPCSTR pszIcon, ColorTypes eFlashColor, int iFlashX, int iFlashY, bool bShowOffScreenArrows, bool bShowOnScreenArrows) { HStub("UI::AddCityMessage"); return 0; }
	void clearEventMessages() { HStub("UI::clearEventMessages"); }
	void AddPopup(const CvPopupInfo& kPopup) { HStub("UI::AddPopup"); }
	void AddPopupText(int x, int y, const char * szText, float fDelay) { HStub("UI::AddPopupText"); }
	void PublishActivePlayerTurnStart() { HStub("UI::PublishActivePlayerTurnStart"); }
	void PublishActivePlayerTurnEnd() { HStub("UI::PublishActivePlayerTurnEnd"); }
	void PublishRemotePlayerTurnEnd() { HStub("UI::PublishRemotePlayerTurnEnd"); }
	void PublishPlayerTurnStatus(CvDLLInterfaceIFaceBase::TURN_STATUS_TYPE eStatus, PlayerTypes ePlayer, const char* pszTag) { HStub("UI::PublishPlayerTurnStatus"); }
	void AddNotification(int iID, NotificationTypes type, const char * cTooltip, const char* cSummary, int iGameData, int iExtraGameData, PlayerTypes ePlayer, int iX, int iY) { HStub("UI::AddNotification"); }
	void RemoveNotification(int iID, PlayerTypes ePlayer) { HStub("UI::RemoveNotification"); }
	void ActivateNotification(int iID, NotificationTypes type, const char* cString, int iX, int iY, int iGameIndex, int iExtraGameDataValue, PlayerTypes ePlayer) { HStub("UI::ActivateNotification"); }
	int getCycleSelectionCounter() { HStub("UI::getCycleSelectionCounter"); return 0; }
	void setCycleSelectionCounter(int iNewValue) { HStub("UI::setCycleSelectionCounter"); }
	void changeCycleSelectionCounter(int iChange) { HStub("UI::changeCycleSelectionCounter"); }
	bool IsSelectedUnitRevealingNewPlots() const { HStub("UI::IsSelectedUnitRevealingNewPlots"); return false; }
	void SetSelectedUnitRevealingNewPlots(bool bValue) { HStub("UI::SetSelectedUnitRevealingNewPlots"); }
	int getEndTurnCounter() { HStub("UI::getEndTurnCounter"); return 0; }
	void setEndTurnCounter(int iNewValue) { HStub("UI::setEndTurnCounter"); }
	void changeEndTurnCounter(int iChange) { HStub("UI::changeEndTurnCounter"); }
	bool isCombatFocus() { HStub("UI::isCombatFocus"); return false; }
	void setCombatFocus(bool bNewValue) { HStub("UI::setCombatFocus"); }
	bool isDirty(InterfaceDirtyBits eDirtyItem) { HStub("UI::isDirty"); return false; }
	void setDirty(InterfaceDirtyBits eDirtyItem, bool bNewValue) { HStub("UI::setDirty"); }
	void makeInterfaceDirty() { HStub("UI::makeInterfaceDirty"); }
	bool updateCursorType() { HStub("UI::updateCursorType"); return false; }
	void lookAt(const ICvPlot1* pPlot, CameraLookAtTypes type) { HStub("UI::lookAt"); }
	void centerCamera(ICvUnit1* a0) { HStub("UI::centerCamera"); }
	void releaseLockedCamera() { HStub("UI::releaseLockedCamera"); }
	bool isFocusedWidget() { HStub("UI::isFocusedWidget"); return false; }
	bool isFocused() { HStub("UI::isFocused"); return false; }
	void refreshYieldVisibleMode() { HStub("UI::refreshYieldVisibleMode"); }
	void toggleYieldVisibleMode() { HStub("UI::toggleYieldVisibleMode"); }
	void toggleResourceVisibleMode() { HStub("UI::toggleResourceVisibleMode"); }
	void toggleGridVisibleMode() { HStub("UI::toggleGridVisibleMode"); }
	int getOriginalPlotCount() { HStub("UI::getOriginalPlotCount"); return 0; }
	bool isCityScreenUp() { HStub("UI::isCityScreenUp"); return false; }
	void setCityScreenUp(bool bUp) { HStub("UI::setCityScreenUp"); }
	void setNoSelectionListCycle(bool bValue) { HStub("UI::setNoSelectionListCycle"); }
	bool canEndTurn() const { HStub("UI::canEndTurn"); return false; }
	void UpdateEndTurn() { HStub("UI::UpdateEndTurn"); }
	void SetEndTurnBlockingChanged(EndTurnBlockingTypes ePrevBlockingType, EndTurnBlockingTypes eNewBlockingType) { HStub("UI::SetEndTurnBlockingChanged"); }
	void setInterfaceMode(InterfaceModeTypes eNewValue) { HStub("UI::setInterfaceMode"); }
	InterfaceModeTypes getInterfaceMode() { HStub("UI::getInterfaceMode"); return (InterfaceModeTypes)-1; }
	int GetInterfaceModeValue() { HStub("UI::GetInterfaceModeValue"); return 0; }
	void setFlashing(PlayerTypes eWho, bool bFlashing) { HStub("UI::setFlashing"); }
	bool isFlashing(PlayerTypes eWho) { HStub("UI::isFlashing"); return false; }
	void setDiplomacyLocked(bool bLocked) { HStub("UI::setDiplomacyLocked"); }
	bool isDiplomacyLocked() { HStub("UI::isDiplomacyLocked"); return false; }
	void setCanEndTurn(bool bNewValue) { HStub("UI::setCanEndTurn"); }
	void updateEndTurnTimer(float percentComplete) const { HStub("UI::updateEndTurnTimer"); }
	bool waitingForRemotePlayers() const { HStub("UI::waitingForRemotePlayers"); return false; }
	bool isHasMovedUnit() { HStub("UI::isHasMovedUnit"); return false; }
	void setHasMovedUnit(bool bNewValue) { HStub("UI::setHasMovedUnit"); }
	bool isForcePopup() { HStub("UI::isForcePopup"); return false; }
	void setForcePopup(bool bNewValue) { HStub("UI::setForcePopup"); }
	void lookAtCityOffset(int iCity) { HStub("UI::lookAtCityOffset"); }
	int getPlotListColumn() { HStub("UI::getPlotListColumn"); return 0; }
	void verifyPlotListColumn() { HStub("UI::verifyPlotListColumn"); }
	int getPlotListOffset() { HStub("UI::getPlotListOffset"); return 0; }
	void exitingToMainMenu(const char* szLoadFile) { HStub("UI::exitingToMainMenu"); }
	bool isInAdvancedStart() const { HStub("UI::isInAdvancedStart"); return false; }
	void setInAdvancedStart(bool bAdvancedStart) { HStub("UI::setInAdvancedStart"); }
	void setBusy(bool bBusy) { HStub("UI::setBusy"); }
	void UpdateCountryBorder(ICvPlot1* pThisPlot) { HStub("UI::UpdateCountryBorder"); }
	void UpdateAllCountryBorders() { HStub("UI::UpdateAllCountryBorders"); }
	void DebugCityRoutePlots(ICvPlot1* pPlot, bool bOn) { HStub("UI::DebugCityRoutePlots"); }
	void DirectionAction(DirectionTypes eDirection) { HStub("UI::DirectionAction"); }
	void SetSpecificCityInfoDirty(ICvCity1* pCity, CityUpdateTypes eUpdateType) { HStub("UI::SetSpecificCityInfoDirty"); }
	void AddHexToUIRange(ICvPlot1* pThisPlot) { HStub("UI::AddHexToUIRange"); }
	void OpenEndGameMenu() { HStub("UI::OpenEndGameMenu"); }
	void doTurn() { HStub("UI::doTurn"); }
	bool IsOptionNoRewardPopups() { HStub("UI::IsOptionNoRewardPopups"); return false; }
	bool IsAIRequestingConcessions() const { HStub("UI::IsAIRequestingConcessions"); return false; }
	void SetAIRequestingConcessions(bool bValue) { HStub("UI::SetAIRequestingConcessions"); }
	bool IsHumanMakingDemand() const { HStub("UI::IsHumanMakingDemand"); return false; }
	void SetHumanMakingDemand(bool bValue) { HStub("UI::SetHumanMakingDemand"); }
	int GetStartDiploRepeatCount() const { HStub("UI::GetStartDiploRepeatCount"); return 0; }
	void SetStartDiploRepeatCount(int iValue) { HStub("UI::SetStartDiploRepeatCount"); }
	void ChangeStartDiploRepeatCount(int iChange) { HStub("UI::ChangeStartDiploRepeatCount"); }
	int GetOfferTradeRepeatCount() const { HStub("UI::GetOfferTradeRepeatCount"); return 0; }
	void SetOfferTradeRepeatCount(int iValue) { HStub("UI::SetOfferTradeRepeatCount"); }
	void ChangeOfferTradeRepeatCount(int iChange) { HStub("UI::ChangeOfferTradeRepeatCount"); }
	void OpenTechTree() { HStub("UI::OpenTechTree"); }
	void OpenPlayerDealScreen(PlayerTypes ePlayer) { HStub("UI::OpenPlayerDealScreen"); }
	bool IsPolicyNotificationSeen() const { HStub("UI::IsPolicyNotificationSeen"); return false; }
	void SetPolicyNotificationSeen(bool bValue) { HStub("UI::SetPolicyNotificationSeen"); }
	bool IsForceDiscussionModeQuitOnBack() const { HStub("UI::IsForceDiscussionModeQuitOnBack"); return false; }
	void SetForceDiscussionModeQuitOnBack(bool bValue) { HStub("UI::SetForceDiscussionModeQuitOnBack"); }
	void SetTempString(CvString strString) { HStub("UI::SetTempString"); }
	void PublishEndTurnDirty() const { HStub("UI::PublishEndTurnDirty"); }
	void AddDeferredWonderCommand(WonderCommandType eCommandType, ICvCity1* pThisCity, BuildingTypes eBuildingIndex, int iState) { HStub("UI::AddDeferredWonderCommand"); }
	bool IsLoadedGame() const { HStub("UI::IsLoadedGame"); return false; }
	void ToggleStrategicView() { HStub("UI::ToggleStrategicView"); }
	bool IsPopupQueueEmpty() { HStub("UI::IsPopupQueueEmpty"); return false; }
	bool IsModalStackEmpty() { HStub("UI::IsModalStackEmpty"); return false; }
	bool IsDontShowPopups() const { HStub("UI::IsDontShowPopups"); return false; }
	void SetDontShowPopups(bool bValue) { HStub("UI::SetDontShowPopups"); }
	bool IsDealInTransit() { HStub("UI::IsDealInTransit"); return false; }
	void SetDealInTransit(bool bValue) { HStub("UI::SetDealInTransit"); }
	bool IsSPAutoEndTurnEnabled() { HStub("UI::IsSPAutoEndTurnEnabled"); return false; }
	void SetSPAutoEndTurnEnabled(bool bEnable) { HStub("UI::SetSPAutoEndTurnEnabled"); }
	bool IsMPAutoEndTurnEnabled() { HStub("UI::IsMPAutoEndTurnEnabled"); return false; }
	void SetMPAutoEndTurnEnabled(bool bEnable) { HStub("UI::SetMPAutoEndTurnEnabled"); }
	bool IsSPQuickCombatEnabled() { HStub("UI::IsSPQuickCombatEnabled"); return false; }
	void SetSPQuickCombatEnabled(bool bEnable) { HStub("UI::SetSPQuickCombatEnabled"); }
	bool IsMPQuickCombatEnabled() { HStub("UI::IsMPQuickCombatEnabled"); return false; }
	void SetMPQuickCombatEnabled(bool bEnable) { HStub("UI::SetMPQuickCombatEnabled"); }
	void PublishRemotePlayerTurnStart() { HStub("UI::PublishRemotePlayerTurnStart"); }
	void AddPopup(int iPopupType, int iIntArraySize, const int * pIntArray, int iBoolArraySize, const bool * pBoolArray) { HStub("UI::AddPopup"); }
};
