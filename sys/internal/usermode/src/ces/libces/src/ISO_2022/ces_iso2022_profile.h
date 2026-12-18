#ifndef _CES_ISO2022_PROFILE_H
#define _CES_ISO2022_PROFILE_H

#include <stdint.h>
#include "ces_iso2022.h"

typedef struct SceCesIso2022UcsProfile {
	int cef_type;
	int types;
	int (*iso2022_to_ucs4)(const struct SceCesMbcsUcsContext *ctx, uint32_t csType,
			      uint32_t code, uint32_t *ucs4);
	int (*ucs4_to_iso2022)(uint32_t ucs4, struct SceCesMbcsUcsContext *ctx, uint8_t *dstBuf,
			      uint32_t dstMax, uint32_t *dstSize);
	const SceCesJisIso2022Profile *iso2022Profile;
} SceCesIso2022UcsProfile;

#endif /* _CES_ISO2022_PROFILE_H */
