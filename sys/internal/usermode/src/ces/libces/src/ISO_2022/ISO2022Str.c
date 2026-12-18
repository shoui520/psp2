#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "../MBCS/ces_mbcs_context.h"
#include "ces_iso2022_profile.h"

static uint32_t get_0code(const void *buf)
{
	(void)buf;
	return 0;
}

static uint32_t get_uint8code(const void *buf)
{
	return *(const uint8_t *)buf;
}

static uint32_t get_uint16code(const void *buf)
{
	return *(const uint16_t *)buf;
}

static uint32_t get_uint16swap(const void *buf)
{
	uint16_t code = *(const uint16_t *)buf;
	return (uint8_t)(code >> 8) | ((uint8_t)code << 8);
}

static uint32_t get_uint32code(const void *buf)
{
	return *(const uint32_t *)buf;
}

static uint32_t get_uint32swap(const void *buf)
{
	uint32_t code = *(const uint32_t *)buf;
	return (code >> 24 | ((uint32_t)(uint8_t)code << 24)) |
	       (((uint32_t)(uint8_t)(code >> 16) << 8) | ((uint32_t)(uint8_t)(code >> 8) << 16));
}

static uint32_t (*const getCodeFunc[])(const void *) = {
	get_0code, get_uint8code, get_uint16code, get_uint16swap, get_uint32code, get_uint32swap
};

