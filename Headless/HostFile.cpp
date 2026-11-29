#include "CvGameCoreDLLUtil_Win32Headers.h"
#include <stdio.h>
#include <string>

#include <FireWorks/FFireTypes.h>
#include <FireWorks/FIFile.h>

#include "HostFile.h"

namespace
{

class HostDiskFile : public FIFile
{
public:
	HostDiskFile() : m_pFile(NULL), m_uiLength(0) {}
	~HostDiskFile() { Close(); }

	FileErr Open(const char* szFileName, OpenMode eOpenMode, dword, uint)
	{
		wchar_t buf[MAX_PATH];
		if(!MultiByteToWideChar(CP_UTF8, 0, szFileName, -1, buf, MAX_PATH))
			return FILE_BADNAME;
		return Open(buf, eOpenMode, 0, 0);
	}
	FileErr Open(const wchar* wszFileName, OpenMode eOpenMode, dword, uint)
	{
		Close();
		const wchar_t* wszMode = (eOpenMode == modeRead) ? L"rb" : (eOpenMode == modeWrite) ? L"wb" : L"r+b";
		if(_wfopen_s(&m_pFile, wszFileName, wszMode) != 0 || !m_pFile)
		{
			m_pFile = NULL;
			return FILE_NOTFOUND;
		}
		m_strName = wszFileName;
		fseek(m_pFile, 0, SEEK_END);
		m_uiLength = (uint)ftell(m_pFile);
		fseek(m_pFile, 0, SEEK_SET);
		return FILE_OK;
	}
	FileErr Close(void)
	{
		if(m_pFile)
			fclose(m_pFile);
		m_pFile = NULL;
		return FILE_OK;
	}
	const wchar_t* GetFileName() { return m_strName.c_str(); }
	byte* GetViewCaret(void) const { return NULL; }
	byte* GetViewEnd(void) const { return NULL; }
	byte* GetViewPtr(void) const { return NULL; }
	uint GetLength(void) const { return m_uiLength; }
	void SetLength(uint) {}
	bool IsOpen(void) const { return m_pFile != NULL; }
	bool IsMapped(void) const { return false; }
	uint Seek(long lOffset, SeekMode eOrigin)
	{
		if(!m_pFile)
			return 0;
		fseek(m_pFile, lOffset, eOrigin == begin ? SEEK_SET : eOrigin == current ? SEEK_CUR : SEEK_END);
		return (uint)ftell(m_pFile);
	}
	uint SeekToBegin() { return Seek(0, begin); }
	uint SeekToEnd() { return Seek(0, end); }
	uint GetPosition() { return m_pFile ? (uint)ftell(m_pFile) : 0; }
	void Rewind(void) { Seek(0, begin); }
	bool IsEOF(void) { return !m_pFile || feof(m_pFile) != 0; }
	uint Read(void* pData, uint size) { return m_pFile ? (uint)fread(pData, 1, size, m_pFile) : 0; }
	uint Write(const void* pData, uint size)
	{
		if(!m_pFile)
			return 0;
		uint n = (uint)fwrite(pData, 1, size, m_pFile);
		uint uiPos = (uint)ftell(m_pFile);
		if(uiPos > m_uiLength)
			m_uiLength = uiPos;
		return n;
	}
	uint Flush(void) { return m_pFile ? (uint)fflush(m_pFile) : 0; }

private:
	FILE* m_pFile;
	uint m_uiLength;
	std::wstring m_strName;
};

}

FIFile* HostCreateDiskFile(const char* szFileName, FIFile::OpenMode eMode)
{
	if(!szFileName)
		return new HostDiskFile();
	HostDiskFile* pFile = new HostDiskFile();
	if(pFile->Open(szFileName, eMode, 0, 0) != FILE_OK)
	{
		delete pFile;
		return NULL;
	}
	return pFile;
}

FIFile* HostCreateDiskFile(const wchar_t* wszFileName, FIFile::OpenMode eMode)
{
	if(!wszFileName)
		return new HostDiskFile();
	HostDiskFile* pFile = new HostDiskFile();
	if(pFile->Open(wszFileName, eMode, 0, 0) != FILE_OK)
	{
		delete pFile;
		return NULL;
	}
	return pFile;
}
