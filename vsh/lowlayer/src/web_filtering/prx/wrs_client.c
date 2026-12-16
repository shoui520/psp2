#include "web_filtering_internal.h"
#include <string.h>
#include <libsha1.h>
#include <libmt19937.h>
#include <libhttp.h>
#include <kernel/openpsid.h>
#include <kernel/processmgr.h>

static const uint8_t kDesKeyUrl[8] = {
	0x8E, 0x3E, 0x1E, 0x46, 0xFF, 0xEE, 0x03, 0x09,
};

static const uint8_t kDesKeyEc[8] = {
	0xE9, 0x17, 0x26, 0x93, 0xFF, 0x78, 0x62, 0xB3,
};

static const char kSaltAlphabet[] =
	"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyzXX";

static const uint8_t kDesPC1[56] = {
	57, 49, 41, 33, 25, 17,  9,  1, 58, 50, 42, 34, 26, 18, 10,  2,
	59, 51, 43, 35, 27, 19, 11,  3, 60, 52, 44, 36, 63, 55, 47, 39,
	31, 23, 15,  7, 62, 54, 46, 38, 30, 22, 14,  6, 61, 53, 45, 37,
	29, 21, 13,  5, 28, 20, 12,  4,
};

static const uint8_t kDesPC2[48] = {
	14, 17, 11, 24,  1,  5,  3, 28, 15,  6, 21, 10, 23, 19, 12,  4,
	26,  8, 16,  7, 27, 20, 13,  2, 41, 52, 31, 37, 47, 55, 30, 40,
	51, 45, 33, 48, 44, 49, 39, 56, 34, 53, 46, 42, 50, 36, 29, 32,
};

static const uint8_t kDesShifts[16] = {
	1, 1, 2, 2, 2, 2, 2, 2, 1, 2, 2, 2, 2, 2, 2, 1,
};

static const uint8_t kDesP[32] = {
	16,  7, 20, 21, 29, 12, 28, 17,  1, 15, 23, 26,  5, 18, 31, 10,
	 2,  8, 24, 14, 32, 27,  3,  9, 19, 13, 30,  6, 22, 11,  4, 25,
};

static const uint8_t kDesE[48] = {
	32,  1,  2,  3,  4,  5,  4,  5,  6,  7,  8,  9,  8,  9, 10, 11,
	12, 13, 12, 13, 14, 15, 16, 17, 16, 17, 18, 19, 20, 21, 20, 21,
	22, 23, 24, 25, 24, 25, 26, 27, 28, 29, 28, 29, 30, 31, 32,  1,
};

static const uint8_t kDesIP[64] = {
	58, 50, 42, 34, 26, 18, 10,  2, 60, 52, 44, 36, 28, 20, 12,  4,
	62, 54, 46, 38, 30, 22, 14,  6, 64, 56, 48, 40, 32, 24, 16,  8,
	57, 49, 41, 33, 25, 17,  9,  1, 59, 51, 43, 35, 27, 19, 11,  3,
	61, 53, 45, 37, 29, 21, 13,  5, 63, 55, 47, 39, 31, 23, 15,  7,
};

static const uint8_t kDesIPInv[64] = {
	40,  8, 48, 16, 56, 24, 64, 32, 39,  7, 47, 15, 55, 23, 63, 31,
	38,  6, 46, 14, 54, 22, 62, 30, 37,  5, 45, 13, 53, 21, 61, 29,
	36,  4, 44, 12, 52, 20, 60, 28, 35,  3, 43, 11, 51, 19, 59, 27,
	34,  2, 42, 10, 50, 18, 58, 26, 33,  1, 41,  9, 49, 17, 57, 25,
};

