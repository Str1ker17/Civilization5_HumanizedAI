#include "HostPCH.h"
#include "HostSaveFile.h"

void HLog(const char* szFormat, ...);

namespace
{

struct HostZStream
{
	unsigned char* next_in;
	unsigned int avail_in;
	unsigned long total_in;
	unsigned char* next_out;
	unsigned int avail_out;
	unsigned long total_out;
	char* msg;
	void* state;
	void* zalloc;
	void* zfree;
	void* opaque;
	int data_type;
	unsigned long adler;
	unsigned long reserved;
};

typedef int (__cdecl* DeflateInitFn)(HostZStream*, int, const char*, int);
typedef int (__cdecl* InflateInitFn)(HostZStream*, const char*, int);
typedef int (__cdecl* StepFn)(HostZStream*, int);
typedef int (__cdecl* EndFn)(HostZStream*);

DeflateInitFn s_pfnDeflateInit = NULL;
StepFn s_pfnDeflate = NULL;
EndFn s_pfnDeflateEnd = NULL;
InflateInitFn s_pfnInflateInit = NULL;
StepFn s_pfnInflate = NULL;
EndFn s_pfnInflateEnd = NULL;

const char* const ZLIB_VERSION_STRING = "1.2.3";
const int Z_NO_FLUSH_ = 0;
const int Z_SYNC_FLUSH_ = 2;
const int Z_OK_ = 0;
const int Z_STREAM_END_ = 1;
const int Z_BUF_ERROR_ = -5;
const unsigned int CHUNK_SIZE = 0x10000;
const unsigned int SAVE_HEADER_VERSION = 8;
const unsigned int SAVE_BODY_VERSION = 2;

class HostReadStream : public FDataStream
{
public:
	HostReadStream(const unsigned char* pData, unsigned int uiSize) : m_pData(pData), m_uiSize(uiSize), m_bOverrun(false) {}
	unsigned int ReadIt(unsigned int uiCount, void* pBuffer)
	{
		unsigned int uiLeft = m_uiSize - m_uiPosition;
		if(uiCount > uiLeft)
		{
			m_bOverrun = true;
			memset((unsigned char*)pBuffer + uiLeft, 0, uiCount - uiLeft);
			uiCount = uiLeft;
		}
		if(uiCount)
			memcpy(pBuffer, m_pData + m_uiPosition, uiCount);
		m_uiPosition += uiCount;
		return uiCount;
	}
	unsigned int WriteIt(unsigned int, const void*) { return 0; }
	void Skip(unsigned int uiCount) { m_uiPosition = (uiCount > m_uiSize - m_uiPosition) ? m_uiSize : m_uiPosition + uiCount; }
	void Rewind() { m_uiPosition = 0; }
	bool AtEnd() const { return m_uiPosition >= m_uiSize; }
	void FastFwd() { m_uiPosition = m_uiSize; }
	unsigned int GetEOF() const { return m_uiSize; }
	unsigned int GetSizeLeft() const { return m_uiSize - m_uiPosition; }
	bool Overrun() const { return m_bOverrun; }

private:
	const unsigned char* m_pData;
	unsigned int m_uiSize;
	bool m_bOverrun;
};

class HostWriteStream : public FDataStream
{
public:
	unsigned int ReadIt(unsigned int, void*) { return 0; }
	unsigned int WriteIt(unsigned int uiCount, const void* pBuffer)
	{
		if(m_uiPosition + uiCount > m_data.size())
		{
			if(m_data.capacity() < m_uiPosition + uiCount)
				m_data.reserve((m_uiPosition + uiCount) * 2);
			m_data.resize(m_uiPosition + uiCount);
		}
		if(uiCount)
			memcpy(&m_data[m_uiPosition], pBuffer, uiCount);
		m_uiPosition += uiCount;
		return uiCount;
	}
	void Skip(unsigned int uiCount) { m_uiPosition += uiCount; }
	void Rewind() { m_uiPosition = 0; }
	bool AtEnd() const { return true; }
	void FastFwd() { m_uiPosition = (unsigned int)m_data.size(); }
	unsigned int GetEOF() const { return (unsigned int)m_data.size(); }

