#include "web_filtering_internal.h"
#include <libsha1.h>
#include <rtc.h>
#include <kernel/threadmgr.h>

static const uint8_t kBlockedCatsService2[3] = {
	0x27, 0x4A, 0x4B,
};

static const uint8_t kBlockedCatsService1[13] = {
	0x01, 0x03, 0x04, 0x06, 0x08, 0x09, 0x0B, 0x0E, 0x0F, 0x10, 0x16, 0x19, 0x1A,
};

static const char *const kExcludedExtensions[11] = {
	"asf", "asx", "avi", "bmp", "mp3", "mpg", "mpeg", "qt", "qtm", "wav", "wave",
};

static const WrsInitConfig kDefaultWrsConfig = {
	"For Release",
	"psvitareg.trendmicro.com",
	"/TMWS",
	"https://psvitareg.trendmicro.com/TMWS/BlockHandler?",
	"psvita10.url.trendmicro.com",
	"http://webprotection.trendmicro.com/psvita/catblock.aspx?",
	NULL,
	"VITA",
	NULL,
	NULL,
};

static int32_t g_serviceMode = 0;
static SceKernelLwMutexWork g_urlCacheMutex;
static WrsUrlCacheEntry g_urlCache[WF_CACHE_ENTRIES];
static char g_firstAccessUrl[WF_FIRST_URL_MAX];

int32_t wrs_set_service_mode(int32_t serviceMode)
{
	g_serviceMode = serviceMode;
	return wf_reg_set_int(WF_REG_KEY_FILTER_ENABLE, serviceMode != 0 ? 1 : 0);
}

void wrs_mgr_init(void)
{
	int32_t i;
	int32_t service = 0;

	tm_memset(g_firstAccessUrl, 0, sizeof(g_firstAccessUrl));
	tm_memset(g_urlCache, 0, sizeof(g_urlCache));
	tm_memset(g_urlCache, 0, sizeof(g_urlCache));
	for (i = 0; i < WF_CACHE_ENTRIES; ++i)
		g_urlCache[i].hitCount = -1;

	if (wf_reg_get_int(WF_REG_KEY_TM_SERVICE, &service) < 0)
		service = 0;

	g_serviceMode = service;
	wf_reg_set_int(WF_REG_KEY_FILTER_ENABLE, service != 0 ? 1 : 0);

	if (sceKernelCreateLwMutex(&g_urlCacheMutex, "SceFilteringUrlchkCacheMutex", 0, 0, NULL) >= 0)
		tm_wrs_init(&kDefaultWrsConfig);
}

int32_t wrs_mgr_term(void)
{
	return sceKernelDeleteLwMutex(&g_urlCacheMutex);
}

char *wrs_get_first_access_url(void)
{
	return g_firstAccessUrl;
}

char *wrs_set_first_access_url(const char *url)
{
	tm_memset(g_firstAccessUrl, 0, sizeof(g_firstAccessUrl));
	return tm_strncpy(g_firstAccessUrl, url, sizeof(g_firstAccessUrl));
}

int32_t wrs_is_ec_expired(void)
{
	int32_t expired = 0;
	int32_t ttl = 0;
	SceRtcTick savedTick;
	SceRtcTick expireTick;
	SceRtcTick curTick;
	SceDateTime savedTime;
	SceDateTime curTime;

	savedTick.tick = 0;
	int32_t ret = wf_reg_get_int(WF_REG_KEY_EC_TTL, &ttl);
	if (ret != 0) {
		ttl = 0;
		tm_memset(&savedTick, 0, 4);
	} else {
		ret = wf_reg_get_bin(WF_REG_KEY_EC_TIMESTAMP, &savedTick, sizeof(savedTick));
		if (ret != 0)
			tm_memset(&savedTick, 0, 4);
	}

	if (ret == 0 && wf_reg_get_bin(WF_REG_KEY_EC_TIMESTAMP, &savedTick, sizeof(savedTick)) == 0) {
		sceRtcSetTick(&savedTime, &savedTick);
		if (sceRtcGetCurrentTick(&curTick) < 0)
			curTick.tick = 0;
		sceRtcSetTick(&curTime, &curTick);
		if (sceRtcTickAddSeconds(&expireTick, &savedTick, (SceLong64)ttl) == 0 &&
		    (expireTick.tick <= curTick.tick || curTick.tick < savedTick.tick)) {
			expired = 1;
		}
	}

	return expired;
}