static const uint8_t kDesSBox[8][64] = {
	{
		14,  4, 13,  1,  2, 15, 11,  8,  3, 10,  6, 12,  5,  9,  0,  7,
		 0, 15,  7,  4, 14,  2, 13,  1, 10,  6, 12, 11,  9,  5,  3,  8,
		 4,  1, 14,  8, 13,  6,  2, 11, 15, 12,  9,  7,  3, 10,  5,  0,
		15, 12,  8,  2,  4,  9,  1,  7,  5, 11,  3, 14, 10,  0,  6, 13,
	},
	{
		15,  1,  8, 14,  6, 11,  3,  4,  9,  7,  2, 13, 12,  0,  5, 10,
		 3, 13,  4,  7, 15,  2,  8, 14, 12,  0,  1, 10,  6,  9, 11,  5,
		 0, 14,  7, 11, 10,  4, 13,  1,  5,  8, 12,  6,  9,  3,  2, 15,
		13,  8, 10,  1,  3, 15,  4,  2, 11,  6,  7, 12,  0,  5, 14,  9,
	},
	{
		10,  0,  9, 14,  6,  3, 15,  5,  1, 13, 12,  7, 11,  4,  2,  8,
		13,  7,  0,  9,  3,  4,  6, 10,  2,  8,  5, 14, 12, 11, 15,  1,
		13,  6,  4,  9,  8, 15,  3,  0, 11,  1,  2, 12,  5, 10, 14,  7,
		 1, 10, 13,  0,  6,  9,  8,  7,  4, 15, 14,  3, 11,  5,  2, 12,
	},
	{
		 7, 13, 14,  3,  0,  6,  9, 10,  1,  2,  8,  5, 11, 12,  4, 15,
		13,  8, 11,  5,  6, 15,  0,  3,  4,  7,  2, 12,  1, 10, 14,  9,
		10,  6,  9,  0, 12, 11,  7, 13, 15,  1,  3, 14,  5,  2,  8,  4,
		 3, 15,  0,  6, 10,  1, 13,  8,  9,  4,  5, 11, 12,  7,  2, 14,
	},
	{
		 2, 12,  4,  1,  7, 10, 11,  6,  8,  5,  3, 15, 13,  0, 14,  9,
		14, 11,  2, 12,  4,  7, 13,  1,  5,  0, 15, 10,  3,  9,  8,  6,
		 4,  2,  1, 11, 10, 13,  7,  8, 15,  9, 12,  5,  6,  3,  0, 14,
		11,  8, 12,  7,  1, 14,  2, 13,  6, 15,  0,  9, 10,  4,  5,  3,
	},
	{
		12,  1, 10, 15,  9,  2,  6,  8,  0, 13,  3,  4, 14,  7,  5, 11,
		10, 15,  4,  2,  7, 12,  9,  5,  6,  1, 13, 14,  0, 11,  3,  8,
		 9, 14, 15,  5,  2,  8, 12,  3,  7,  0,  4, 10,  1, 13, 11,  6,
		 4,  3,  2, 12,  9,  5, 15, 10, 11, 14,  1,  7,  6,  0,  8, 13,
	},
	{
		 4, 11,  2, 14, 15,  0,  8, 13,  3, 12,  9,  7,  5, 10,  6,  1,
		13,  0, 11,  7,  4,  9,  1, 10, 14,  3,  5, 12,  2, 15,  8,  6,
		 1,  4, 11, 13, 12,  3,  7, 14, 10, 15,  6,  8,  0,  5,  9,  2,
		 6, 11, 13,  8,  1,  4, 10,  7,  9,  5,  0, 15, 14,  2,  3, 12,
	},
	{
		13,  2,  8,  4,  6, 15, 11,  1, 10,  9,  3, 14,  5,  0, 12,  7,
		 1, 15, 13,  8, 10,  3,  7,  4, 12,  5,  6, 11,  0, 14,  9,  2,
		 7, 11,  4,  1,  9, 12, 14,  2,  0,  6, 10, 13, 15,  3,  5,  8,
		 2,  1, 14,  7,  4, 10,  8, 13, 15, 12,  9,  0,  3,  5,  6, 11,
	},
};

static SceMt19937Context g_mtCtx;
static const char *g_wrsUrlHost = NULL;
static const char *g_wrsEcHost = NULL;
static const char *g_wrsEcPath = NULL;
static const char *g_wrsOverrideDeviceId = NULL;
static const char *g_wrsProductTag = NULL;
static const char *g_wrsProductId = NULL;
static const char *g_wrsServiceId1 = NULL;
static const char *g_wrsServiceId2 = NULL;
static const char *g_wrsCustomOption = NULL;

char *tm_strncpy(char *dst, const char *src, int32_t maxLen)
{
	char *ret = dst;

	while (*src != '\0' && maxLen > 0) {
		*dst++ = *src++;
		--maxLen;
	}
	*dst = '\0';
	return ret;
}

int32_t tm_strncmp(const char *lhs, const char *rhs, int32_t maxLen)
{
	if (lhs == NULL || rhs == NULL) {
		if (lhs == rhs)
			return 0;
		return (lhs != NULL) ? 1 : -1;
	}
	if (maxLen == 0)
		return 0;
	while (*lhs == *rhs++) {
		if (*lhs++ == '\0')
			return 0;
		if (--maxLen == 0)
			return 0;
	}
	return (int32_t)(uint8_t)*lhs - (int32_t)(uint8_t)*(rhs - 1);
}

int32_t tm_strnlen(const char *str, int32_t maxLen)
{
	int32_t len;

	if (str == NULL)
		return 0;
	for (len = 0; len < maxLen; ++len) {
		if (*str++ == '\0')
			break;
	}
	return len;
}

void *tm_memset(void *dst, int32_t val, int32_t len)
{
	uint8_t *ptr = (uint8_t *)dst;

	while (len-- > 0)
		*ptr++ = (uint8_t)val;
	return dst;
}

int32_t tm_memcmp(const void *lhs, const void *rhs, int32_t len)
{
	const int8_t *a = (const int8_t *)lhs;
	const int8_t *b = (const int8_t *)rhs;

	while (len-- != 0) {
		int32_t bv = *b++;
		int32_t av = *a++;
		if (av != bv)
			return av - bv;
	}
	return 0;
}