	std::vector<unsigned char> m_data;
};

class ByteReader
{
public:
	ByteReader(const std::vector<unsigned char>& data) : m_data(data), m_uiPos(0), m_bBad(false) {}
	unsigned int U32()
	{
		unsigned int v = 0;
		Raw(&v, 4);
		return v;
	}
	unsigned char U8()
	{
		unsigned char v = 0;
		Raw(&v, 1);
		return v;
	}
	void Raw(void* p, unsigned int n)
	{
		if(n > m_data.size() - m_uiPos)
		{
			m_bBad = true;
			memset(p, 0, n);
			return;
		}
		memcpy(p, &m_data[m_uiPos], n);
		m_uiPos += n;
	}
	std::string Str()
	{
		unsigned int n = U32();
		if(m_bBad || n > m_data.size() - m_uiPos)
		{
			m_bBad = true;
			return std::string();
		}
		std::string s(m_data.begin() + m_uiPos, m_data.begin() + m_uiPos + n);
		m_uiPos += n;
		return s;
	}

	const std::vector<unsigned char>& m_data;
	unsigned int m_uiPos;
	bool m_bBad;
};

class ByteWriter
{
public:
	ByteWriter(std::vector<unsigned char>& data) : m_data(data) {}
	void U32(unsigned int v) { Raw(&v, 4); }
	void U8(unsigned char v) { Raw(&v, 1); }
	void Raw(const void* p, unsigned int n) { m_data.insert(m_data.end(), (const unsigned char*)p, (const unsigned char*)p + n); }
	void Str(const std::string& s)
	{
		U32((unsigned int)s.size());
		if(!s.empty())
			Raw(s.data(), (unsigned int)s.size());
	}