int32_t wrs_is_reg_server_url(const char *url)
{
	return tm_strncmp("https://psvitareg.trendmicro.com", url, 32) == 0 ? 1 : 0;
}

int32_t wrs_update_ec_ttl(uint32_t ttl)
{
	SceRtcTick tick;
	SceDateTime dt;
	int32_t ret;

	if (ttl > 0x127500U)
		ttl = 0x127500U;

	ret = wf_reg_set_int(WF_REG_KEY_EC_TTL, (int32_t)ttl);
	if (ret != 0)
		return ret;

	ret = sceRtcGetCurrentTick(&tick);
	if (ret < 0)
		return ret;

	ret = wf_reg_set_bin(WF_REG_KEY_EC_TIMESTAMP, &tick, sizeof(tick));
	if (ret < 0)
		return ret;

	sceRtcSetTick(&dt, &tick);
	return 0;
}

int32_t wrs_is_excluded_extension(const char *url, int32_t urlLen)
{
	int32_t endIdx = urlLen;
	int32_t pos = urlLen - 1;

	while (pos >= 0) {
		if (url[pos] == '?') {
			endIdx = pos;
			break;
		}
		--pos;
	}
	if (pos < 0) {
		pos = urlLen - 1;
		endIdx = urlLen;
	}

	while (pos >= 0 && url[pos] != '/')
		--pos;

	for (; pos < endIdx; ++pos) {
		if (url[pos] == '.' && (pos + 4 == endIdx || pos + 5 == endIdx)) {
			int32_t i;
			++pos;
			for (i = 0; i < 11; ++i) {
				const char *ext = kExcludedExtensions[i];
				int32_t extLen = tm_strnlen(ext, 2048);
				if (ext[0] == url[pos] &&
				    tm_strncmp(ext, url + pos, extLen) == 0) {
					char next = url[pos + extLen];
					if (next == '\0' || next == '?')
						return 1;
				}
			}
		}
	}

	return 0;
}

int32_t wrs_get_tm_service(void)
{
	int32_t val = 0;
	int32_t ret = wf_reg_get_int(WF_REG_KEY_TM_SERVICE, &val);
	if (ret == 0)
		return val;
	return ret;
}

int32_t wrs_set_tm_service(int32_t value)
{
	return wf_reg_set_int(WF_REG_KEY_TM_SERVICE, value);
}

int32_t wrs_get_tm_sub_status(void)
{
	int32_t val = 0;
	int32_t ret = wf_reg_get_int(WF_REG_KEY_TM_SUB_STATUS, &val);
	if (ret == 0)
		return val;
	return ret;
}

int32_t wrs_set_tm_sub_status(int32_t value)
{
	return wf_reg_set_int(WF_REG_KEY_TM_SUB_STATUS, value);
}

int32_t wrs_get_service_mode(void)
{
	return g_serviceMode;
}

int32_t wrs_is_url_allowed(const WrsUrlResult *result)
{
	int32_t mode = g_serviceMode;
	int32_t i, j;

	if ((mode & 2) != 0) {
		if (result->score >= 0 && result->score <= 70)
			return 0;
		if (result->cl >= 0 && (result->cl == 1 || result->cl == 2))
			return 0;
		if (result->pcode > 0)
			return 0;
	}

	for (i = 0; i < 4; ++i) {
		uint8_t cat = (uint8_t)((int32_t)result->domCat >> (i * 8));
		if (cat != 0) {
			if ((mode & 2) != 0) {
				for (j = 0; j < 3; ++j) {
					if (cat == kBlockedCatsService2[j])
						return 0;
				}
			}
			if ((mode & 1) != 0) {
				for (j = 0; j < 13; ++j) {
					if (cat == kBlockedCatsService1[j])
						return 0;
				}
			}
		}
	}

	for (i = 0; i < 4; ++i) {
		uint8_t cat = (uint8_t)((int32_t)result->dirCat >> (i * 8));
		if (cat != 0) {
			if ((mode & 2) != 0) {
				for (j = 0; j < 3; ++j) {
					if (cat == kBlockedCatsService2[j])
						return 0;
				}
			}
			if ((mode & 1) != 0) {
				for (j = 0; j < 13; ++j) {
					if (cat == kBlockedCatsService1[j])
						return 0;
				}
			}
		}
	}

	return 1;
}