void *tm_memcpy(void *dst, const void *src, int32_t len)
{
	uint8_t *d = (uint8_t *)dst;
	const uint8_t *s = (const uint8_t *)src;

	while (len-- != 0)
		*d++ = *s++;
	return dst;
}

int32_t tm_wrs_init(const WrsInitConfig *cfg)
{
	if (cfg == NULL)
		return -1;

	g_wrsUrlHost = cfg->urlHost;
	g_wrsEcHost = cfg->ecHost;
	g_wrsEcPath = cfg->ecPath;
	g_wrsOverrideDeviceId = cfg->overrideDeviceId;
	g_wrsProductTag = cfg->productTag;
	g_wrsCustomOption = cfg->customOption;

	if (tm_strncmp(cfg->productTag, "VITA", 4) == 0) {
		g_wrsProductId = "/NGP01";
		g_wrsServiceId1 = "NGP02";
		g_wrsServiceId2 = "NGP03";
	}
	if (g_wrsOverrideDeviceId != NULL && tm_strnlen(g_wrsOverrideDeviceId, 2048) != 32)
		g_wrsOverrideDeviceId = NULL;

	return 0;
}

const char *tm_wrs_get_version(void)
{
	return "wrstest";
}

int32_t tm_des_crypt(const uint8_t *key, const uint8_t *input, uint32_t len,
                     uint8_t *output, char encrypt)
{
	uint8_t left[32];
	uint8_t right[32];
	uint8_t expanded[48];
	uint8_t subkeys[16][48];
	uint8_t blockBits[64];
	uint8_t preFinal[64];
	uint32_t numBlocks = len >> 3;
	uint32_t blk, r, i, b;

	for (i = 0; i < 8; ++i) {
		for (b = 0; b < 8; ++b)
			blockBits[i * 8 + b] = (uint8_t)((key[i] >> (7 - b)) & 1U);
	}

	for (i = 0; i < 28; ++i) {
		left[i] = blockBits[kDesPC1[i] - 1];
		right[i] = blockBits[kDesPC1[i + 28] - 1];
	}

	for (r = 0; r < 16; ++r) {
		uint32_t s;
		for (s = 0; s < kDesShifts[r]; ++s) {
			uint8_t leftHead = left[0];
			uint8_t rightHead = right[0];
			for (i = 0; i < 27; ++i) {
				left[i] = left[i + 1];
				right[i] = right[i + 1];
			}
			left[27] = leftHead;
			right[27] = rightHead;
		}
		for (i = 0; i < 24; ++i) {
			subkeys[r][i] = left[kDesPC2[i] - 1];
			subkeys[r][i + 24] = right[kDesPC2[i + 24] - 29];
		}
	}

	for (blk = 0; blk < numBlocks; ++blk) {
		const uint8_t *inBlk = input + blk * 8;
		uint8_t *outBlk = output + blk * 8;

		for (i = 0; i < 8; ++i) {
			for (b = 0; b < 8; ++b)
				blockBits[i * 8 + b] = (uint8_t)((inBlk[i] >> (7 - b)) & 1U);
		}

		for (i = 0; i < 32; ++i) {
			left[i] = blockBits[kDesIP[i] - 1];
			right[i] = blockBits[kDesIP[i + 32] - 1];
		}

		for (r = 0; r < 16; ++r) {
			const uint8_t *rk = encrypt ? subkeys[r] : subkeys[15 - r];

			for (i = 0; i < 48; ++i)
				expanded[i] = (uint8_t)(right[kDesE[i] - 1] ^ rk[i]);

			for (i = 0; i < 8; ++i) {
				const uint8_t *e = &expanded[i * 6];
				uint32_t idx = ((uint32_t)e[0] << 5) |
				               ((uint32_t)e[5] << 4) |
				               ((uint32_t)e[1] << 3) |
				               ((uint32_t)e[2] << 2) |
				               ((uint32_t)e[3] << 1) |
				               (uint32_t)e[4];
				uint8_t sv = kDesSBox[i][idx];
				preFinal[i * 4 + 0] = (sv & 8U) != 0 ? 1 : 0;
				preFinal[i * 4 + 1] = (sv & 4U) != 0 ? 1 : 0;
				preFinal[i * 4 + 2] = (sv & 2U) != 0 ? 1 : 0;
				preFinal[i * 4 + 3] = (uint8_t)(sv & 1U);
			}

			for (i = 0; i < 32; ++i) {
				uint8_t pbit = preFinal[kDesP[i] - 1];
				uint8_t oldLeft = left[i];
				left[i] = right[i];
				right[i] = (uint8_t)(oldLeft ^ pbit);
			}
		}

		for (i = 0; i < 32; ++i) {
			preFinal[i] = right[i];
			preFinal[i + 32] = left[i];
		}

		for (i = 0; i < 64; ++i)
			blockBits[i] = preFinal[kDesIPInv[i] - 1];

		for (i = 0; i < 8; ++i) {
			uint8_t byteVal = 0;
			for (b = 0; b < 8; ++b)
				byteVal = (uint8_t)(byteVal + (blockBits[i * 8 + b] << (7 - b)));
			outBlk[i] = byteVal;
		}
	}

	return 1;
}

