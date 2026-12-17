#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "../UCS/ces_ucs.h"
#include "ces_big5_profile.h"

int sceCesBig5ToUtf8(const SceCesBig5UcsProfile *prof, const uint8_t *big5Buf, uint32_t big5Max,
		     uint32_t *big5Size, uint8_t *utf8Buf, uint32_t utf8Max, uint32_t *utf8Size)
{
	uint32_t ucs4;
	int ret;

	ret = sceCesBig5ToUcs4(prof, big5Buf, big5Max, big5Size, &ucs4);
	if (ret == SCE_CES_OK)
		return sceCesUcs4ToUtf8(ucs4, utf8Buf, utf8Max, utf8Size);
	if (utf8Size != NULL)
		*utf8Size = 0;
	return ret;
}
