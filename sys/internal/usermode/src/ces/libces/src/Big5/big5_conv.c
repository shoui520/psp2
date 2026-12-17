#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "../DBCS/DBCS.h"
#include "ces_big5_profile.h"

int _sceCesBig5Symbol_ToUcs4(const SceCesBig5UcsProfile *prof, uint8_t high, uint8_t low,
			     uint32_t *ucs4)
{
	int col = (low <= 0x7e) ? (low - 0x40) : (low - 0x62);
	uint32_t idx = (uint32_t)(col + 157 * high - 0x62bd);
	if (idx < 0x198) {
		*ucs4 = cesBig5SymbolToUcsTbl[idx];
		return SCE_CES_OK;
	}
	if (low <= 0xe0 && (prof->types & 0x4000) != 0) {
		*ucs4 = (low == 0xe0) ? 0x2421 : (uint32_t)(low + 0x2340);
		return SCE_CES_OK;
	}
	if (low == 0xe1 && (prof->types & 0x2000) != 0) {
		*ucs4 = 0x20ac;
		return SCE_CES_OK;
	}
	*ucs4 = 0;
	return SCE_CES_ERROR_UNASSIGNED_CODE;
}

__attribute__((noinline)) const uint16_t *_sceCesBig5Symbol_GetTbl(int *count)
{
	*count = 0x198;
	return cesBig5SymbolToUcsTbl;
}

uint32_t _sceCesBig5Symbol_FromUcs4(const SceCesBig5UcsProfile *prof, uint32_t ucs4)
{
	uint32_t hi = ucs4 >> 8;
	int off;
	(void)prof;

	if (hi <= 0x1f) {
		if (hi == 0)
			off = 0;
		else if (hi == 2)
			off = 6;
		else if (hi == 3)
			off = 9;
		else
			return 0;
	} else if (hi <= 0x33) {
		switch (hi) {
		case 0x20: off = 11; break;
		case 0x21: off = 20; break;
		case 0x22: off = 25; break;
		case 0x25: off = 33; break;
		case 0x26: off = 40; break;
		case 0x30: off = 43; break;
		case 0x31: off = 56; break;
		case 0x32: off = 59; break;
		case 0x33: off = 61; break;
		default:
			return 0;
		}
	} else if (hi == 0xfe) {
		off = 64;
	} else if (hi == 0xff) {
		off = 84;
	} else {
		return 0;
	}

	int count = 0;
	const uint16_t *tbl = _sceCesBig5Symbol_GetTbl(&count);
	int baseIdx = _sceCesBig5GetIndex(0xa140);
	int found = _sceCesUcsArray_search(tbl, baseIdx, baseIdx + count,
					   &cesBig5SymbolSearchIdx[off], ucs4);
	if (found > 0)
		return _sceCesBig5GetIndexCode(found);
	return 0;
}

int _sceCesBig5Level1_ToUcs4(const SceCesBig5UcsProfile *prof, uint8_t high, uint8_t low,
			     uint32_t *ucs4)
{
	int col = (low <= 0x7e) ? (low - 0x40) : (low - 0x62);
	uint32_t idx = (uint32_t)(col + 157 * high - 0x6494);
	(void)prof;
	if (idx >= 0x1519) {
		*ucs4 = 0;
		return SCE_CES_ERROR_UNASSIGNED_CODE;
	}
	*ucs4 = cesBig5Level1ToUcsTbl[idx];
	return SCE_CES_OK;
}

__attribute__((noinline)) const uint16_t *_sceCesBig5Level1_GetTbl(int *count)
{
	*count = 0x1519;
	return cesBig5Level1ToUcsTbl;
}

int _sceCesBig5Level2_ToUcs4(const SceCesBig5UcsProfile *prof, uint8_t high, uint8_t low,
			     uint32_t *ucs4)
{
	int col = (low <= 0x7e) ? (low - 0x40) : (low - 0x62);
	uint32_t idx = (uint32_t)(col + 157 * high - 0x7b45);
	(void)prof;
	if (idx >= 0x1de4) {
		*ucs4 = 0;
		return SCE_CES_ERROR_UNASSIGNED_CODE;
	}
	*ucs4 = cesBig5Level2ToUcsTbl[idx];
	return SCE_CES_OK;
}

__attribute__((noinline)) const uint16_t *_sceCesBig5Level2_GetTbl(int *count)
{
	*count = 0x1de4;
	return cesBig5Level2ToUcsTbl;
}

uint32_t _sceCesBig5Hanzi_FromUcs4(const SceCesBig5UcsProfile *prof, uint32_t ucs4)
{
	(void)prof;
	if (ucs4 < 0x4e00 || ucs4 > 0x9fff) {
		if (ucs4 == 0xfa0c)
			return 0xc94a;
		if (ucs4 == 0xfa0d)
			return 0xddfc;
		return 0;
	}

	const uint16_t *searchIdx = &cesBig5HanziSearchIdx[cesBig5HanziPageOff[(ucs4 - 0x4e00) >> 8]];
	int count = 0;
	const uint16_t *tbl = _sceCesBig5Level1_GetTbl(&count);
	int baseIdx = _sceCesBig5GetIndex(0xa440);
	int found = _sceCesUcsArray_search(tbl, baseIdx, baseIdx + count, searchIdx, ucs4);
	if (found < 0) {
		tbl = _sceCesBig5Level2_GetTbl(&count);
		baseIdx = _sceCesBig5GetIndex(0xc940);
		found = _sceCesUcsArray_search(tbl, baseIdx, baseIdx + count, searchIdx, ucs4);
	}
	if (found > 0)
		return _sceCesBig5GetIndexCode(found);
	return _sceCesUcsDbcDB_getDbc(cesBig5HanziFallbackDb, CES_DB_LAST(cesBig5HanziFallbackDb), ucs4);
}

int _sceCesBig5Eten_ToUcs4(const SceCesBig5UcsProfile *prof, uint8_t high, uint8_t low,
			   uint32_t *ucs4)
{
	int col = (low <= 0x7e) ? (low - 0x40) : (low - 0x62);
	uint32_t idx = (uint32_t)(col + 157 * high - 0x9929);
	(void)prof;
	if (idx >= 0x29) {
		*ucs4 = 0;
		return SCE_CES_ERROR_UNASSIGNED_CODE;
	}
	*ucs4 = cesBig5EtenToUcsTbl[idx];
	return SCE_CES_OK;
}

uint32_t _sceCesBig5EtenSymbol_FromUcs4(const SceCesBig5UcsProfile *prof, uint32_t ucs4)
{
	uint32_t i;
	(void)prof;
	for (i = 7; i < 0x29; ++i) {
		if (cesBig5EtenToUcsTbl[i] == ucs4)
			return i + 0xf9d6;
	}
	return 0;
}

uint32_t _sceCesBig5EtenHanzi_FromUcs4(const SceCesBig5UcsProfile *prof, uint32_t ucs4)
{
	uint32_t i;
	(void)prof;
	for (i = 0; i < 7; ++i) {
		if (cesBig5EtenToUcsTbl[i] == ucs4)
			return i + 0xf9d6;
	}
	return 0;
}