int32_t tm_wrs_build_request(int32_t queryType, const char *url, char *outBuf,
                             uint32_t outBufSize, uint32_t *outLen)
{
	static const SceKernelOpenPsId kZeroPsId = { { 0 } };
	SceKernelOpenPsId psid;
	uint8_t sha1Digest[20];
	const char *productId = g_wrsProductId;
	int32_t hostStart = 0;
	int32_t hostLen = 0;
	int32_t portStart = 0;
	int32_t portLen = 0;
	int32_t pathStart = 0;
	int32_t pathLen = 0;
	int32_t idx = 0;
	int32_t pos = 0;

	memcpy(&psid, &kZeroPsId, sizeof(psid));
	tm_strncpy(outBuf, "http://", 7);

	while (url[idx] != '\0') {
		if (url[idx] == '/' && url[idx + 1] == '/') {
			idx += 2;
			hostStart = idx;
		}
		if (url[idx] == '/')
			break;
		if (url[idx] == '@') {
			hostStart = idx + 1;
			break;
		}
		++idx;
	}

	idx = hostStart;
	if (url[idx] != '\0') {
		int32_t rel = 0;
		while (url[idx] != '\0') {
			if (hostLen == 0 && hostStart != 0) {
				if (url[idx] == '/') {
					pathStart = idx + 1;
					hostLen = rel;
				}
				if (url[idx] == ':') {
					hostLen = rel;
					portStart = idx + 1;
				}
			}
			if (portStart != 0 && portLen == 0 && url[idx] == '/') {
				portLen = idx - portStart;
				pathStart = idx + 1;
			}
			++idx;
			++rel;
		}
		if (pathStart != 0)
			pathLen = idx - pathStart;
		if (hostLen == 0)
			hostLen = idx - hostStart;
	} else {
		hostLen = idx - hostStart;
	}

	if (queryType == WF_WRS_QUERY_EC) {
		int32_t hostStrLen = tm_strnlen(g_wrsEcHost, 2048);
		tm_strncpy(outBuf + 7, g_wrsEcHost, hostStrLen);
		pos = hostStrLen + 7;
		if (g_wrsEcPath != NULL) {
			int32_t ecPathLen = tm_strnlen(g_wrsEcPath, 2048);
			tm_strncpy(outBuf + pos, g_wrsEcPath, ecPathLen);
			pos += ecPathLen;
		}
		int32_t p0Len = tm_strnlen("/P0", 3);
		tm_strncpy(outBuf + pos, "/P0", p0Len);
		pos += p0Len;
		sceSha1Digest(url + hostStart, (SceUInt32)hostLen, sha1Digest);
	} else {
		int32_t hostStrLen = tm_strnlen(g_wrsUrlHost, 2048);
		tm_strncpy(outBuf + 7, g_wrsUrlHost, hostStrLen);
		pos = hostStrLen + 7;
		int32_t p0Len = tm_strnlen("/P0", 3);
		tm_strncpy(outBuf + pos, "/P0", p0Len);
		pos += p0Len;
	}

	outBuf[pos++] = '/';

	int32_t devIdLen;
	if (g_wrsOverrideDeviceId != NULL) {
		devIdLen = tm_strnlen(g_wrsOverrideDeviceId, 2048);
	} else {
		int32_t psidRet = sceKernelGetOpenPsId(&psid);
		if (psidRet != 0)
			return psidRet;
		devIdLen = 32;
	}

	int32_t prodIdLen = tm_strnlen(productId, 2048);
	int32_t sepLen = tm_strnlen("/-", 2);
	int32_t saltLen = 0;
	int32_t plainLen;

	if (queryType == WF_WRS_QUERY_EC) {
		if (g_mtCtx.count == 0) {
			SceUInt32 seed = sceKernelGetProcessTimeLow();
			sceMt19937Init(&g_mtCtx, seed);
		}
		saltLen = (int32_t)(sceMt19937UInt(&g_mtCtx) % 17U) + 8;
		plainLen = devIdLen + saltLen + prodIdLen + 10;
	} else {
		plainLen = devIdLen + prodIdLen + sepLen + hostLen + pathLen + 3;
	}

	if (queryType == WF_WRS_QUERY_URL) {
		if (portLen != 0)
			plainLen += portLen;
		else
			plainLen += 2;
	}

	uint32_t encHexLen = 16U * (((uint32_t)(plainLen + 7)) >> 3);
	if (encHexLen + (uint32_t)pos + 1U >= outBufSize) {
		*outLen = 0;
		return -1;
	}

	int32_t remMod8 = plainLen & 7;
	int32_t div = 10000;
	int32_t started = 0;
	int32_t numVal = (int32_t)encHexLen;
	while (div > 0) {
		int32_t digit = numVal / div;
		if ((digit | started) != 0) {
			outBuf[pos++] = (char)(digit + '0');
			started = 1;
		}
		numVal = numVal % div;
		div /= 10;
	}

	outBuf[pos++] = '/';
	int32_t payloadStart = pos;

	if (queryType == WF_WRS_QUERY_EC) {
		int32_t s;
		for (s = 0; s < saltLen; ++s)
			outBuf[pos++] = kSaltAlphabet[sceMt19937UInt(&g_mtCtx) & 0x3FU];
		if (saltLen != 0)
			outBuf[pos++] = '/';
	}

	if (g_wrsOverrideDeviceId != NULL) {
		tm_strncpy(outBuf + pos, g_wrsOverrideDeviceId, devIdLen);
		pos += devIdLen;
	} else {
		uint32_t i;
		for (i = 0; i < 16U; ++i) {
			int32_t shift = 4;
			int32_t n;
			for (n = 0; n < 2; ++n) {
				uint32_t nib = ((uint32_t)(int8_t)psid.id[i] >> shift) & 0xFU;
				outBuf[pos++] = (char)(nib > 9U ? nib + 'W' : nib + '0');
				shift -= 4;
			}
		}
	}

	tm_strncpy(outBuf + pos, productId, prodIdLen);
	pos += prodIdLen;

	if (queryType == WF_WRS_QUERY_EC) {
		int32_t i;
		outBuf[pos++] = '/';
		for (i = 0; i < 4; ++i) {
			int32_t shift = 4;
			int32_t n;
			for (n = 0; n < 2; ++n) {
				uint32_t nib = ((uint32_t)(int8_t)sha1Digest[i * 5] >> shift) & 0xFU;
				outBuf[pos++] = (char)(nib > 9U ? nib + 'W' : nib + '0');
				shift -= 4;
			}
		}
	} else {
		tm_strncpy(outBuf + pos, "/-", sepLen);
		pos += sepLen;
		outBuf[pos++] = '/';
		tm_strncpy(outBuf + pos, url + hostStart, hostLen);
		pos += hostLen;
		outBuf[pos++] = '/';
		if (portLen != 0) {
			tm_strncpy(outBuf + pos, url + portStart, portLen);
			pos += portLen;
		} else {
			tm_strncpy(outBuf + pos, "80", 2);
			pos += 2;
		}
		outBuf[pos++] = '/';
		if (pathLen != 0) {
			tm_strncpy(outBuf + pos, url + pathStart, pathLen);
			pos += pathLen;
		}
	}

	uint32_t cryptLen = (uint32_t)plainLen;
	if (remMod8 != 0) {
		int32_t padCnt = 8 - remMod8;
		int32_t p;
		for (p = 0; p < padCnt; ++p)
			outBuf[pos++] = ' ';
		cryptLen = cryptLen - (uint32_t)remMod8 + 8U;
	}
	outBuf[pos] = '\0';

	if (queryType == WF_WRS_QUERY_EC) {
		tm_des_crypt(kDesKeyEc, (uint8_t *)(outBuf + payloadStart), cryptLen,
		             (uint8_t *)(outBuf + payloadStart), 1);
	} else {
		tm_des_crypt(kDesKeyUrl, (uint8_t *)(outBuf + payloadStart), cryptLen,
		             (uint8_t *)(outBuf + payloadStart), 1);
	}

	int32_t j;
	for (j = (int32_t)cryptLen - 1; j >= 0; --j) {
		int32_t byteVal = (int8_t)outBuf[payloadStart + j];
		int32_t shift = 4;
		int32_t n;
		for (n = 0; n < 2; ++n) {
			uint32_t nib = ((uint32_t)byteVal >> shift) & 0xFU;
			outBuf[payloadStart + j * 2 + n] = (char)(nib > 9U ? nib + '7' : nib + '0');
			shift -= 4;
		}
	}

	uint32_t finalLen = cryptLen + (uint32_t)pos;
	*outLen = finalLen;
	outBuf[finalLen] = '\0';
	return 0;
}

