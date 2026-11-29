#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <intrin.h>

#include "HostMemHook.h"

void HLog(const char* szFormat, ...);

typedef void* (__cdecl* MallocFn)(size_t);
typedef void* (__cdecl* AlignedMallocFn)(size_t, size_t);
typedef LPVOID (WINAPI* HeapAllocFn)(HANDLE, DWORD, SIZE_T);

static MallocFn s_pfnMalloc = NULL;
static MallocFn s_pfnMallocCrt = NULL;
static AlignedMallocFn s_pfnAlignedMalloc = NULL;
static HeapAllocFn s_pfnHeapAlloc = NULL;

static bool s_bFill = false;
static int s_iFill = 0;
static int s_iFillAlt = 0;
static unsigned int s_uiFrom = 0;
static unsigned int s_uiTo = 0xffffffff;
static unsigned int s_uiTrace = 0;
static unsigned int s_uiPad = 0;
static unsigned int s_uiIdx = 0;
static unsigned int s_uiOffFrom = 0;
static unsigned int s_uiOffTo = 0;
static volatile LONG s_lCount = 0;
static DWORD s_dwDllLo = 0;
static DWORD s_dwDllHi = 0;

static void Touch(void* p, size_t n, void** pRet)
{
	unsigned int uiIndex = (unsigned int)InterlockedIncrement(&s_lCount);
	if(!p)
		return;
	if(s_bFill)
	{
		if(s_uiIdx && uiIndex == s_uiIdx)
		{
			memset(p, s_iFillAlt, n);
			if(s_uiOffFrom < n)
				memset((char*)p + s_uiOffFrom, s_iFill, (s_uiOffTo < n ? s_uiOffTo : n) - s_uiOffFrom);
		}
		else
		{
			int iFill = (s_uiIdx || (uiIndex >= s_uiFrom && uiIndex < s_uiTo)) ? (s_uiIdx ? s_iFillAlt : s_iFill) : s_iFillAlt;
			memset(p, iFill, n);
		}
	}
	if(uiIndex == s_uiTrace)
	{
		char buf[2048];
		int len = _snprintf_s(buf, sizeof(buf), _TRUNCATE, "alloc %u size %u at %p ret %p stack:", uiIndex, (unsigned int)n, p, *pRet);
		DWORD* pStack = (DWORD*)pRet;
		for(int i = 1; i < 400 && len > 0 && len < (int)sizeof(buf) - 12; i++)
		{
			if(pStack[i] >= s_dwDllLo && pStack[i] < s_dwDllHi)
				len += _snprintf_s(buf + len, sizeof(buf) - len, _TRUNCATE, " %08x", pStack[i]);
		}
		HLog("%s\n", buf);
	}
}

static void* __cdecl HookMalloc(size_t n)
{
	void* p = s_pfnMalloc(n + s_uiPad);
	Touch(p, n, (void**)_AddressOfReturnAddress());
	return p;
}

static void* __cdecl HookMallocCrt(size_t n)
{
	void* p = s_pfnMallocCrt(n + s_uiPad);
	Touch(p, n, (void**)_AddressOfReturnAddress());
	return p;
}

static void* __cdecl HookAlignedMalloc(size_t n, size_t a)
{
	void* p = s_pfnAlignedMalloc(n + s_uiPad, a);
	Touch(p, n, (void**)_AddressOfReturnAddress());
	return p;
}

static LPVOID WINAPI HookHeapAlloc(HANDLE h, DWORD dwFlags, SIZE_T n)
{
	LPVOID p = s_pfnHeapAlloc(h, dwFlags, n + s_uiPad);
	if(dwFlags & HEAP_ZERO_MEMORY)
		InterlockedIncrement(&s_lCount);
	else
		Touch(p, n, (void**)_AddressOfReturnAddress());
	return p;
}