int _sceCesIso2022StrGetCode(SceCesMbcsUcsContext *ces, const void *cesBuf, uint32_t cesMax,
			     uint32_t cesOctet, uint32_t *cesLen, uint32_t *csType,
			     uint32_t *iso2022code, uint32_t *iso2022Len)
{
	const SceCesIso2022UcsProfile *prof = (const SceCesIso2022UcsProfile *)ces->Profile;
	SceCesIso2022Context *iso2022 = (SceCesIso2022Context *)ces->Reserve;
	const SceCesIso2022Designation *cs = NULL;
	uint32_t (*getCode)(const void *) = getCodeFunc[cesOctet];
	uint32_t cesStep = (cesOctet & 6) != 0 ? (cesOctet & 6) : cesOctet;
	const uint8_t *start = cesBuf;
	const uint8_t *cursor = start;
	const uint8_t *escStart = start;
	uint32_t ctrlSeq = 0;
	uint32_t escCode = 0;
	uint32_t gRegister = 0;
	uint32_t code = 0;
	uint32_t codeCount = 0;
	int ret = SCE_CES_OK;
	int exhausted = 0;

	do {
		code = getCode(cursor);
		cursor += cesStep;

		if (ctrlSeq == 0 && code <= 0x1f) {
			if (code == 0x0e || code == 0x0f) {
				iso2022->gl = code == 0x0e;
				escStart = cursor;
				continue;
			}
			if (code == 0x1b) {
				const SceCesIso2022Designation *const *designation = prof->iso2022Profile->Designation;
				if (designation != NULL) {
					for (; *designation != NULL; ++designation) {
						const uint8_t *sequence = (*designation)->escSeq;
						const uint8_t *cmp = cursor - cesStep;
						uint32_t remaining = cesMax;
						while (*sequence != 0) {
							if ((remaining != 0 && --remaining == 0) ||
							    *sequence != getCode(cmp))
								break;
							++sequence;
							cmp += cesStep;
						}
						if (*sequence == 0) {
							cs = *designation;
							iso2022->G[cs->gRegister] = cs;
							cursor += (cmp - cursor) * cesStep;
							if (cesMax != 0)
								cesMax = remaining + 1;
							break;
						}
					}
					if (*designation != NULL) {
						escStart = cursor;
						continue;
					}
				}
				ctrlSeq = code;
				continue;
			}
			cs = iso2022->C[0];
		} else if (ctrlSeq == 0 && code <= 0x7f) {
			if (code == 0x20 || code == 0x7f) {
				codeCount = 1;
				break;
			}
			if ((uint8_t)iso2022->gl <= 3)
				cs = iso2022->G[iso2022->gl];
		} else if (ctrlSeq == 0 && code > 0xff) {
			cs = NULL;
			code = 0;
			break;
		} else if (ctrlSeq == 0 && (iso2022->type & 8) == 0) {
			ret = SCE_CES_ERROR_INVALID_ENCODE;
			break;
		} else if (ctrlSeq == 0 && code > 0x9f) {
			if ((uint8_t)iso2022->gr <= 3)
				cs = iso2022->G[iso2022->gr];
			if ((uint8_t)iso2022->gr > 3 || cs == NULL ||
			    ((cs->flags & 2) == 0 && (code == 0xa0 || code == 0xff))) {
				ret = SCE_CES_ERROR_ILLEGAL_CODE;
				codeCount = 1;
				break;
			}
			code &= 0x7f;
		} else if (ctrlSeq == 0 || (ctrlSeq == 0x1b && cs == NULL && escCode == 0 &&
					    code >= 0x40 && code <= 0x5f)) {
			if (ctrlSeq == 0x1b)
				code += 0x40;
			if (iso2022->C[1] == NULL) {
				ret = SCE_CES_ERROR_ILLEGAL_CODE;
				codeCount = 1;
				break;
			}
			switch (code) {
			case 0x8e:
			case 0x8f:
				if (iso2022code == NULL) {
					ret = SCE_CES_ERROR_INVALID_ENCODE;
					break;
				}
				cs = iso2022->G[code - 0x8c];
				ctrlSeq = code;
				continue;
			case 0x9a:
				continue;
			case 0x9b:
				ctrlSeq = code;
				continue;
			default:
				cs = iso2022->C[1];
				break;
			}
			if (ret != SCE_CES_OK)
				break;
		} else if (cs != NULL) {
			if (code > 0x7f) {
				if ((iso2022->type & 8) == 0) {
					ret = SCE_CES_ERROR_INVALID_ENCODE;
					break;
				}
				code &= 0x7f;
			}
		} else {
			if (code <= 0x1f || code >= 0x7f) {
				ret = code == 0 ? SCE_CES_ERROR_SRC_BUFFER_END : SCE_CES_ERROR_INVALID_ENCODE;
				break;
			}

			if (ctrlSeq == 0x1b && escCode != 0) {
				if (code <= 0x2f) {
					switch (escCode) {
					case 0x20: case 0x26: case 0x27:
						ret = SCE_CES_ERROR_INVALID_ENCODE;
						break;
					case 0x24:
						if (code >= 0x28 && code <= 0x2b)
							gRegister = code - 0x28;
						else if (code >= 0x2d)
							gRegister = code - 0x2c;
						break;
					case 0x25:
						if (code == 0x2f && gRegister == 0)
							gRegister = code;
						iso2022->activeCes = (uint8_t)code;
						break;
					}
					if (ret != SCE_CES_OK)
						break;
					continue;
				}
				if (escCode == 0x24)
					iso2022->G[gRegister] = NULL;
				if (escCode == 0x25 && code != 0x40) {
					cs = NULL;
					code = 0;
					break;
				}
				if (escCode == 0x26) {
					ctrlSeq = 0;
					escCode = 0;
					gRegister = 0;
					continue;
				}
				escCode = 0;
				gRegister = 0;
			} else if (ctrlSeq == 0x1b && code <= 0x2f) {
				escCode = code;
				if (iso2022code == NULL) {
					if (code != 0x23 && code != 0x25) {
						ret = SCE_CES_ERROR_INVALID_ENCODE;
						break;
					}
				} else if (code == 0x21 || code == 0x22) {
					iso2022->C[code - 0x21] = NULL;
				} else if (code == 0x23) {
					gRegister = 0;
				} else if (code >= 0x28 && code <= 0x2b) {
					iso2022->G[code - 0x28] = NULL;
				} else if (code >= 0x2d) {
					iso2022->G[code - 0x2c] = NULL;
				}
				continue;
			} else if (ctrlSeq == 0x9b && (escCode == 0 ? code <= 0x3f : code <= escCode)) {
				if (escCode == 0)
					escCode = code < 0x30 ? 0x2f : 0x3f;
				else if (code <= 0x2f)
					escCode = 0x2f;
				continue;
			} else if ((ctrlSeq == 0x1b && code <= 0x3f) ||
				   (ctrlSeq == 0x9b && code >= 0x40)) {
				if (csType != NULL)
					*csType = 0;
				*cesLen = (uint32_t)(cursor - start) / cesStep;
				*iso2022Len = (uint32_t)(cursor - escStart) / cesStep;
				if (iso2022code != NULL)
					*iso2022code = 0x1b;
				return SCE_CES_OK;
			} else if (ctrlSeq == 0x9b || (ctrlSeq == 0x1b && iso2022code == NULL)) {
				ret = SCE_CES_ERROR_INVALID_ENCODE;
				break;
			} else if (ctrlSeq == 0x1b) {
				switch (code) {
				case 0x6e: iso2022->gl = 2; break;
				case 0x6f: iso2022->gl = 3; break;
				case 0x7e: iso2022->gr = 1; break;
				case 0x7d: iso2022->gr = 2; break;
				case 0x7c: iso2022->gr = 3; break;
				}
			} else if (code <= 0x2f) {
				continue;
			}
			ctrlSeq = 0;
			escStart = cursor;
			continue;
		}

		if (cs == NULL || iso2022code == NULL) {
			if (cs == NULL)
				ret = SCE_CES_ERROR_ILLEGAL_CODE;
			code = 0;
			break;
		}

		codeCount = cs->byteLen;
		uint32_t minCode = (cs->flags & 2) != 0 ? 0x20 : 0x21;
		uint32_t maxCode = (cs->flags & 2) != 0 ? 0xff : 0xfe;
		for (uint32_t remaining = codeCount - 1; remaining != 0; --remaining) {
			if (cesMax != 0 && --cesMax == 0) {
				ret = SCE_CES_ERROR_SRC_BUFFER_END;
				break;
			}
			uint32_t nextCode = getCode(cursor);
			cursor += cesStep;
			if (nextCode >= 0x80)
				nextCode = (iso2022->type & 8) != 0 ? nextCode & 0x7f : 0;
			if (nextCode < minCode || nextCode > maxCode) {
				ret = SCE_CES_ERROR_INVALID_ENCODE;
				break;
			}
			code = (code << 8) | nextCode;
		}
		break;
	} while (!(exhausted = cesMax != 0 && --cesMax == 0));

	if (exhausted)
		ret = SCE_CES_ERROR_SRC_BUFFER_END;
	if (ret == SCE_CES_ERROR_INVALID_ENCODE || ret == SCE_CES_ERROR_SRC_BUFFER_END) {
		cs = NULL;
		code = 0;
		codeCount = 0;
	}
	if (csType != NULL)
		*csType = cs == NULL ? 0 : cs->csType;
	*cesLen = (uint32_t)(cursor - start) / cesStep;
	if (iso2022code != NULL)
		*iso2022code = code;
	*iso2022Len = iso2022code == NULL ? 0 : codeCount;
	return ret;
}

