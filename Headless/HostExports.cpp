#include "CvGameCoreDLLUtil_Win32Headers.h"
#include <MMSystem.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string>
#include <map>
#include <algorithm>

#include <FireWorks/FFireTypes.h>
#include <FireWorks/FILogFile.h>
#include <FireWorks/FIFile.h>

#include "HostExports.h"
#include "HostFile.h"

struct HostStringData
{
	int iAllocLength;
	int iDataLength;
	unsigned short bLocked;
	unsigned short bFixed;
	wchar_t szZero[4];
};

static bool s_bFlushLogs = false;
static int s_iSBAMode = 0;
static int s_iSBAFill = 0;
static HANDLE s_hSBAHeap = NULL;
static const unsigned char s_abSBAMagic[12] = {0x48, 0x53, 0x42, 0x41, 0x9e, 0x37, 0x79, 0xb9, 0x7f, 0x4a, 0x7c, 0x15};

static bool IsSBABlock(void* pBlock)
{
	unsigned char* p = (unsigned char*)pBlock - 16;
	return memcmp(p, s_abSBAMagic, 12) == 0;
}

static HostStringData s_kStringA = {0, 0, 0, 0, {0, 0, 0, 0}};
static HostStringData s_kStringW = {0, 0, 0, 0, {0, 0, 0, 0}};

extern "C"
{
	__declspec(dllexport) void* FStringA_GetStringInitData()
	{
		return &s_kStringA;
	}

	__declspec(dllexport) void* FStringW_GetStringInitData()
	{
		return &s_kStringW;
	}

	__declspec(dllexport) void* GetSmallObjectAllocator(bool)
	{
		return NULL;
	}

	__declspec(dllexport) void* GetSmallObjectAllocatorInitParams()
	{
		return NULL;
	}

	__declspec(dllexport) void* FSBAAllocate(size_t nSize)
	{
		unsigned char* p = (unsigned char*)HeapAlloc(s_hSBAHeap, 0, nSize + 16);
		if(!p)
			return NULL;
		memcpy(p, s_abSBAMagic, 12);
		*(unsigned int*)(p + 12) = (unsigned int)nSize;
		memset(p + 16, s_iSBAFill, nSize);
		return p + 16;
	}

	__declspec(dllexport) bool FSBADeallocate(void* pBlock)
	{
		if(!pBlock || !s_iSBAMode || !IsSBABlock(pBlock))
			return false;
		unsigned char* p = (unsigned char*)pBlock - 16;
		memset(p, 0, 12);
		HeapFree(s_hSBAHeap, 0, p);
		return true;
	}

	__declspec(dllexport) void FSBADisable(bool)
	{
	}

	__declspec(dllexport) bool FSBAIsDisabled()
	{
		return s_iSBAMode == 0;
	}

	__declspec(dllexport) bool FSBAIsSmallBlock(void* pBlock, size_t& stSize)
	{
		if(!pBlock || !s_iSBAMode || !IsSBABlock(pBlock))
		{
			stSize = 0;
			return false;
		}
		stSize = *(unsigned int*)((unsigned char*)pBlock - 4);
		return true;
	}

	__declspec(dllexport) bool FSBAHasAllocatorForSize(size_t nSize)
	{
		return s_iSBAMode != 0 && nSize <= 4096;
	}

	__declspec(dllexport) size_t FSBAGetMaxAllocatorSize()
	{
		return s_iSBAMode ? 4096 : 0;
	}

	__declspec(dllexport) bool FSBAPreventCreation(bool)
	{
		return true;
	}
}

struct HostTempHeap
{
	__declspec(align(16)) volatile LONG lLock;
	LONG alPad[3];
	unsigned char* pMemHead;
	volatile LONG lCurrentOffset;
	unsigned int uiCapacity;
	DWORD dwFlags;
};

static HostTempHeap* s_pTempHeap = NULL;

extern "C" __declspec(dllexport) void* GetTempHeap()
{
	if(!s_pTempHeap)
	{
		const unsigned int uiSize = 32 * 1024 * 1024;
		s_pTempHeap = (HostTempHeap*)_aligned_malloc(sizeof(HostTempHeap), 16);
		memset(s_pTempHeap, 0, sizeof(HostTempHeap));
		s_pTempHeap->pMemHead = (unsigned char*)_aligned_malloc(uiSize, 16);
		s_pTempHeap->uiCapacity = uiSize;
		s_pTempHeap->dwFlags = 1;
	}
	return s_pTempHeap;
}