	std::vector<unsigned char>& m_data;
};

struct SaveDlc
{
	unsigned char aGuid[16];
	unsigned int uiValue;
	std::string strName;
};

struct SaveMod
{
	std::string strId;
	unsigned int uiVersion;
	std::string strName;
};

struct SaveHeader
{
	unsigned int uiVersion;
	std::string strGameVersion;
	std::string strGameBuild;
	unsigned int uiTurn;
	unsigned char ucGameType;
	std::string strCiv;
	std::string strHandicap;
	std::string strStartEra;
	std::string strCurrentEra;
	std::string strGameSpeed;
	std::string strWorldSize;
	std::string strMapScript;
	std::vector<SaveDlc> dlc;
	std::vector<SaveMod> mods;
	std::string strCivDescription;
	std::string strLeaderName;
	std::string strPlayerColor;
	unsigned char aDllGuid[16];
	std::string strDllVersion;
	unsigned char aExeGuid[16];
	unsigned int uiExtra;
};

struct DefaultDlc
{
	const char* szGuid;
	const char* szName;
};

const DefaultDlc s_aDefaultDlc[] =
{
	{"e31e3c297611f644ac1f59663826de74", "Mongolia"},
	{"ded585b6ca7c754e81b42f60754e6330", "Spain and Inca"},
	{"05c6f7ec11baac4c8d80d71306aac471", "Polynesia"},
	{"390d03b3d8c0c74b91b17ad1caf585ab", "Denmark"},
	{"b2222c110853b642b734171ccab3037b", "Korea"},
	{"85d0b0bbb1a07544b0073e549cf3adc3", "Ancient Wonders"},
	{"d5ae67ea59587548bf3a360fe9e55d1b", "Civilization 5 Complete"},
	{"32ba59746457ae448e9501ad0e0efd48", "Babylon"},
	{"54df493fb668d144a930a168628faa59", "DLC_SP_Maps"},
	{"fcefea461d7b3d44bfc8f825dfefb094", "DLC_SP_Maps_2"},
	{"f7f55542abd3554eacee4670082040ed", "DLC_SP_Maps_3"},
	{"a151370e40f81b4e9706519bf484e59d", "Expansion - Gods and Kings"},
	{"3676a06d23411840b6436575b4ec336b", "Expansion - Brave New World"},
	{"48e77188a42910498c578c99e32d0167", "Upgrade 1"},
};

const char* const s_szDefaultExeGuid = "2c15410d8e948f498cdf699d04c98a95";
const char* const s_szDefaultGameVersion = "1.0.3.279 (403694)";
const char* const s_szDefaultGameBuild = "403694";

double Seconds()
{
	LARGE_INTEGER kFreq;
	LARGE_INTEGER kNow;
	QueryPerformanceFrequency(&kFreq);
	QueryPerformanceCounter(&kNow);
	return (double)kNow.QuadPart / (double)kFreq.QuadPart;
}

SaveHeader s_kLoadedHeader;
bool s_bHaveLoadedHeader = false;
bool s_bLoaded = false;

void HexToBytes(const char* szHex, unsigned char* pOut)
{
	for(int i = 0; i < 16; i++)
	{
		unsigned int v = 0;
		sscanf_s(szHex + i * 2, "%2x", &v);
		pOut[i] = (unsigned char)v;
	}
}

bool ParseHeader(ByteReader& r, SaveHeader& h, std::string& strError)
{
	char magic[4] = {0};
	r.Raw(magic, 4);
	if(memcmp(magic, "CIV5", 4) != 0)
	{
		strError = "not a Civ5 save";
		return false;
	}
	h.uiVersion = r.U32();
	h.strGameVersion = r.Str();
	h.strGameBuild = r.Str();
	h.uiTurn = r.U32();
	h.ucGameType = r.U8();
	h.strCiv = r.Str();
	h.strHandicap = r.Str();
	h.strStartEra = r.Str();
	h.strCurrentEra = r.Str();
	h.strGameSpeed = r.Str();
	h.strWorldSize = r.Str();
	h.strMapScript = r.Str();
	unsigned int n = r.U32();
	if(n > 1024)
	{
		strError = "bad DLC count";
		return false;
	}
	h.dlc.resize(n);
	for(unsigned int i = 0; i < n; i++)
	{
		r.Raw(h.dlc[i].aGuid, 16);
		h.dlc[i].uiValue = r.U32();
		h.dlc[i].strName = r.Str();
	}
	n = r.U32();
	if(n > 1024)
	{
		strError = "bad mod count";
		return false;
	}
	h.mods.resize(n);
	for(unsigned int i = 0; i < n; i++)
	{
		h.mods[i].strId = r.Str();
		h.mods[i].uiVersion = r.U32();
		h.mods[i].strName = r.Str();
	}
	h.strCivDescription = r.Str();
	h.strLeaderName = r.Str();
	h.strPlayerColor = r.Str();
	r.Raw(h.aDllGuid, 16);
	h.strDllVersion = r.Str();
	r.Raw(h.aExeGuid, 16);
	h.uiExtra = r.U32();
	if(r.m_bBad)
	{
		strError = "truncated header";
		return false;
	}
	return true;
}

void WriteHeader(ByteWriter& w, const SaveHeader& h)
{
	w.Raw("CIV5", 4);
	w.U32(h.uiVersion);
	w.Str(h.strGameVersion);
	w.Str(h.strGameBuild);
	w.U32(h.uiTurn);
	w.U8(h.ucGameType);
	w.Str(h.strCiv);
	w.Str(h.strHandicap);
	w.Str(h.strStartEra);
	w.Str(h.strCurrentEra);
	w.Str(h.strGameSpeed);
	w.Str(h.strWorldSize);
	w.Str(h.strMapScript);
	w.U32((unsigned int)h.dlc.size());
	for(size_t i = 0; i < h.dlc.size(); i++)
	{
		w.Raw(h.dlc[i].aGuid, 16);
		w.U32(h.dlc[i].uiValue);
		w.Str(h.dlc[i].strName);
	}
	w.U32((unsigned int)h.mods.size());
	for(size_t i = 0; i < h.mods.size(); i++)
	{
		w.Str(h.mods[i].strId);
		w.U32(h.mods[i].uiVersion);
		w.Str(h.mods[i].strName);
	}
	w.Str(h.strCivDescription);
	w.Str(h.strLeaderName);
	w.Str(h.strPlayerColor);
	w.Raw(h.aDllGuid, 16);
	w.Str(h.strDllVersion);
	w.Raw(h.aExeGuid, 16);
	w.U32(h.uiExtra);
}

template <class T>
std::string InfoType(T* pInfo)
{
	std::string s;
	if(pInfo)
	{
		const char* sz = pInfo->GetType();
		if(sz)
			s = sz;
		delete pInfo;
	}
	return s;
}

void BuildHeader(SaveHeader& h, ICvGameContext1* pContext, ICvPreGame1* pPreGame)
{
	const PlayerTypes eActive = pPreGame->activePlayer();
	const PlayerTypes eFirst = eActive >= 0 && eActive < MAX_MAJOR_CIVS ? eActive : (PlayerTypes)0;
	if(s_bHaveLoadedHeader)
	{
		h = s_kLoadedHeader;
	}
	else
	{
		h.uiVersion = SAVE_HEADER_VERSION;
		h.strGameVersion = s_szDefaultGameVersion;
		h.strGameBuild = s_szDefaultGameBuild;
		h.dlc.resize(sizeof(s_aDefaultDlc) / sizeof(s_aDefaultDlc[0]));
		for(size_t i = 0; i < h.dlc.size(); i++)
		{
			HexToBytes(s_aDefaultDlc[i].szGuid, h.dlc[i].aGuid);
			h.dlc[i].uiValue = 1;
			h.dlc[i].strName = s_aDefaultDlc[i].szName;
		}
		h.mods.clear();
		HexToBytes(s_szDefaultExeGuid, h.aExeGuid);
		h.uiExtra = 0;
	}
	h.uiTurn = (unsigned int)pPreGame->gameTurn();
	h.ucGameType = (unsigned char)pPreGame->gameType();
	CivilizationTypes eCiv = pPreGame->civilization(eFirst);
	h.strCiv = (eCiv != NO_CIVILIZATION) ? InfoType(pContext->GetCivilizationInfo(eCiv)) : std::string();
	HandicapTypes eHandicap = pPreGame->handicap(eFirst);
	h.strHandicap = (eHandicap != NO_HANDICAP) ? InfoType(pContext->GetHandicapInfo(eHandicap)) : std::string();
	h.strStartEra = InfoType(pContext->GetEraInfo(pPreGame->era()));
	EraTypes eCurrentEra = pPreGame->era();
	ICvTeam1* pTeam = pContext->GetTeam(pPreGame->teamType(eFirst));
	if(pTeam)
	{
		eCurrentEra = pTeam->GetCurrentEra();
		delete pTeam;
	}
	h.strCurrentEra = InfoType(pContext->GetEraInfo(eCurrentEra));
	h.strGameSpeed = InfoType(pContext->GetGameSpeedInfo(pPreGame->gameSpeed()));
	h.strWorldSize = InfoType(pPreGame->GetWorldInfo());
	h.strMapScript = pPreGame->mapScriptName().c_str();
	h.strCivDescription = pPreGame->civilizationDescription(eFirst).c_str();
	h.strLeaderName = pPreGame->leaderName(eFirst).c_str();
	PlayerColorTypes eColor = pPreGame->playerColor(eFirst);
	h.strPlayerColor = (eColor != NO_PLAYERCOLOR) ? InfoType(pContext->GetPlayerColorInfo(eColor)) : std::string();
	GUID kGuid = pContext->GetDLLGUID();
	memcpy(h.aDllGuid, &kGuid, 16);
	h.strDllVersion = pContext->GetDLLVersion();
}

class SectionLog
{
public:
	SectionLog(const char* szWhat, FDataStream& kStream) : m_strLine(szWhat), m_kStream(kStream), m_uiLast(kStream.GetPosition()) {}
	void Mark(const char* szName)
	{
		char buf[64];
		sprintf_s(buf, " %s=%u", szName, m_kStream.GetPosition() - m_uiLast);
		m_strLine += buf;
		m_uiLast = m_kStream.GetPosition();
	}
	void Flush() { HLog("%s\n", m_strLine.c_str()); }

private:
	std::string m_strLine;
	FDataStream& m_kStream;
	unsigned int m_uiLast;
};

void WriteGameData(FDataStream& kStream, ICvGameContext1* pContext, ICvGame1* pGame)
{
	SectionLog kLog("save: sections", kStream);
	pGame->Write(kStream);
	kLog.Mark("game");
	ICvMap1* pMap = pContext->GetMap();
	pMap->Write(kStream);
	delete pMap;
	kLog.Mark("map");
	for(int i = 0; i < MAX_TEAMS; i++)
	{
		ICvTeam1* pTeam = pContext->GetTeam((TeamTypes)i);
		if(pTeam)
		{
			pTeam->Write(kStream);
			delete pTeam;
		}
		char szName[16];
		sprintf_s(szName, "t%d", i);
		kLog.Mark(szName);
	}
	for(int i = 0; i < MAX_PLAYERS; i++)
	{
		ICvPlayer1* pPlayer = pGame->GetPlayer((PlayerTypes)i);
		if(pPlayer)
		{
			pPlayer->Write(kStream);
			delete pPlayer;
		}
		char szName[16];
		sprintf_s(szName, "p%d", i);
		kLog.Mark(szName);
	}
	pGame->WriteSupportingClassData(kStream);
	kLog.Mark("support");
	kLog.Flush();
}

void AppendChunk(std::vector<unsigned char>& out, const unsigned char* p, unsigned int n)
{
	ByteWriter w(out);
	w.U32(n);
	w.Raw(p, n);
}

bool Compress(const std::vector<unsigned char>& in, std::vector<unsigned char>& out)
{
	HostZStream z;
	memset(&z, 0, sizeof(z));
	if(s_pfnDeflateInit(&z, -1, ZLIB_VERSION_STRING, (int)sizeof(z)) != Z_OK_)
		return false;
	std::vector<unsigned char> buf(CHUNK_SIZE);
	z.next_in = in.empty() ? NULL : const_cast<unsigned char*>(&in[0]);
	z.avail_in = (unsigned int)in.size();
	z.next_out = &buf[0];
	z.avail_out = CHUNK_SIZE;
	s_pfnDeflate(&z, Z_NO_FLUSH_);
	while(z.avail_in > 0)
	{
		AppendChunk(out, &buf[0], CHUNK_SIZE);
		z.next_out = &buf[0];
		z.avail_out = CHUNK_SIZE;
		s_pfnDeflate(&z, Z_NO_FLUSH_);
	}
	s_pfnDeflate(&z, Z_SYNC_FLUSH_);
	while(z.avail_out == 0)
	{
		AppendChunk(out, &buf[0], CHUNK_SIZE);
		z.next_out = &buf[0];
		z.avail_out = CHUNK_SIZE;
		s_pfnDeflate(&z, Z_SYNC_FLUSH_);
	}
	s_pfnDeflateEnd(&z);
	AppendChunk(out, &buf[0], CHUNK_SIZE - z.avail_out);
	return true;
}

bool Decompress(const std::vector<unsigned char>& file, unsigned int uiStart, std::vector<unsigned char>& out, std::string& strError)
{
	std::vector<unsigned char> comp;
	unsigned int uiPos = uiStart;
	while(uiPos < file.size())
	{
		if(file.size() - uiPos < 4)
		{
			strError = "truncated chunk header";
			return false;
		}
		unsigned int n = *(const unsigned int*)&file[uiPos];
		uiPos += 4;
		if(n > CHUNK_SIZE || n > file.size() - uiPos)
		{
			strError = "bad chunk length";
			return false;
		}
		comp.insert(comp.end(), file.begin() + uiPos, file.begin() + uiPos + n);
		uiPos += n;
	}
	HostZStream z;
	memset(&z, 0, sizeof(z));
	if(s_pfnInflateInit(&z, ZLIB_VERSION_STRING, (int)sizeof(z)) != Z_OK_)
	{
		strError = "inflateInit failed";
		return false;
	}
	out.resize(comp.size() * 8 + CHUNK_SIZE);
	z.next_in = comp.empty() ? NULL : &comp[0];
	z.avail_in = (unsigned int)comp.size();
	z.next_out = &out[0];
	z.avail_out = (unsigned int)out.size();
	int ret = Z_OK_;
	while(true)
	{
		ret = s_pfnInflate(&z, Z_SYNC_FLUSH_);
		if(ret == Z_STREAM_END_)
			break;
		if(ret != Z_OK_ && ret != Z_BUF_ERROR_)
			break;
		if(z.avail_in == 0)
			break;
		if(z.avail_out == 0)
		{
			size_t uiUsed = out.size();
			out.resize(uiUsed * 2);
			z.next_out = &out[uiUsed];
			z.avail_out = (unsigned int)(out.size() - uiUsed);
		}
		else if(ret == Z_BUF_ERROR_)
			break;
	}
	size_t uiTotal = out.size() - z.avail_out;
	s_pfnInflateEnd(&z);
	if((ret != Z_OK_ && ret != Z_STREAM_END_ && ret != Z_BUF_ERROR_) || z.avail_in != 0)
	{
		strError = "inflate failed";
		return false;
	}
	out.resize(uiTotal);
	return true;
}

bool ReadFileBytes(const std::string& strPath, std::vector<unsigned char>& data)
{
	FILE* f = NULL;
	if(fopen_s(&f, strPath.c_str(), "rb") != 0 || !f)
		return false;
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	data.resize(n > 0 ? (size_t)n : 0);
	size_t got = data.empty() ? 0 : fread(&data[0], 1, data.size(), f);
	fclose(f);
	return got == data.size();
}

bool WriteFileBytes(const std::string& strPath, const std::vector<unsigned char>& data)
{
	std::string strTmp = strPath + ".tmp";
	FILE* f = NULL;
	if(fopen_s(&f, strTmp.c_str(), "wb") != 0 || !f)
		return false;
	size_t put = data.empty() ? 0 : fwrite(&data[0], 1, data.size(), f);
	bool bOk = fclose(f) == 0 && put == data.size();
	if(!bOk)
		return false;
	return MoveFileExA(strTmp.c_str(), strPath.c_str(), MOVEFILE_REPLACE_EXISTING) != FALSE;
}

}

