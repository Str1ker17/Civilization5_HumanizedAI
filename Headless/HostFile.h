#pragma once

FIFile* HostCreateDiskFile(const char* szFileName, FIFile::OpenMode eMode);
FIFile* HostCreateDiskFile(const wchar_t* wszFileName, FIFile::OpenMode eMode);
