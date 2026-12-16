#include "web_filtering_internal.h"
#include <stdio.h>
#include <kernel/threadmgr.h>

extern "C" {
typedef struct LdTlsDescRegionInfo LdTlsDescRegionInfo;
const LdTlsDescRegionInfo *_sceLdTlsModuleInfo = NULL;
}

static uint8_t g_filteringEnabled = 0;
static uint8_t g_ecCheckPending = 0;
static int32_t g_activeQueryType = 0;
static SceKernelLwMutexWork g_tsatpWbMutex;
static char g_tsatpWorkBuf[0x2000];

class WebFilteringTsatpInit {
public:
	WebFilteringTsatpInit()
	{
		wrs_mgr_init();
		g_ecCheckPending = 1;
		tm_memset(g_tsatpWorkBuf, 0, sizeof(g_tsatpWorkBuf));
		g_activeQueryType = 0;
		sceKernelCreateLwMutex(&g_tsatpWbMutex, "SceFilteringTsatpWbMutex", 0, 0, NULL);
	}

	~WebFilteringTsatpInit()
	{
		wrs_mgr_term();
		sceKernelDeleteLwMutex(&g_tsatpWbMutex);
	}
};

static WebFilteringTsatpInit g_webFilteringInit;

extern "C" {

const char *SceWebFiltering_1CF343FB(void)
{
	return tm_wrs_get_version();
}

int32_t SceWebFiltering_4A917646(uint32_t featureFlags)
{
	if ((featureFlags & 1U) != 0) {
		printf("%s(): ON>enable all filtering functions\n", "sceFilteringSetFeature");
		g_filteringEnabled = 1;
	} else if ((featureFlags & 0x80000001U) != 0) {
		printf("%s(): OFF>disable all filtering functions\n", "sceFilteringSetFeature");
		g_filteringEnabled = 0;
	}
	return 0;
}

char *SceWebFiltering_6D231FBC(void)
{
	return wrs_get_first_access_url();
}

int32_t SceWebFiltering_45C62364(int32_t serviceMode)
{
	return wrs_set_service_mode(serviceMode);
}

int32_t SceWebFiltering_BFFD2DB1(void)
{
	return wrs_cache_clear();
}

int32_t SceWebFiltering_4E75F547(int32_t isMainFrame, const char *url,
                                 char *outUrl, uint32_t outUrlSize,
                                 uint32_t *outUrlLen, int32_t *outAllow)
{
	if (outUrlSize < WF_URL_BUF_MIN) {
		*outAllow = 1;
		tm_strncpy(outUrl, url, (int32_t)outUrlSize);
		return -1;
	}

	int32_t urlLen = tm_strnlen(url, (int32_t)WF_URL_BUF_MIN);
	if (g_filteringEnabled == 0 || wrs_get_service_mode() == 0 ||
	    wrs_is_excluded_extension(url, urlLen) != 0) {
		*outAllow = 1;
		tm_strncpy(outUrl, url, (int32_t)outUrlSize);
		return 0;
	}

	if (isMainFrame != 0)
		wrs_set_first_access_url(url);

	int32_t queryType;
	if (g_ecCheckPending != 0 && wrs_is_ec_expired() != 0 &&
	    wrs_is_reg_server_url(url) == 0) {
		g_ecCheckPending = 0;
		if (wrs_get_service_mode() == 0) {
			*outAllow = 1;
			tm_strncpy(outUrl, url, (int32_t)outUrlSize);
			return 0;
		}
		queryType = WF_WRS_QUERY_EC;
	} else {
		if (wrs_get_service_mode() == 0) {
			*outAllow = 1;
			tm_strncpy(outUrl, url, (int32_t)outUrlSize);
			return 0;
		}
		int32_t shortLen = tm_strnlen(url, 2048);
		if (wrs_cache_lookup(url, shortLen) == 1) {
			*outAllow = 1;
			tm_strncpy(outUrl, url, (int32_t)outUrlSize);
			return 0;
		}
		queryType = WF_WRS_QUERY_URL;
	}

	int32_t reqRet = tm_wrs_build_request(queryType, url, outUrl, outUrlSize, outUrlLen);
	if (reqRet != 0) {
		*outAllow = 1;
		tm_strncpy(outUrl, url, (int32_t)outUrlSize);
		return reqRet;
	}

	*outAllow = 0;
	outUrl[*outUrlLen] = '\0';
	g_activeQueryType = queryType;
	return 0;
}

int32_t SceWebFiltering_DB3F1F97(const char *statusLine, uint32_t statusLen,
                                 const char *body, uint32_t bodyLen,
                                 const char *origUrl, char *outUrl,
                                 uint32_t outUrlSize, int32_t *outUrlLen)
{
	WrsEcResult ecResult;
	WrsUrlResult urlResult;

	if (outUrlSize < WF_URL_BUF_MIN) {
		tm_strncpy(outUrl, origUrl, (int32_t)outUrlSize);
		return 2;
	}

	sceKernelLockLwMutex(&g_tsatpWbMutex, 1, NULL);

	if (statusLine == NULL && statusLen == 0 && body == NULL && bodyLen == 0) {
		if (g_activeQueryType == WF_WRS_QUERY_EC) {
			g_activeQueryType = 0;
			tm_strncpy(outUrl, origUrl, (int32_t)outUrlSize);
			*outUrlLen = tm_strnlen(outUrl, (int32_t)WF_URL_BUF_MIN);
			sceKernelUnlockLwMutex(&g_tsatpWbMutex, 1);
			return 1;
		}
		tm_strncpy(outUrl, origUrl, (int32_t)outUrlSize);
		*outUrlLen = tm_strnlen(outUrl, (int32_t)WF_URL_BUF_MIN);
		sceKernelUnlockLwMutex(&g_tsatpWbMutex, 1);
		return 2;
	}

	int32_t httpStatus = tm_http_parse_status(statusLine, statusLen);
	if (httpStatus < 0) {
		if (g_activeQueryType == WF_WRS_QUERY_EC) {
			g_activeQueryType = 0;
			tm_strncpy(outUrl, origUrl, (int32_t)outUrlSize);
			*outUrlLen = tm_strnlen(outUrl, (int32_t)WF_URL_BUF_MIN);
			sceKernelUnlockLwMutex(&g_tsatpWbMutex, 1);
			return 1;
		}
		tm_strncpy(outUrl, origUrl, (int32_t)outUrlSize);
		*outUrlLen = tm_strnlen(outUrl, (int32_t)WF_URL_BUF_MIN);
		sceKernelUnlockLwMutex(&g_tsatpWbMutex, 1);
		return 2;
	}

	tm_memset(g_tsatpWorkBuf, 0, sizeof(g_tsatpWorkBuf));
	tm_memset(&urlResult, 0, sizeof(urlResult));

	switch (g_activeQueryType) {
	case WF_WRS_QUERY_EC: {
		int32_t curService = wrs_get_tm_service();
		g_activeQueryType = 0;
		if (tm_wrs_parse_response(WF_WRS_QUERY_EC, httpStatus, body, bodyLen,
		                          g_tsatpWorkBuf, sizeof(g_tsatpWorkBuf),
		                          &ecResult) != 0) {
			wrs_set_service_mode(curService);
			tm_strncpy(outUrl, origUrl, (int32_t)outUrlSize);
			*outUrlLen = tm_strnlen(outUrl, (int32_t)WF_URL_BUF_MIN);
			sceKernelUnlockLwMutex(&g_tsatpWbMutex, 1);
			return 1;
		}
		wrs_cache_clear();
		wrs_update_ec_ttl(ecResult.ttl);
		if (ecResult.deviceRegistered != 0 && (ecResult.notifyMask & curService) == 0) {
			wrs_set_service_mode(curService);
			tm_strncpy(outUrl, origUrl, (int32_t)outUrlSize);
			*outUrlLen = tm_strnlen(outUrl, (int32_t)WF_URL_BUF_MIN);
			sceKernelUnlockLwMutex(&g_tsatpWbMutex, 1);
			return 1;
		}
		wrs_set_tm_service(curService & ecResult.availableMask);
		wrs_set_service_mode(ecResult.availableMask & curService);
		wrs_build_ec_block_url(&ecResult, g_tsatpWorkBuf, outUrl,
		                       (int32_t)outUrlSize, outUrlLen);
		sceKernelUnlockLwMutex(&g_tsatpWbMutex, 1);
		return 2;
	}
	case WF_WRS_QUERY_URL: {
		if (tm_wrs_parse_response(WF_WRS_QUERY_URL, httpStatus, body, bodyLen,
		                          g_tsatpWorkBuf, sizeof(g_tsatpWorkBuf),
		                          &urlResult) < 0) {
			tm_strncpy(outUrl, origUrl, (int32_t)outUrlSize);
			*outUrlLen = tm_strnlen(outUrl, (int32_t)WF_URL_BUF_MIN);
			sceKernelUnlockLwMutex(&g_tsatpWbMutex, 1);
			return 2;
		}
		switch (wrs_is_url_allowed(&urlResult)) {
		case 0:
			wrs_build_cat_block_url(&urlResult, 200, 0, outUrl,
			                        (int32_t)outUrlSize, outUrlLen);
			sceKernelUnlockLwMutex(&g_tsatpWbMutex, 1);
			return 2;
		case 1: {
			tm_strncpy(outUrl, origUrl, (int32_t)outUrlSize);
			int32_t len = tm_strnlen(outUrl, (int32_t)WF_URL_BUF_MIN);
			*outUrlLen = len;
			wrs_cache_add(origUrl, len, urlResult.ttl);
			sceKernelUnlockLwMutex(&g_tsatpWbMutex, 1);
			return 2;
		}
		default:
			break;
		}
		break;
	}
	default:
		break;
	}

	tm_strncpy(outUrl, origUrl, (int32_t)outUrlSize);
	*outUrlLen = tm_strnlen(outUrl, (int32_t)WF_URL_BUF_MIN);
	sceKernelUnlockLwMutex(&g_tsatpWbMutex, 1);
	return 2;
}

int32_t SceWebFiltering_8843F0EA(void)
{
	return wrs_get_service_mode();
}

} /* extern "C" */