int32_t tm_http_parse_status(const char *statusLine, uint32_t lineLen)
{
	int32_t majorVer;
	int32_t minorVer;
	int32_t responseCode;
	const char *reasonPhrase;
	SceSize phraseLen;
	int32_t ret;

	ret = sceHttpParseStatusLine(statusLine, lineLen, &majorVer, &minorVer,
	                             &responseCode, &reasonPhrase, &phraseLen);
	if (ret > 0)
		return responseCode;
	return ret;
}

int32_t tm_strtoi(const char *str, int32_t *outConsumed, int32_t isHex)
{
	int32_t base = (isHex != 0) ? 16 : 10;
	int32_t neg = (str[0] == '-') ? 1 : 0;
	int32_t idx = neg;
	int32_t val = 0;
	int32_t running = 1;

	do {
		int32_t ch = str[idx];
		if (ch >= '0' && ch <= '9') {
			val = val * base + (ch - '0');
		} else if (isHex == 0) {
			running = 0;
			continue;
		} else if (ch >= 'A' && ch <= 'F') {
			val = val * base + (ch - '7');
		} else if (ch >= 'a' && ch <= 'f') {
			val = val * base + (ch - 'W');
		} else {
			running = 0;
			continue;
		}
		++idx;
	} while (running != 0);

	if (outConsumed != NULL)
		*outConsumed = idx;
	return neg ? -val : val;
}