int32_t wrs_build_ec_block_url(const WrsEcResult *ecResult, const char *ecHex,
                               char *outBuf, int32_t outBufSize, int32_t *outLen)
{
	(void)ecResult;
	tm_memset(outBuf, 0, outBufSize);
	*outLen = 0;
	tm_strncpy(outBuf, "https://psvitareg.trendmicro.com/TMWS/BlockHandler?", 51);
	tm_strncpy(outBuf + 51, "ec_result=", 10);
	int32_t hexLen = tm_strnlen(ecHex, 2048);
	tm_strncpy(outBuf + 61, ecHex, hexLen);
	*outLen = hexLen + 61;
	outBuf[hexLen + 61] = '\0';
	return 0;
}

int32_t wrs_filter_categories(uint32_t catBits, char *catHexStr, int32_t hexLen)
{
	uint8_t blocked[16];
	int32_t blockedCount = 0;
	int32_t mode = g_serviceMode;
	int32_t matched = 0;
	int32_t writeOff = 0;
	int32_t readOff;
	int32_t i;

	(void)catBits;
	tm_memset(blocked, 0, sizeof(blocked));
	if ((mode & 2) != 0) {
		for (i = 0; i < 3; ++i)
			blocked[i] = kBlockedCatsService2[i];
		blockedCount = 3;
	}
	if ((mode & 1) != 0) {
		for (i = 0; i < 13; ++i)
			blocked[blockedCount + i] = kBlockedCatsService1[i];
		blockedCount += 13;
	}

	for (readOff = 0; readOff < hexLen; readOff += 2) {
		int32_t loCh = catHexStr[readOff + 1];
		int32_t hiCh = catHexStr[readOff];
		uint8_t loNib = 0;
		uint8_t val;

		if (loCh >= '0' && loCh <= '9')
			loNib = (uint8_t)(loCh - '0');
		else if (loCh >= 'a' && loCh <= 'f')
			loNib = (uint8_t)(loCh - 'W');
		else if (loCh >= 'A' && loCh <= 'F')
			loNib = (uint8_t)(loCh - '7');

		if (hiCh >= '0' && hiCh <= '9')
			val = (uint8_t)(loNib | ((hiCh - '0') << 4));
		else if (hiCh >= 'a' && hiCh <= 'f')
			val = (uint8_t)(loNib | ((hiCh - 'W') << 4));
		else if (hiCh >= 'A' && hiCh <= 'F')
			val = (uint8_t)(loNib | ((hiCh - '7') << 4));
		else
			val = loNib;

		int32_t found = 0;
		for (i = 0; i < blockedCount; ++i) {
			if (val == blocked[i]) {
				found = 1;
				break;
			}
		}

		if (found) {
			++matched;
			if (readOff != writeOff) {
				catHexStr[writeOff] = catHexStr[readOff];
				catHexStr[writeOff + 1] = catHexStr[readOff + 1];
				catHexStr[readOff] = '\0';
				catHexStr[readOff + 1] = '\0';
			}
			writeOff += 2;
		} else {
			catHexStr[readOff] = '\0';
			catHexStr[readOff + 1] = '\0';
		}
	}

	return matched;
}

