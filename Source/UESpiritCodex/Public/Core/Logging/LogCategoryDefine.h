#pragma once

#include "Containers/StringConv.h"
#include "Logging/LogMacros.h"
#include "Misc/DateTime.h"

UESPIRITCODEX_API DECLARE_LOG_CATEGORY_EXTERN(LogSCCoop, Log, All);
UESPIRITCODEX_API DECLARE_LOG_CATEGORY_EXTERN(LogSCGM, Log, All);

#define SC_LOG(Category, Level, Format, ...) \
	UE_LOG(Category, Level, TEXT("\t[Time:%-24.24s] [Func:%-80.80s] [Line:%-5d] ") Format, \
		*FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M:%S.%s")), \
		UTF8_TO_TCHAR(__FUNCTION__), __LINE__ __VA_OPT__(,) __VA_ARGS__)