class HostLogFile : public FILogFile
{
public:
	HostLogFile(const std::wstring& name, const std::wstring& path, uint uiFlags)
		: m_name(name), m_path(path), m_uiFlags(uiFlags), m_pFile(NULL)
	{
		m_pFile = _wfopen(m_path.c_str(), L"wb");
		if(m_pFile)
			setvbuf(m_pFile, NULL, _IOFBF, 1 << 16);
	}

	void Write(const char* szPrefix, const TCHAR* format, va_list args)
	{
		if(!m_pFile)
			return;
		if(!(m_uiFlags & kDontTimeStamp))
			fprintf(m_pFile, "[%.3f] ", timeGetTime() / 1000.0);
		if(szPrefix)
			fputs(szPrefix, m_pFile);
		char buf[8192];
		int n = _vsnprintf_s(buf, sizeof(buf), _TRUNCATE, format, args);
		if(n < 0)
			n = (int)strlen(buf);
		while(n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r'))
			buf[--n] = 0;
		fputs(buf, m_pFile);
		fputs("\r\n", m_pFile);
		if(s_bFlushLogs && !(m_uiFlags & kDontFlushOnWrite))
			fflush(m_pFile);
	}

	void Msg(const TCHAR* format, ...) { va_list a; va_start(a, format); Write(NULL, format, a); va_end(a); }
	void DebugMsg(const TCHAR* format, ...) { va_list a; va_start(a, format); Write("DBG: ", format, a); va_end(a); }
	void WarningMsg(const TCHAR* format, ...) { va_list a; va_start(a, format); Write("WRN: ", format, a); va_end(a); }
	void ErrorMsg(const TCHAR* format, ...) { va_list a; va_start(a, format); Write("ERR: ", format, a); va_end(a); }
	void SetFlags(uint uiFlags) { m_uiFlags = uiFlags; }
	uint GetFlags() const { return m_uiFlags; }
	void SetBufSize(int) {}
	LPCWSTR GetFileName() const { return m_name.c_str(); }
	void Close(void)
	{
		if(m_pFile)
			fclose(m_pFile);
		m_pFile = NULL;
	}
	void Open(void)
	{
		if(!m_pFile)
			m_pFile = _wfopen(m_path.c_str(), L"ab");
	}
	void Archive(LPCWSTR) {}
	void Flush()
	{
		if(m_pFile)
			fflush(m_pFile);
	}
	~HostLogFile() { Close(); }

	std::wstring m_name;
	std::wstring m_path;
	uint m_uiFlags;
	FILE* m_pFile;
};

class HostLogFileMgr : public FILogFileMgr
{
public:
	HostLogFileMgr() : m_bEnabled(true) {}

	void EnableLogging(void) { m_bEnabled = true; }
	void DisableLogging(void) { m_bEnabled = false; }

	FILogFile* GetLog(LPCWSTR wszFileName, uint uiFlags, const TCHAR* szTitleString)
	{
		std::wstring name = wszFileName;
		std::wstring key = name;
		std::transform(key.begin(), key.end(), key.begin(), towlower);
		std::map<std::wstring, HostLogFile*>::iterator it = m_logs.find(key);
		if(it != m_logs.end())
			return it->second;
		HostLogFile* pLog = new HostLogFile(name, m_dir + name, uiFlags);
		m_logs[key] = pLog;
		if(szTitleString && pLog->m_pFile)
		{
			std::string title = szTitleString;
			while(!title.empty() && (title[title.size() - 1] == '\n' || title[title.size() - 1] == '\r'))
				title.erase(title.size() - 1);
			fputs(title.c_str(), pLog->m_pFile);
			fputs("\r\n", pLog->m_pFile);
			fflush(pLog->m_pFile);
		}
		return pLog;
	}

	FILogFile* GetLog(LPCSTR szFileName, uint uiFlags, const TCHAR* szTitleString)
	{
		wchar_t buf[MAX_PATH];
		MultiByteToWideChar(CP_UTF8, 0, szFileName, -1, buf, MAX_PATH);
		return GetLog(buf, uiFlags, szTitleString);
	}

	bool DeleteLog(FILogFile* pLog)
	{
		for(std::map<std::wstring, HostLogFile*>::iterator it = m_logs.begin(); it != m_logs.end(); ++it)
		{
			if(it->second == pLog)
			{
				delete it->second;
				m_logs.erase(it);
				return true;
			}
		}
		return false;
	}