bool HostReadPreGame(ICvPreGame1* pPreGame, const unsigned char* pData, unsigned int uiSize)
{
	pPreGame->resetSlots();
	pPreGame->resetGame();
	pPreGame->resetPlayers();
	HostReadStream kStream(pData, uiSize);
	pPreGame->read(kStream, true);
	return !kStream.Overrun();
}

bool HostSaveFileInit(const std::string& strGameDir)
{
	HMODULE h = LoadLibraryA((strGameDir + "\\zlib1.dll").c_str());
	if(!h)
		h = LoadLibraryA("zlib1.dll");
	if(!h)
	{
		HLog("save: cannot load zlib1.dll\n");
		return false;
	}
	s_pfnDeflateInit = (DeflateInitFn)GetProcAddress(h, "deflateInit_");
	s_pfnDeflate = (StepFn)GetProcAddress(h, "deflate");
	s_pfnDeflateEnd = (EndFn)GetProcAddress(h, "deflateEnd");
	s_pfnInflateInit = (InflateInitFn)GetProcAddress(h, "inflateInit_");
	s_pfnInflate = (StepFn)GetProcAddress(h, "inflate");
	s_pfnInflateEnd = (EndFn)GetProcAddress(h, "inflateEnd");
	if(!s_pfnDeflateInit || !s_pfnDeflate || !s_pfnDeflateEnd || !s_pfnInflateInit || !s_pfnInflate || !s_pfnInflateEnd)
	{
		HLog("save: zlib1.dll lacks exports\n");
		return false;
	}
	return true;
}