int32_t wrs_build_cat_block_url(const WrsUrlResult *urlResult, int32_t httpStatus,
                                int32_t hasError, char *outBuf, int32_t outBufSize,
                                int32_t *outLen)
{
	WrsUrlResult *mutResult = (WrsUrlResult *)urlResult;

	tm_memset(outBuf, 0, outBufSize);
	*outLen = 0;
	tm_strncpy(outBuf, "http://webprotection.trendmicro.com/psvita/catblock.aspx?", 57);

	if (hasError != 0 || (httpStatus >= 400 && httpStatus < 600)) {
		int32_t len;
		tm_strncpy(outBuf + 57, "errorid=", 8);
		if (hasError != 0) {
			outBuf[65] = '1';
			len = 66;
		} else {
			int32_t rem = httpStatus % 100;
			outBuf[65] = (char)(httpStatus / 100 + '0');
			outBuf[66] = (char)(rem / 10 + '0');
			outBuf[67] = (char)(rem % 10 + '0');
			len = 68;
		}
		*outLen = len;
		outBuf[len] = '\0';
		return 0;
	}

	tm_strncpy(outBuf + 57, "catid=", 6);
	char *dst = outBuf + 63;
	int32_t domCount = wrs_filter_categories(mutResult->domCat, mutResult->domCatStr, 8);
	int32_t dirCount = wrs_filter_categories(mutResult->dirCat, mutResult->dirCatStr, 8);
	int32_t i;

	if (domCount != 0) {
		for (i = 0; i < domCount * 2; i += 2) {
			if (i > 0)
				*dst++ = ',';
			*dst++ = mutResult->domCatStr[i];
			*dst++ = mutResult->domCatStr[i + 1];
		}
	} else if (dirCount != 0) {
		for (i = 0; i < dirCount * 2; i += 2) {
			if (i > 0)
				*dst++ = ',';
			*dst++ = mutResult->dirCatStr[i];
			*dst++ = mutResult->dirCatStr[i + 1];
		}
	} else {
		*dst++ = '5';
		*dst++ = 'A';
	}

	*dst++ = '&';
	tm_strncpy(dst, "phm=", 4);
	dst += 4;
	if (mutResult->pcode <= 0)
		*dst++ = '0';
	else
		*dst++ = mutResult->pcodeStr;

	*dst++ = '&';
	tm_strncpy(dst, "wrs=", 4);
	dst += 4;
	if (mutResult->score <= 0) {
		*dst++ = '7';
		*dst++ = '1';
	} else {
		*dst++ = mutResult->scoreStr[0];
		if (mutResult->scoreStr[1] != '\0')
			*dst++ = mutResult->scoreStr[1];
		if (mutResult->scoreStr[2] != '\0')
			*dst++ = mutResult->scoreStr[2];
	}

	*outLen = (int32_t)(dst - outBuf);
	*dst = '\0';
	return 0;
}

int32_t wrs_cache_add(const char *url, int32_t urlLen, int32_t ttl)
{
	uint8_t digest[20];
	WrsUrlCacheEntry entry;
	WrsUrlCacheEntry *victim;
	int32_t i;

	sceKernelLockLwMutex(&g_urlCacheMutex, 1, NULL);
	if (sceSha1Digest(url, (SceUInt32)urlLen, digest) < 0)
		return -3;

	tm_memset(&entry, 0, sizeof(entry));
	tm_memcpy(entry.sha1, digest, sizeof(digest));
	entry.ttl = ttl;

	victim = &g_urlCache[0];
	for (i = 1; i < WF_CACHE_ENTRIES; ++i) {
		if (g_urlCache[i].hitCount < victim->hitCount) {
			victim = &g_urlCache[i];
		} else if (g_urlCache[i].hitCount < 0) {
			break;
		}
	}

	*victim = entry;
	sceKernelUnlockLwMutex(&g_urlCacheMutex, 1);
	return 0;
}

int32_t wrs_cache_lookup(const char *url, int32_t urlLen)
{
	uint8_t digest[20];
	int32_t i;

	if (urlLen == 0)
		return 254;
	if (sceSha1Digest(url, (SceUInt32)urlLen, digest) < 0)
		return -3;

	sceKernelLockLwMutex(&g_urlCacheMutex, 1, NULL);
	for (i = 0; i < WF_CACHE_ENTRIES; ++i) {
		if (tm_memcmp(g_urlCache[i].sha1, digest, sizeof(digest)) == 0) {
			++g_urlCache[i].hitCount;
			sceKernelUnlockLwMutex(&g_urlCacheMutex, 1);
			return 1;
		}
	}
	sceKernelUnlockLwMutex(&g_urlCacheMutex, 1);
	return 255;
}

int32_t wrs_cache_clear(void)
{
	sceKernelLockLwMutex(&g_urlCacheMutex, 1, NULL);
	tm_memset(g_urlCache, 0, sizeof(g_urlCache));
	sceKernelUnlockLwMutex(&g_urlCacheMutex, 1);
	return 0;
}