	bool DeleteLog(LPCWSTR wszFileName)
	{
		std::wstring key = wszFileName;
		std::transform(key.begin(), key.end(), key.begin(), towlower);
		std::map<std::wstring, HostLogFile*>::iterator it = m_logs.find(key);
		if(it == m_logs.end())
			return false;
		delete it->second;
		m_logs.erase(it);
		return true;
	}

	bool IsLoggingEnabled(void) { return m_bEnabled; }

	void FlushAll()
	{
		for(std::map<std::wstring, HostLogFile*>::iterator it = m_logs.begin(); it != m_logs.end(); ++it)
			it->second->Flush();
	}

	bool m_bEnabled;
	std::wstring m_dir;
	std::map<std::wstring, HostLogFile*> m_logs;
};

static HostLogFileMgr s_logMgr;

extern "C" __declspec(dllexport) FILogFileMgr& GetLogFileMgr()
{
	return s_logMgr;
}

extern "C" __declspec(dllexport) FILogFileMgr* PeekLogFileMgr()
{
	return &s_logMgr;
}

static std::string s_strGameDir;

class HostFileSystem : public FIFileSystem
{
public:
	FIFile* Create(const char* szFileName, FIFile::OpenMode eOpenMode, dword, uint) { return HostCreateDiskFile(szFileName, eOpenMode); }
	FIFile* Create(const wchar* wszFileName, FIFile::OpenMode eOpenMode, dword, uint) { return HostCreateDiskFile(wszFileName, eOpenMode); }
	FileErr Delete(const char* szFileName) { return DeleteFileA(szFileName) ? FILE_OK : FILE_NOTFOUND; }
	FileErr Delete(const wchar* wszFileName) { return DeleteFileW(wszFileName) ? FILE_OK : FILE_NOTFOUND; }
	FileErr ReadAll(const char*, byte**, size_t*, dword) { return FILE_NOTFOUND; }
	FileErr ReadAll(const wchar*, byte**, size_t*, dword) { return FILE_NOTFOUND; }
	FileErr ReadAll(const char*, byte**, size_t*, dword, FIFile::Allocator&) { return FILE_NOTFOUND; }
	FileErr ReadAll(const wchar*, byte**, size_t*, dword, FIFile::Allocator&) { return FILE_NOTFOUND; }
	bool Exist(const char* pszFileName)
	{
		if(GetFileAttributesA(pszFileName) != INVALID_FILE_ATTRIBUTES)
			return true;
		return GetFileAttributesA((s_strGameDir + "\\" + pszFileName).c_str()) != INVALID_FILE_ATTRIBUTES;
	}
	bool Exist(const wchar* pwszFileName) { return GetFileAttributesW(pwszFileName) != INVALID_FILE_ATTRIBUTES; }
	uint GetLength(const char*) { return 0; }
	uint GetLength(const wchar*) { return 0; }
	FFileTimestamp GetLastWriteTime(const char*) { return FFileTimestamp(); }
	bool IsFileCatalogEnabled() { return false; }
	FFileErrorHandler* GetErrorHandler() { return NULL; }
};

static HostFileSystem s_fileSystem;

extern "C" __declspec(dllexport) FIFileSystem* GetFileSystemMgr()
{
	return &s_fileSystem;
}

void HostExportsInit(const char* szGameDir, const char* szLogDir, bool bFlushLogs)
{
	s_bFlushLogs = bFlushLogs;
	const char* szMode = getenv("HOST_SBA");
	if(szMode && *szMode)
	{
		s_iSBAMode = 1;
		s_iSBAFill = atoi(szMode) & 0xff;
		s_hSBAHeap = HeapCreate(0, 0, 0);
	}
	s_strGameDir = szGameDir;
	wchar_t buf[MAX_PATH];
	MultiByteToWideChar(CP_UTF8, 0, szLogDir, -1, buf, MAX_PATH);
	s_logMgr.m_dir = buf;
	if(!s_logMgr.m_dir.empty() && s_logMgr.m_dir[s_logMgr.m_dir.size() - 1] != L'\\')
		s_logMgr.m_dir += L"\\";
	CreateDirectoryW(s_logMgr.m_dir.c_str(), NULL);
}

void HostExportsFlushLogs()
{
	s_logMgr.FlushAll();
}