bool HostSaveFileIsLoaded()
{
	return s_bLoaded;
}

bool HostAllTurnsDone(ICvGame1* pGame)
{
	for(int i = 0; i < MAX_PLAYERS; i++)
	{
		ICvPlayer1* pPlayer = pGame->GetPlayer((PlayerTypes)i);
		if(pPlayer)
		{
			const bool bActive = pPlayer->IsAlive() && pPlayer->IsTurnActive();
			delete pPlayer;
			if(bActive)
				return false;
		}
	}
	return true;
}

static bool WriteSaveFile(const std::string& strPath, ICvGameContext1* pContext, ICvGame1* pGame, ICvPreGame1* pPreGame, const std::vector<unsigned char>* pBody)
{
	if(!s_pfnDeflate)
	{
		HLog("save: zlib not ready\n");
		return false;
	}
	const double t0 = Seconds();
	SaveHeader h;
	BuildHeader(h, pContext, pPreGame);
	std::vector<unsigned char> file;
	ByteWriter w(file);
	WriteHeader(w, h);
	const unsigned int uiHeaderSize = (unsigned int)file.size();

	HostWriteStream kPreGame;
	pPreGame->write(kPreGame);
	w.Raw(kPreGame.m_data.empty() ? NULL : &kPreGame.m_data[0], (unsigned int)kPreGame.m_data.size());

	unsigned int uiBodySize = 0;
	if(pPreGame->gameStarted())
	{
		w.U32(SAVE_BODY_VERSION);
		HostWriteStream kBody;
		if(!pBody)
		{
			kBody.m_data.reserve(32 * 1024 * 1024);
			WriteGameData(kBody, pContext, pGame);
			pBody = &kBody.m_data;
		}
		uiBodySize = (unsigned int)pBody->size();
		if(!Compress(*pBody, file))
		{
			HLog("save: deflate failed\n");
			return false;
		}
	}
	if(!WriteFileBytes(strPath, file))
	{
		HLog("save: cannot write %s\n", strPath.c_str());
		return false;
	}
	HLog("save: wrote %s turn %u header %u pregame %u body %u file %u in %.2fs\n", strPath.c_str(), h.uiTurn, uiHeaderSize,
	     (unsigned int)kPreGame.m_data.size(), uiBodySize, (unsigned int)file.size(), Seconds() - t0);
	return true;
}

