#pragma once

#if !defined(_SECURE_SCL)
#define _SECURE_SCL 0
#endif
#if !defined(_HAS_ITERATOR_DEBUGGING)
#define _HAS_ITERATOR_DEBUGGING 0
#endif

#include "CvGameCoreDLLUtil_Win32Headers.h"
#include <MMSystem.h>

#include <algorithm>
#include <vector>
#include <list>
#include <math.h>
#include <tchar.h>
#include <assert.h>
#include <map>
#include <hash_map>
#include <limits>
#include <unordered_set>
#include <string>
#include <stdio.h>
#include <stdlib.h>
#include <float.h>

#define DllExport __declspec(dllexport)
#define STDEXT stdext
#define MAX(a, b) std::max(a, b)
#define MIN(a, b) std::min(a, b)

#include <FireWorks/FDefNew.h>
#include <FireWorks/FFireTypes.h>
#include <FireWorks/FAssert.h>
#include <Fireworks/FILogFile.h>
#include <Fireworks/FFreeListArrayBase.h>
#include <Fireworks/FDataStream.h>
#include <Fireworks/FFreeListTrashArray.h>
#include <Fireworks/FVariableSystem.h>
#include <FireWorks/FAStarNode.h>
#include <Fireworks/Win32/FKBInputDevice.h>
#include <Fireworks/FFastList.h>

#include "lua.hpp"

#include "CvGameDatabase.h"
#include "CvGameCoreDLLUtil.h"
#include "CvPoint.h"
#include "CvDefines.h"
#include "CvGameCoreEnums.h"
#include "CvStructs.h"
#include "ICvDLLUtility.h"
#include "ICvDllUserInterface.h"
#include "ICvDLLScriptSystem.h"
#include "ICvDLLDatabaseUtility.h"

#include "LuaExposures.h"
#include "CvLocalization.h"
