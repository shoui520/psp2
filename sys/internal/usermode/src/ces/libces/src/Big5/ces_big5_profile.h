#ifndef _CES_BIG5_PROFILE_H
#define _CES_BIG5_PROFILE_H

#include <stdint.h>
#include "../MBCS/ces_mbcs_profile.h"
#include "../SBCS/ces_sbcs_profile.h"
#include "../DBCS/DBCS.h"

struct SceCesBig5UcsProfile;

typedef int _sceCesBig5UcsFunc(const struct SceCesBig5UcsProfile *prof, uint8_t high, uint8_t low,
			       uint32_t *ucs4);
typedef uint32_t _sceCesBig5CodeFromUcsFunc(const struct SceCesBig5UcsProfile *prof, uint32_t ucs4);

typedef struct SceCesBig5UcsProfile {
	uint32_t cef_type;
	uint32_t types;
	_sceCesMbcsToUcs4Func *mbcs_to_ucs4;
	_sceCesUcs4ToMbcsFunc *ucs4_to_mbcs;
	const SceCesSbcsUcsProfile *Roma;
	_sceCesBig5UcsFunc *symbol_to_ucs4;
	_sceCesBig5UcsFunc *level1_to_ucs4;
	_sceCesBig5UcsFunc *level2_to_ucs4;
	_sceCesBig5UcsFunc *eten_to_ucs4;
	_sceCesBig5UcsFunc *uda1_to_ucs4;
	_sceCesBig5UcsFunc *uda2_to_ucs4;
	_sceCesBig5UcsFunc *uda3_to_ucs4;
	_sceCesBig5CodeFromUcsFunc *big5Code_from_ucs4;
} SceCesBig5UcsProfile;

extern const uint16_t cesBig5SymbolToUcsTbl[0x198];
extern const uint16_t cesBig5SymbolSearchIdx[101];
extern const uint16_t cesBig5Level1ToUcsTbl[0x1519];
extern const uint16_t cesBig5Level2ToUcsTbl[0x1de4];
extern const int16_t cesBig5HanziPageOff[82];
extern const uint16_t cesBig5HanziSearchIdx[2769];
extern const CesUcsDbcDB_t cesBig5HanziFallbackDb[12];
extern const uint16_t cesBig5EtenToUcsTbl[0x29];

SceCesBig5UcsProfile *sceCesUcsProfileInitBig5Cp950(SceCesBig5UcsProfile *prof);

uint16_t _sceCesBig5GetIndex(uint16_t big5Code);
uint16_t _sceCesBig5GetIndexCode(int index);

int sceCesBig5ToUcs4(const SceCesBig5UcsProfile *prof, const uint8_t *big5Buf, uint32_t big5Max,
		     uint32_t *big5Size, uint32_t *ucs4);
int sceCesUcs4ToBig5(uint32_t ucs4, const SceCesBig5UcsProfile *prof, uint8_t *big5Buf,
		     uint32_t big5Max, uint32_t *big5Size);
int sceCesBig5ToUtf8(const SceCesBig5UcsProfile *prof, const uint8_t *big5Buf, uint32_t big5Max,
		     uint32_t *big5Size, uint8_t *utf8Buf, uint32_t utf8Max, uint32_t *utf8Size);

int _sceCesBig5Symbol_ToUcs4(const SceCesBig5UcsProfile *prof, uint8_t high, uint8_t low,
			     uint32_t *ucs4);
const uint16_t *_sceCesBig5Symbol_GetTbl(int *count);
uint32_t _sceCesBig5Symbol_FromUcs4(const SceCesBig5UcsProfile *prof, uint32_t ucs4);

int _sceCesBig5Level1_ToUcs4(const SceCesBig5UcsProfile *prof, uint8_t high, uint8_t low,
			     uint32_t *ucs4);
const uint16_t *_sceCesBig5Level1_GetTbl(int *count);

int _sceCesBig5Level2_ToUcs4(const SceCesBig5UcsProfile *prof, uint8_t high, uint8_t low,
			     uint32_t *ucs4);
const uint16_t *_sceCesBig5Level2_GetTbl(int *count);

uint32_t _sceCesBig5Hanzi_FromUcs4(const SceCesBig5UcsProfile *prof, uint32_t ucs4);

int _sceCesBig5Eten_ToUcs4(const SceCesBig5UcsProfile *prof, uint8_t high, uint8_t low,
			   uint32_t *ucs4);
uint32_t _sceCesBig5EtenSymbol_FromUcs4(const SceCesBig5UcsProfile *prof, uint32_t ucs4);
uint32_t _sceCesBig5EtenHanzi_FromUcs4(const SceCesBig5UcsProfile *prof, uint32_t ucs4);

#endif /* _CES_BIG5_PROFILE_H */
