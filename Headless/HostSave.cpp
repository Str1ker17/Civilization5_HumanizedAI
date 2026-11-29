#include "HostPCH.h"
#include "HostSave.h"

FDataStream::FDataStream(void)
	: m_bEnableCB(false), m_eEndianness(FEndian::ENDIAN_LITTLE), m_uiBytesRead(0), m_uiPosition(0)
{
}

FDataStream::~FDataStream(void)
{
}

unsigned int FDataStream::GetBytesUsed() const
{
	return m_uiPosition;
}

unsigned int FDataStream::GetPosition() const
{
	return m_uiPosition;
}

void FDataStream::SetPosition(unsigned int position)
{
	m_uiPosition = position;
}

void FDataStream::Truncate()
{
}

void FDataStream::Flush()
{
}

unsigned int FDataStream::GetEOF() const
{
	return m_uiPosition;
}

unsigned int FDataStream::GetSizeLeft() const
{
	return 0;
}

void FDataStream::CopyToMem(void*)
{
}

void FDataStream::RaiseException(std::exception&) const
{
}

class HostCountingStream : public FDataStream
{
public:
	unsigned int ReadIt(unsigned int, void*) { return 0; }
	unsigned int WriteIt(unsigned int byteCount, const void*) { m_uiPosition += byteCount; return byteCount; }
	void Skip(unsigned int deltaByteCount) { m_uiPosition += deltaByteCount; }
	void Rewind() { m_uiPosition = 0; }
	bool AtEnd() const { return true; }
	void FastFwd() {}
};

unsigned int HostSerializeGame(ICvGameContext1* pContext, ICvGame1* pGame, ICvPreGame1* pPreGame)
{
	HostCountingStream kStream;
	pPreGame->write(kStream);
	pGame->Write(kStream);
	ICvMap1* pMap = pContext->GetMap();
	if(pMap)
	{
		pMap->Write(kStream);
		delete pMap;
	}
	for(int i = 0; i < MAX_TEAMS; i++)
	{
		ICvTeam1* pTeam = pContext->GetTeam((TeamTypes)i);
		if(pTeam)
		{
			pTeam->Write(kStream);
			delete pTeam;
		}
	}
	for(int i = 0; i < MAX_PLAYERS; i++)
	{
		ICvPlayer1* pPlayer = pGame->GetPlayer((PlayerTypes)i);
		if(pPlayer)
		{
			pPlayer->Write(kStream);
			delete pPlayer;
		}
	}
	pGame->WriteSupportingClassData(kStream);
	return kStream.GetBytesUsed();
}
