#ifndef AUTH_RESET_FAT_COMPAT_H
#define AUTH_RESET_FAT_COMPAT_H

#include "../fsutil/fat_format_user_compat.h"

#undef SCE_DBG_PRINTF_LEVEL
#define SCE_DBG_PRINTF_LEVEL(level, flag, line, ...) \
	((void)(level), (void)(flag), (void)(line), sceClibPrintf(__VA_ARGS__))

#undef SCE_DBG_PRINTF_LEVEL_FUNC
#define SCE_DBG_PRINTF_LEVEL_FUNC(level, flag, line, func, ...) \
	((void)(level), (void)(flag), (void)(line), (void)(func), sceClibPrintf(__VA_ARGS__))

#endif /* AUTH_RESET_FAT_COMPAT_H */
