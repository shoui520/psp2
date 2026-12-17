#ifndef EMAIL_ICU_CSTRING_H
#define EMAIL_ICU_CSTRING_H

#include "unicode/utypes.h"
#include "../../IbisMailEngine/PRXMain.h"

#define uprv_strlen(str) email_strlen(str)
#define uprv_strcmp(lhs, rhs) email_strcmp((lhs), (rhs))
#define uprv_strncmp(lhs, rhs, len) email_strncmp((lhs), (rhs), (len))
#define uprv_strncpy(dst, src, len) email_strncpy((dst), (src), (len))
#define uprv_stricmp(lhs, rhs) email_strcasecmp((lhs), (rhs))
#define uprv_strnicmp(lhs, rhs, len) email_strncasecmp((lhs), (rhs), (len))

#endif