int32_t tm_xml_find_tag(const char *xml, int32_t xmlLen, const char *tagName,
                        int32_t *outStart, int32_t *outEnd)
{
	int32_t state = 0;
	int32_t isClose = 0;
	int32_t ltPos = 0;
	int32_t tagLen = tm_strnlen(tagName, 2048);
	int32_t i;

	*outStart = 0;
	*outEnd = 0;

	for (i = 0; i < xmlLen; ++i) {
		switch (state) {
		case 0:
			if (xml[i] == '<') {
				state = 1;
				ltPos = i;
				isClose = 0;
			}
			break;
		case 1: {
			char ch = xml[i];
			if (ch != ' ' && ch != '\t') {
				if (ch == '/') {
					isClose = 1;
				} else {
					if (i + tagLen > xmlLen)
						return 0;
					int32_t k;
					for (k = 0; k < tagLen; ++k) {
						if (xml[i] == tagName[k]) {
							++i;
						} else {
							state = 0;
							--i;
							k = tagLen + 1;
						}
					}
					if (state != 0) {
						state = 2;
						--i;
					}
				}
			}
			break;
		}
		case 2: {
			char ch = xml[i];
			if (ch == '>') {
				if (isClose != 0)
					*outEnd = ltPos;
				else
					*outStart = i + 1;
				state = 1;
				if (*outStart != 0 && *outEnd != 0)
					return 1;
			} else if (ch == '/') {
				isClose = 1;
			}
			break;
		}
		default:
			break;
		}
	}

	return 0;
}

int32_t tm_wrs_parse_ec_result(const char *xml, int32_t xmlLen, WrsEcResult *outResult)
{
	int32_t tagStart = 0;
	int32_t tagEnd = 0;
	int32_t consumed = 0;

	outResult->deviceRegistered = 0;
	outResult->availableMask = 0;
	outResult->notifyMask = 0;
	outResult->licenseCount = 0;

	if (tm_xml_find_tag(xml, xmlLen, "EC_Result", &tagStart, &tagEnd) == 0)
		return -1;

	int32_t baseOff = tagStart;
	int32_t remLen = tagEnd + 1;

	if (tm_xml_find_tag(xml + baseOff, remLen, "Device_Registered", &tagStart, &tagEnd) != 0)
		outResult->deviceRegistered = tm_strtoi(xml + baseOff + tagStart, &consumed, 0);

	if (tm_xml_find_tag(xml + baseOff, remLen, "Notify", &tagStart, &tagEnd) != 0 &&
	    tagEnd != tagStart) {
		consumed = tm_strnlen(g_wrsServiceId1, 2048);
		if (tm_strncmp(xml + baseOff + tagStart, g_wrsServiceId1, consumed) == 0) {
			outResult->notifyMask |= 1;
		} else if (tm_strncmp(xml + baseOff + tagStart, g_wrsServiceId2, consumed) == 0) {
			outResult->notifyMask |= 2;
		} else {
			return -1;
		}
		if (xml[baseOff + tagStart + consumed] == ',') {
			tagStart += consumed + 1;
			if (tagEnd > tagStart) {
				if (tm_strncmp(xml + baseOff + tagStart, g_wrsServiceId1, consumed) == 0)
					outResult->notifyMask |= 1;
				else if (tm_strncmp(xml + baseOff + tagStart, g_wrsServiceId2, consumed) == 0)
					outResult->notifyMask |= 2;
				else
					return -1;
			}
		}
	}

	if (tm_xml_find_tag(xml + baseOff, remLen, "TTL", &tagStart, &tagEnd) != 0)
		outResult->ttl = (uint32_t)tm_strtoi(xml + baseOff + tagStart, &consumed, 0);

	if (tm_xml_find_tag(xml + baseOff, remLen, "Available", &tagStart, &tagEnd) != 0 &&
	    tagEnd != tagStart) {
		consumed = tm_strnlen(g_wrsServiceId1, 2048);
		if (tm_strncmp(xml + baseOff + tagStart, g_wrsServiceId1, consumed) == 0) {
			outResult->availableMask |= 1;
		} else if (tm_strncmp(xml + baseOff + tagStart, g_wrsServiceId2, consumed) == 0) {
			outResult->availableMask |= 2;
		} else {
			return -1;
		}
		if (xml[baseOff + tagStart + consumed] == ',') {
			tagStart += consumed + 1;
			if (tagEnd > tagStart) {
				if (tm_strncmp(xml + baseOff + tagStart, g_wrsServiceId1, consumed) == 0)
					outResult->availableMask |= 1;
				else if (tm_strncmp(xml + baseOff + tagStart, g_wrsServiceId2, consumed) == 0)
					outResult->availableMask |= 2;
				else
					return -1;
			}
		}
	}

	uint32_t licIdx = 0;
	int32_t keepGoing = 1;
	do {
		if (tm_xml_find_tag(xml + baseOff, remLen, "Service_License", &tagStart, &tagEnd) != 0) {
			WrsEcServiceLicense *lic = &outResult->licenses[licIdx];
			int32_t licEnd = tagEnd;
			int32_t svcId = 0;
			int32_t trialVal = 0;
			int32_t validVal = 0;
			int32_t remainVal = 0;

			lic->presentMask = 0;

			if (tm_xml_find_tag(xml + baseOff, licEnd, "ID", &tagStart, &tagEnd) != 0) {
				consumed = tm_strnlen(g_wrsServiceId1, 2048);
				if (tm_strncmp(xml + baseOff + tagStart, g_wrsServiceId1, consumed) == 0) {
					svcId = 1;
				} else if (tm_strncmp(xml + baseOff + tagStart, g_wrsServiceId2, consumed) == 0) {
					svcId = 2;
				} else {
					return -1;
				}
				lic->idLen = (uint8_t)consumed;
				tm_memcpy(lic->idStr, xml + baseOff + tagStart, consumed);
				lic->presentMask |= 1U;
			}

			if (tm_xml_find_tag(xml + baseOff, licEnd, "Trial", &tagStart, &tagEnd) != 0) {
				trialVal = tm_strtoi(xml + baseOff + tagStart, &consumed, 0);
				lic->presentMask |= 4U;
			}

			if (tm_xml_find_tag(xml + baseOff, licEnd, "Valid", &tagStart, &tagEnd) != 0) {
				validVal = tm_strtoi(xml + baseOff + tagStart, &consumed, 0);
				lic->presentMask |= 2U;
			}

			if (tm_xml_find_tag(xml + baseOff, licEnd, "Remain_Days", &tagStart, &tagEnd) != 0) {
				remainVal = tm_strtoi(xml + baseOff + tagStart, &consumed, 0);
				if (consumed > 3)
					consumed = 3;
				tm_memcpy(lic->remainDaysStr, xml + baseOff + tagStart, consumed);
				lic->remainDaysLen = consumed;
				lic->presentMask |= 8U;
			}

			if (licIdx < 2U) {
				lic->serviceId = svcId;
				lic->valid = validVal;
				lic->trial = trialVal;
				lic->remainDays = remainVal;
			}

			++licIdx;
			outResult->licenseCount = (int32_t)licIdx;
			baseOff += licEnd;
			remLen -= licEnd;
		} else {
			keepGoing = 0;
		}
	} while (keepGoing != 0);

	return 0;
}