int _sceCesIso2022GetEnableEscapeCodes(SceCesMbcsUcsContext *ces, const void *cesStr,
				       uint32_t cesMax, uint32_t cesOctet, uint32_t *cesLen,
				       uint8_t *escBuf, uint32_t escMax, uint32_t *escLen)
{
	uint32_t codeN;
	uint32_t (*getCode)(const void *) = getCodeFunc[cesOctet];
	int ret = _sceCesIso2022StrGetCode(ces, cesStr, cesMax, cesOctet, cesLen, NULL, NULL, &codeN);

	if (ret != SCE_CES_OK || ces->escFilter != 0) {
		*escLen = 0;
		return ret;
	}
	if (escBuf == NULL) {
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else if (codeN > escMax) {
		ret = SCE_CES_ERROR_DST_BUFFER_END;
	} else {
		uint32_t step = (cesOctet & 6) != 0 ? cesOctet & 6 : cesOctet;
		const uint8_t *src = cesStr;
		src += step * (*cesLen - codeN);
		for (uint32_t n = 0; n < codeN; ++n, src += step)
			escBuf[n] = (uint8_t)getCode(src);
	}
	*escLen = codeN;
	return ret;
}

int _sceCesIso2022ToUcs4(SceCesMbcsUcsContext *ctx, const uint8_t *cesStr, uint32_t cesMax,
			 uint32_t *cesLen, uint32_t *ucs4, void *escBuf, uint32_t escMax,
			 uint32_t escOctet, uint32_t *ucs4Len)
{
	uint32_t codeN;
	uint32_t csType;
	uint32_t iso2022code;
	int ret = _sceCesIso2022StrGetCode(ctx, cesStr, cesMax, 1, cesLen, &csType, &iso2022code, &codeN);

	if (ret != SCE_CES_OK) {
		if (ucs4 != NULL)
			*ucs4 = ret == SCE_CES_ERROR_ILLEGAL_CODE ? iso2022code : 0;
		*ucs4Len = ret == SCE_CES_ERROR_ILLEGAL_CODE ? codeN : 0;
		return ret;
	}

	if (iso2022code != 0x1b) {
		*ucs4Len = 1;
		if (csType != 0) {
			const SceCesIso2022UcsProfile *prof = (const SceCesIso2022UcsProfile *)ctx->Profile;
			return prof->iso2022_to_ucs4(ctx, csType, iso2022code, ucs4);
		}
		if (ucs4 != NULL)
			*ucs4 = iso2022code;
		return SCE_CES_OK;
	}

	if (ucs4 != NULL)
		*ucs4 = iso2022code;
	uint32_t escFilter = ctx->escFilter;
	if (escBuf == NULL) {
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else if (codeN > escMax) {
		ret = SCE_CES_ERROR_DST_BUFFER_END;
	} else if (escFilter == 0) {
		const uint8_t *src = cesStr + (*cesLen - codeN);
		for (uint32_t n = 0; n < codeN; ++n) {
			switch (escOctet) {
			case 1: ((uint8_t *)escBuf)[n] = src[n]; break;
			case 2: ((uint16_t *)escBuf)[n] = src[n]; break;
			case 3: ((uint16_t *)escBuf)[n] = (uint16_t)src[n] << 8; break;
			case 4: ((uint32_t *)escBuf)[n] = src[n]; break;
			case 5: ((uint32_t *)escBuf)[n] = (uint32_t)src[n] << 24; break;
			}
		}
	}
	*ucs4Len = escFilter == 0 ? codeN : 0;
	return ret;
}