bool HostSaveFileWrite(const std::string& strPath, ICvGameContext1* pContext, ICvGame1* pGame, ICvPreGame1* pPreGame)
{
	return WriteSaveFile(strPath, pContext, pGame, pPreGame, NULL);
}

bool HostSaveFileWriteBody(const std::string& strPath, ICvGameContext1* pContext, ICvPreGame1* pPreGame, const std::vector<unsigned char>& body)
{
	return WriteSaveFile(strPath, pContext, NULL, pPreGame, &body);
}

bool HostSaveFileLoad(const std::string& strPath, ICvGameContext1* pContext, ICvGame1* pGame, ICvPreGame1* pPreGame, const HostSaveLoadOptions& kOptions)
{
	if(!s_pfnInflate)
	{
		HLog("load: zlib not ready\n");
		return false;
	}
	const double t0 = Seconds();
	std::vector<unsigned char> file;
	if(!ReadFileBytes(strPath, file))
	{
		HLog("load: cannot read %s\n", strPath.c_str());
		return false;
	}
	SaveHeader h;
	std::string strError;
	ByteReader r(file);
	if(!ParseHeader(r, h, strError))
	{
		HLog("load: %s: %s\n", strPath.c_str(), strError.c_str());
		return false;
	}
	GUID kGuid = pContext->GetDLLGUID();
	if(memcmp(&kGuid, h.aDllGuid, 16) != 0 || h.strDllVersion != pContext->GetDLLVersion())
		HLog("load: save was written by another game core DLL (version %s)\n", h.strDllVersion.c_str());
	HLog("load: %s version %u game %s turn %u type %u civ %s %s %s %s %s %s dlc %u mods %u\n", strPath.c_str(), h.uiVersion,
	     h.strGameVersion.c_str(), h.uiTurn, h.ucGameType, h.strCiv.c_str(), h.strHandicap.c_str(), h.strCurrentEra.c_str(),
	     h.strGameSpeed.c_str(), h.strWorldSize.c_str(), h.strMapScript.c_str(), (unsigned int)h.dlc.size(), (unsigned int)h.mods.size());
	for(size_t i = 0; i < h.mods.size(); i++)
		HLog("load: save lists mod %s v%u %s, the host does not activate mods\n", h.mods[i].strId.c_str(), h.mods[i].uiVersion, h.mods[i].strName.c_str());

	pPreGame->resetSlots();
	pPreGame->resetGame();
	pPreGame->resetPlayers();
	ICvDLLDatabaseUtility1* pDbUtil = pContext->GetDatabaseLoadUtility();
	pDbUtil->CacheGameDatabaseData();
	pPreGame->setGameType(GAME_SINGLE_PLAYER);

	const unsigned int uiPreGameStart = r.m_uiPos;
	HostReadStream kPreGame(&file[0] + uiPreGameStart, (unsigned int)file.size() - uiPreGameStart);
	pPreGame->read(kPreGame, h.uiVersion >= 7);
	if(kPreGame.Overrun())
	{
		HLog("load: pregame data truncated\n");
		return false;
	}
	const unsigned int uiPreGameSize = kPreGame.GetPosition();
	const unsigned int uiBodyStart = uiPreGameStart + uiPreGameSize;
	if(!pPreGame->gameStarted() || file.size() - uiBodyStart < 4)
	{
		HLog("load: save holds no started game\n");
		return false;
	}
	const unsigned int uiBodyVersion = *(const unsigned int*)&file[uiBodyStart];
	if(uiBodyVersion < 2)
	{
		HLog("load: body version %u not supported\n", uiBodyVersion);
		return false;
	}
	std::vector<unsigned char> body;
	if(!Decompress(file, uiBodyStart + 4, body, strError))
	{
		HLog("load: %s\n", strError.c_str());
		return false;
	}

	int iNewRandomSeed = 0;
	if(pPreGame->GetGameOption("GAMEOPTION_NEW_RANDOM_SEED", iNewRandomSeed) && iNewRandomSeed != 0)
		HLog("load: GAMEOPTION_NEW_RANDOM_SEED is on, the game reseeds its random generator from the clock, runs will not repeat\n");
	const GameTypes eSavedType = pPreGame->gameType();
	if(kOptions.bForceSinglePlayer && eSavedType != GAME_SINGLE_PLAYER)
	{
		HLog("load: game type %d switched to single player\n", eSavedType);
		pPreGame->setGameType(GAME_SINGLE_PLAYER);
	}
	if(kOptions.iGameType >= 0 && kOptions.iGameType != eSavedType)
	{
		HLog("load: game type %d set to %d\n", eSavedType, kOptions.iGameType);
		pPreGame->setGameType((GameTypes)kOptions.iGameType);
	}
	if(kOptions.bHumansToAI)
	{
		for(int i = 0; i < MAX_PLAYERS; i++)
		{
			if(pPreGame->slotStatus((PlayerTypes)i) == SS_TAKEN)
			{
				pPreGame->setSlotStatus((PlayerTypes)i, SS_COMPUTER);
				HLog("load: human player %d switched to AI\n", i);
			}
		}
	}
	if(kOptions.iSeat >= 0 && kOptions.iSeat < MAX_MAJOR_CIVS)
	{
		const PlayerTypes eSeat = (PlayerTypes)kOptions.iSeat;
		const HandicapTypes eSeatHandicap = pPreGame->handicap(eSeat);
		for(int i = 0; i < MAX_PLAYERS; i++)
		{
			if(pPreGame->slotStatus((PlayerTypes)i) == SS_OBSERVER)
			{
				pPreGame->setSlotStatus((PlayerTypes)i, SS_CLOSED);
				HLog("load: observer slot %d closed\n", i);
			}
		}
		for(int i = 0; i < MAX_PLAYERS; i++)
		{
			const PlayerTypes eOld = (PlayerTypes)i;
			if(eOld != eSeat && pPreGame->slotStatus(eOld) == SS_TAKEN)
			{
				pPreGame->setHandicap(eSeat, pPreGame->handicap(eOld));
				pPreGame->setHandicap(eOld, eSeatHandicap);
				pPreGame->setSlotStatus(eOld, SS_COMPUTER);
				HLog("load: human player %d switched to AI\n", i);
			}
		}
		pPreGame->setSlotStatus(eSeat, SS_TAKEN);
		pPreGame->setSlotClaim(eSeat, SLOTCLAIM_ASSIGNED);
		pPreGame->setActivePlayer(eSeat);
		HLog("load: player %d seated as human\n", kOptions.iSeat);
	}

	HostReadStream kBody(body.empty() ? NULL : &body[0], (unsigned int)body.size());
	SectionLog kLog("load: sections", kBody);
	pGame->Read(kBody);
	kLog.Mark("game");
	ICvMap1* pMap = pContext->GetMap();
	pMap->Read(kBody);
	kLog.Mark("map");
	for(int i = 0; i < MAX_TEAMS; i++)
	{
		ICvTeam1* pTeam = pContext->GetTeam((TeamTypes)i);
		if(pTeam)
		{
			pTeam->Read(kBody);
			delete pTeam;
		}
		char szName[16];
		sprintf_s(szName, "t%d", i);
		kLog.Mark(szName);
	}
	for(int i = 0; i < MAX_PLAYERS; i++)
	{
		ICvPlayer1* pPlayer = pGame->GetPlayer((PlayerTypes)i);
		if(pPlayer)
		{
			pPlayer->Read(kBody);
			delete pPlayer;
		}
		char szName[16];
		sprintf_s(szName, "p%d", i);
		kLog.Mark(szName);
	}
	pMap->RecalculateLandmasses();
	pGame->ReadSupportingClassData(kBody);
	kLog.Mark("support");
	kLog.Flush();
	pMap->Validate();
	pGame->LogGameState(true);
	if(kBody.Overrun() || !kBody.AtEnd())
	{
		HLog("load: body read %u of %u bytes%s\n", kBody.GetPosition(), (unsigned int)body.size(), kBody.Overrun() ? ", overrun" : "");
		delete pMap;
		return false;
	}
	if(!kOptions.strResaveRaw.empty())
		HostSaveFileWrite(kOptions.strResaveRaw, pContext, pGame, pPreGame);

	if(pPreGame->gameType() == GAME_SINGLE_PLAYER)
	{
		pPreGame->SetGameOption("GAMEOPTION_SIMULTANEOUS_TURNS", 0);
		pPreGame->SetGameOption("GAMEOPTION_DYNAMIC_TURNS", 0);
		pPreGame->SetGameOption("GAMEOPTION_PITBOSS", 0);
	}
	pPreGame->setGameStartType(GAME_LOADED);
	pGame->InitScoreCalculation();
	pGame->SetFinalInitialized(true);
	s_bLoaded = true;
	for(int i = 0; i < MAX_PLAYERS; i++)
	{
		ICvPlayer1* pPlayer = pGame->GetPlayer((PlayerTypes)i);
		if(pPlayer)
		{
			pPlayer->LaterInit();
			delete pPlayer;
		}
	}
	pGame->InitTacticalAnalysisMap(pMap->NumPlots());
	delete pMap;

	s_kLoadedHeader = h;
	s_bHaveLoadedHeader = true;
	HLog("load: header %u pregame %u body %u compressed %u turn %d in %.2fs\n", uiPreGameStart, uiPreGameSize, (unsigned int)body.size(),
	     (unsigned int)file.size() - uiBodyStart - 4, pGame->GetGameTurn(), Seconds() - t0);
	return true;
}
