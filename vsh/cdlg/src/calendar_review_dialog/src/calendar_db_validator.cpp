/*
 * Sony CalendarCore DB string and blob length validation helpers
 * (0x810bb7ac..0x810bbe0e).
 */
#include <std/string.h>

#include "calendar_db_types.h"
#define CAL_CORE_CONST_NO_EXTRA_STRS
#include "cal_core_const.h"

const char *CalValidateStrLen(const char *str, size_t maxLen)
{
	if (str == NULL)
		return NULL;
	if (sce_paf_strlen(str) > maxLen)
		return NULL;
	return str;
}

const void *CalValidateBlobLen(const void *ptr, uint32_t len, uint32_t maxLen)
{
	if (ptr == NULL)
		return NULL;
	if (len > maxLen)
		return NULL;
	return ptr;
}
