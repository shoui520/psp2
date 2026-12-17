#ifndef _CES_KS_PROFILE_H
#define _CES_KS_PROFILE_H

#include <stdint.h>
#include "../MBCS/ces_mbcs_profile.h"
#include "../SBCS/ces_sbcs_profile.h"

struct SceCesKsUcsProfile;

typedef int _sceCesKsUcsFunc(const struct SceCesKsUcsProfile *prof, uint32_t ksc, uint32_t *ucs4);
typedef uint16_t _sceCesKsCodeFromUcsFunc(const struct SceCesKsUcsProfile *prof, uint32_t ucs4);

#define CES_KS_TYPE_EUC_KR	0x2480

typedef struct SceCesKsUcsProfile {
	uint32_t cef_type;
	uint32_t types;
	_sceCesMbcsToUcs4Func *mbcs_to_ucs4;
	_sceCesUcs4ToMbcsFunc *ucs4_to_mbcs;
	const SceCesSbcsUcsProfile *Roma;
	_sceCesKsUcsFunc *symbol_to_ucs4;
	_sceCesKsUcsFunc *uhc1_to_ucs4;
	_sceCesKsUcsFunc *uhc2_to_ucs4;
	_sceCesKsCodeFromUcsFunc *ksCode_from_ucs4;
	_sceCesKsCodeFromUcsFunc *uhc_from_ucs4;
} SceCesKsUcsProfile, SceCesEucKrUcsProfile;

SceCesEucKrUcsProfile *sceCesUcsProfileInitEucKr(SceCesEucKrUcsProfile *prof);

int _sceCesKsToUcs4(const SceCesKsUcsProfile *prof, const uint8_t *ksBuf, uint32_t ksMax,
		    uint32_t *ksSize, uint32_t *ucs4);
int sceCesKsToUcs4(const SceCesKsUcsProfile *prof, const uint8_t *ksBuf, uint32_t ksMax,
		   uint32_t *ksSize, uint32_t *ucs4);
int sceCesUcs4ToKs(uint32_t ucs4, const SceCesKsUcsProfile *prof, uint8_t *ksBuf,
		   uint32_t ksMax, uint32_t *ksSize);
int sceCesKsToUtf8(const SceCesKsUcsProfile *prof, const uint8_t *ksBuf, uint32_t ksMax,
		   uint32_t *ksSize, uint8_t *utf8Buf, uint32_t utf8Max, uint32_t *utf8Size);

int sceCesEucKrToUcs4(const SceCesEucKrUcsProfile *prof, const uint8_t *eucBuf, uint32_t eucMax,
		      uint32_t *eucSize, uint32_t *ucs4);
int sceCesUcs4ToEucKr(uint32_t ucs4, const SceCesEucKrUcsProfile *prof, uint8_t *eucBuf,
		      uint32_t eucMax, uint32_t *eucSize);
int sceCesEucKrToUtf8(const SceCesEucKrUcsProfile *prof, const uint8_t *eucBuf, uint32_t eucMax,
		      uint32_t *eucSize, uint8_t *utf8Buf, uint32_t utf8Max, uint32_t *utf8Size);

int _sceCesKsSymbol_ToUcs4(const SceCesKsUcsProfile *prof, uint32_t ksc, uint32_t *ucs4);
uint16_t _sceCesKsSymbol_FromUcs4(const SceCesKsUcsProfile *prof, uint32_t ucs4);
int _sceCesKsHangul_ToUcs4(const SceCesKsUcsProfile *prof, uint32_t ksc, uint32_t *ucs4);
uint16_t _sceCesKsHangul_FromUcs4(const SceCesKsUcsProfile *prof, uint32_t ucs4);
uint16_t _sceCesKsHanja_FromUcs4(const SceCesKsUcsProfile *prof, uint32_t ucs4);
int _sceCesKsHanja_ToUcs4(const SceCesKsUcsProfile *prof, uint32_t ksc, uint32_t *ucs4);

#endif /* _CES_KS_PROFILE_H */