int32_t tm_wrs_parse_url_result(const char *xml, int32_t xmlLen, WrsUrlResult *outResult)
{
	int32_t tagStart = 0;
	int32_t tagEnd = 0;
	int32_t consumed = 0;

	if (tm_xml_find_tag(xml, xmlLen, "Result", &tagStart, &tagEnd) == 0)
		return -1;

	if (tm_xml_find_tag(xml, xmlLen, "Code", &tagStart, &tagEnd) != 0) {
		outResult->code = tm_strtoi(xml + tagStart, &consumed, 1);
		tm_memcpy(outResult->codeStr, xml + tagStart, tagEnd - tagStart);
	}
	if (tm_xml_find_tag(xml, xmlLen, "DomT", &tagStart, &tagEnd) != 0) {
		outResult->domType = (int8_t)tm_strtoi(xml + tagStart, &consumed, 1);
		tm_memcpy(outResult->domTypeStr, xml + tagStart, tagEnd - tagStart);
	}
	if (tm_xml_find_tag(xml, xmlLen, "DomC", &tagStart, &tagEnd) != 0) {
		outResult->domCat = (uint32_t)tm_strtoi(xml + tagStart, &consumed, 1);
		tm_memcpy(outResult->domCatStr, xml + tagStart, tagEnd - tagStart);
	}
	if (tm_xml_find_tag(xml, xmlLen, "DirC", &tagStart, &tagEnd) != 0) {
		outResult->dirCat = (uint32_t)tm_strtoi(xml + tagStart, &consumed, 1);
		tm_memcpy(outResult->dirCatStr, xml + tagStart, tagEnd - tagStart);
	}
	if (tm_xml_find_tag(xml, xmlLen, "CL", &tagStart, &tagEnd) != 0) {
		outResult->cl = (int8_t)tm_strtoi(xml + tagStart, &consumed, 0);
		tm_memcpy(&outResult->clStr, xml + tagStart, tagEnd - tagStart);
	}
	if (tm_xml_find_tag(xml, xmlLen, "PCode", &tagStart, &tagEnd) != 0) {
		outResult->pcode = (int8_t)tm_strtoi(xml + tagStart, &consumed, 0);
		tm_memcpy(&outResult->pcodeStr, xml + tagStart, tagEnd - tagStart);
	}
	if (tm_xml_find_tag(xml, xmlLen, "DirL", &tagStart, &tagEnd) != 0) {
		outResult->dirLevel = tm_strtoi(xml + tagStart, &consumed, 0);
		tm_memcpy(outResult->dirLevelStr, xml + tagStart, tagEnd - tagStart);
	}
	if (tm_xml_find_tag(xml, xmlLen, "TTL", &tagStart, &tagEnd) != 0) {
		outResult->ttl = tm_strtoi(xml + tagStart, &consumed, 0);
		tm_memcpy(outResult->ttlStr, xml + tagStart, tagEnd - tagStart);
	}
	if (tm_xml_find_tag(xml, xmlLen, "Score", &tagStart, &tagEnd) != 0) {
		outResult->score = tm_strtoi(xml + tagStart, &consumed, 0);
		tm_memcpy(outResult->scoreStr, xml + tagStart, tagEnd - tagStart);
	}
	if (tm_xml_find_tag(xml, xmlLen, "Factor", &tagStart, &tagEnd) != 0) {
		outResult->factor = tm_strtoi(xml + tagStart, &consumed, 0);
		tm_memcpy(outResult->factorStr, xml + tagStart, tagEnd - tagStart);
	}

	return 0;
}