static void* Patch(HMODULE hModule, const char* szDll, const char* szFunc, void* pNew)
{
	BYTE* pBase = (BYTE*)hModule;
	IMAGE_DOS_HEADER* pDos = (IMAGE_DOS_HEADER*)pBase;
	IMAGE_NT_HEADERS* pNt = (IMAGE_NT_HEADERS*)(pBase + pDos->e_lfanew);
	IMAGE_DATA_DIRECTORY& kDir = pNt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
	IMAGE_IMPORT_DESCRIPTOR* pImport = (IMAGE_IMPORT_DESCRIPTOR*)(pBase + kDir.VirtualAddress);
	for(; pImport->Name; pImport++)
	{
		if(_stricmp((const char*)(pBase + pImport->Name), szDll) != 0)
			continue;
		IMAGE_THUNK_DATA* pOrig = (IMAGE_THUNK_DATA*)(pBase + pImport->OriginalFirstThunk);
		IMAGE_THUNK_DATA* pThunk = (IMAGE_THUNK_DATA*)(pBase + pImport->FirstThunk);
		for(; pOrig->u1.AddressOfData; pOrig++, pThunk++)
		{
			if(IMAGE_SNAP_BY_ORDINAL(pOrig->u1.Ordinal))
				continue;
			IMAGE_IMPORT_BY_NAME* pName = (IMAGE_IMPORT_BY_NAME*)(pBase + pOrig->u1.AddressOfData);
			if(strcmp((const char*)pName->Name, szFunc) != 0)
				continue;
			DWORD dwOld = 0;
			VirtualProtect(&pThunk->u1.Function, sizeof(pThunk->u1.Function), PAGE_READWRITE, &dwOld);
			void* pOld = (void*)pThunk->u1.Function;
			pThunk->u1.Function = (DWORD)pNew;
			VirtualProtect(&pThunk->u1.Function, sizeof(pThunk->u1.Function), dwOld, &dwOld);
			return pOld;
		}
	}
	return NULL;
}

static unsigned int EnvUInt(const char* szName, unsigned int uiDefault)
{
	const char* sz = getenv(szName);
	if(!sz || !*sz)
		return uiDefault;
	return (unsigned int)strtoul(sz, NULL, 0);
}

void HostMemHookInstall(HMODULE hModule)
{
	const char* szFill = getenv("HOST_FILL");
	s_uiTrace = EnvUInt("HOST_FILL_TRACE", 0);
	s_uiPad = EnvUInt("HOST_PAD", 0);
	if(szFill && *szFill)
	{
		s_bFill = true;
		s_iFill = (int)(strtoul(szFill, NULL, 0) & 0xff);
		s_iFillAlt = (int)(EnvUInt("HOST_FILL_ALT", s_iFill) & 0xff);
		s_uiFrom = EnvUInt("HOST_FILL_FROM", 0);
		s_uiTo = EnvUInt("HOST_FILL_TO", 0xffffffff);
		s_uiIdx = EnvUInt("HOST_FILL_IDX", 0);
		s_uiOffFrom = EnvUInt("HOST_FILL_OFF_FROM", 0);
		s_uiOffTo = EnvUInt("HOST_FILL_OFF_TO", 0xffffffff);
	}
	if(!s_bFill && !s_uiTrace && !s_uiPad)
		return;
	IMAGE_NT_HEADERS* pNt = (IMAGE_NT_HEADERS*)((BYTE*)hModule + ((IMAGE_DOS_HEADER*)hModule)->e_lfanew);
	s_dwDllLo = (DWORD)hModule + pNt->OptionalHeader.BaseOfCode;
	s_dwDllHi = s_dwDllLo + pNt->OptionalHeader.SizeOfCode;
	s_pfnMalloc = (MallocFn)Patch(hModule, "MSVCR90.dll", "malloc", (void*)HookMalloc);
	s_pfnMallocCrt = (MallocFn)Patch(hModule, "MSVCR90.dll", "_malloc_crt", (void*)HookMallocCrt);
	s_pfnAlignedMalloc = (AlignedMallocFn)Patch(hModule, "MSVCR90.dll", "_aligned_malloc", (void*)HookAlignedMalloc);
	s_pfnHeapAlloc = (HeapAllocFn)Patch(hModule, "KERNEL32.dll", "HeapAlloc", (void*)HookHeapAlloc);
	HLog("memhook fill=%d %02x alt %02x from %u to %u trace %u pad %u: malloc %p crt %p aligned %p heap %p\n", s_bFill ? 1 : 0, s_iFill, s_iFillAlt,
	     s_uiFrom, s_uiTo, s_uiTrace, s_uiPad, s_pfnMalloc, s_pfnMallocCrt, s_pfnAlignedMalloc, s_pfnHeapAlloc);
}

unsigned int HostMemHookCount()
{
	return (unsigned int)s_lCount;
}