int32_t tm_wrs_parse_response(int32_t queryType, int32_t httpStatus, const char *body,
                              uint32_t bodyLen, char *workBuf, uint32_t workBufSize,
                              void *outResult)
{
	int32_t consumed = 0;

	if (httpStatus != 200)
		return -httpStatus;

	tm_memset(workBuf, 0, (int32_t)workBufSize);
	if (bodyLen > workBufSize)
		return -1;

	tm_memcpy(workBuf, body, (int32_t)bodyLen);
	int32_t hexLen = tm_strtoi(workBuf, &consumed, 0);
	int32_t byteLen = hexLen >> 1;
	++consumed;

	int32_t i;
	for (i = 0; i < byteLen; ++i) {
		int32_t byteVal = 0;
		int32_t shift = 4;
		int32_t n;
		for (n = 0; n < 2; ++n) {
			int32_t ch = workBuf[consumed + i * 2 + n];
			int32_t nib;
			if (ch >= '0' && ch <= '9')
				nib = ch - '0';
			else if (ch >= 'a' && ch <= 'f')
				nib = ch - 'W';
			else
				nib = ch - '7';
			byteVal |= nib << shift;
			shift -= 4;
		}
		workBuf[i] = (char)byteVal;
	}
	workBuf[byteLen] = '\0';

	int32_t parseRet;
	if (queryType == WF_WRS_QUERY_EC) {
		tm_des_crypt(kDesKeyEc, (uint8_t *)workBuf, (uint32_t)byteLen, (uint8_t *)workBuf, 0);
		parseRet = tm_wrs_parse_ec_result(workBuf, byteLen, (WrsEcResult *)outResult);
		if (parseRet < 0)
			return -8;

		tm_des_crypt(kDesKeyEc, (uint8_t *)workBuf, (uint32_t)byteLen, (uint8_t *)workBuf, 1);
		workBuf[hexLen & ~1] = '\0';
		for (i = byteLen - 1; i >= 0; --i) {
			int32_t bv = (int8_t)workBuf[i];
			int32_t shift = 4;
			int32_t n;
			for (n = 0; n < 2; ++n) {
				uint32_t nib = ((uint32_t)bv >> shift) & 0xFU;
				workBuf[i * 2 + n] = (char)(nib > 9U ? nib + '7' : nib + '0');
				shift -= 4;
			}
		}
	} else {
		tm_des_crypt(kDesKeyUrl, (uint8_t *)workBuf, (uint32_t)byteLen, (uint8_t *)workBuf, 0);
		parseRet = tm_wrs_parse_url_result(workBuf, byteLen, (WrsUrlResult *)outResult);
	}

	if (parseRet < 0)
		return -8;
	return 0;
}

int32_t tm_get_device_id(char *outDeviceId)
{
	static const SceKernelOpenPsId kZeroPsId = { { 0 } };
	SceKernelOpenPsId psid;

	memcpy(&psid, &kZeroPsId, sizeof(psid));
	if (g_wrsOverrideDeviceId != NULL) {
		tm_memset(outDeviceId, 0, 32);
	} else {
		int32_t ret = sceKernelGetOpenPsId(&psid);
		if (ret != 0)
			return ret;

		uint32_t i;
		for (i = 0; i < 16U; ++i) {
			int32_t shift = 4;
			int32_t n;
			for (n = 0; n < 2; ++n) {
				uint32_t nib = ((uint32_t)(int8_t)psid.id[i] >> shift) & 0xFU;
				outDeviceId[n] = (char)(nib > 9U ? nib + 'W' : nib + '0');
				shift -= 4;
			}
			outDeviceId += 2;
		}
	}
	return 0;
}
