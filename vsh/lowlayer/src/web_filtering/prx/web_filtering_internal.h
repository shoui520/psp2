#ifndef VSH_LOWLAYER_WEB_FILTERING_INTERNAL_H
#define VSH_LOWLAYER_WEB_FILTERING_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>

#define WF_WRS_QUERY_EC   1
#define WF_WRS_QUERY_URL  2

#define WF_URL_BUF_MIN    0x2000U
#define WF_FIRST_URL_MAX  3072
#define WF_CACHE_ENTRIES  200

#define WF_REG_KEY_TM_SERVICE    1
#define WF_REG_KEY_EC_TTL        2
#define WF_REG_KEY_TM_SUB_STATUS 3
#define WF_REG_KEY_SYS_LANG      4
#define WF_REG_KEY_FILTER_ENABLE 5
#define WF_REG_KEY_EC_TIMESTAMP  10

#define WF_REG_ID_TM_SERVICE     0x0081649F
#define WF_REG_ID_EC_TTL         0x00068303
#define WF_REG_ID_TM_SUB_STATUS  0x00872621
#define WF_REG_ID_SYS_LANG       0x00100591
#define WF_REG_ID_FILTER_ENABLE  0x00612B3E
#define WF_REG_ID_EC_TIMESTAMP   0x001B2292

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WrsInitConfig {
	const char *buildTag;
	const char *ecHost;
	const char *ecPath;
	const char *ecBlockUrl;
	const char *urlHost;
	const char *catBlockUrl;
	const char *overrideDeviceId;
	const char *productTag;
	const char *customOption;
	const char *extraOption;
} WrsInitConfig;

typedef struct WrsEcServiceLicense {
	uint32_t presentMask;
	char idStr[8];
	uint8_t idLen;
	uint8_t alignBytes[3];
	int32_t serviceId;
	int32_t valid;
	int32_t trial;
	char remainDaysStr[4];
	int32_t remainDaysLen;
	int32_t remainDays;
} WrsEcServiceLicense;

typedef struct WrsEcResult {
	int32_t deviceRegistered;
	int32_t availableMask;
	int32_t notifyMask;
	uint32_t ttl;
	int32_t licenseCount;
	WrsEcServiceLicense licenses[2];
} WrsEcResult;

typedef struct WrsUrlResult {
	char codeStr[8];
	int32_t code;
	char domTypeStr[2];
	int8_t domType;
	char domCatStr[9];
	uint32_t domCat;
	char dirCatStr[8];
	uint32_t dirCat;
	char clStr;
	int8_t cl;
	char pcodeStr;
	int8_t pcode;
	char dirLevelStr[4];
	int32_t dirLevel;
	char ttlStr[12];
	int32_t ttl;
	char scoreStr[4];
	int32_t score;
	char factorStr[4];
	int32_t factor;
} WrsUrlResult;

typedef struct WrsUrlCacheEntry {
	uint8_t sha1[20];
	int32_t ttl;
	int32_t hitCount;
} WrsUrlCacheEntry;

/* wrs_client.c */
char *tm_strncpy(char *dst, const char *src, int32_t maxLen);
int32_t tm_strncmp(const char *lhs, const char *rhs, int32_t maxLen);
int32_t tm_strnlen(const char *str, int32_t maxLen);
void *tm_memset(void *dst, int32_t val, int32_t len);
int32_t tm_memcmp(const void *lhs, const void *rhs, int32_t len);
void *tm_memcpy(void *dst, const void *src, int32_t len);
int32_t tm_wrs_init(const WrsInitConfig *cfg);
const char *tm_wrs_get_version(void);
int32_t tm_des_crypt(const uint8_t *key, const uint8_t *input, uint32_t len,
                     uint8_t *output, char encrypt);
int32_t tm_wrs_build_request(int32_t queryType, const char *url, char *outBuf,
                             uint32_t outBufSize, uint32_t *outLen);
int32_t tm_http_parse_status(const char *statusLine, uint32_t lineLen);
int32_t tm_strtoi(const char *str, int32_t *outConsumed, int32_t isHex);
int32_t tm_xml_find_tag(const char *xml, int32_t xmlLen, const char *tagName,
                        int32_t *outStart, int32_t *outEnd);
int32_t tm_wrs_parse_ec_result(const char *xml, int32_t xmlLen, WrsEcResult *outResult);
int32_t tm_wrs_parse_url_result(const char *xml, int32_t xmlLen, WrsUrlResult *outResult);
int32_t tm_wrs_parse_response(int32_t queryType, int32_t httpStatus, const char *body,
                              uint32_t bodyLen, char *workBuf, uint32_t workBufSize,
                              void *outResult);
int32_t tm_get_device_id(char *outDeviceId);

/* wrs_manager.c */
int32_t wrs_set_service_mode(int32_t serviceMode);
void wrs_mgr_init(void);
int32_t wrs_mgr_term(void);
char *wrs_get_first_access_url(void);
char *wrs_set_first_access_url(const char *url);
int32_t wrs_is_ec_expired(void);
int32_t wrs_is_reg_server_url(const char *url);
int32_t wrs_update_ec_ttl(uint32_t ttl);
int32_t wrs_is_excluded_extension(const char *url, int32_t urlLen);
int32_t wrs_get_tm_service(void);
int32_t wrs_set_tm_service(int32_t value);
int32_t wrs_get_tm_sub_status(void);
int32_t wrs_set_tm_sub_status(int32_t value);
int32_t wrs_get_service_mode(void);
int32_t wrs_is_url_allowed(const WrsUrlResult *result);
int32_t wrs_build_ec_block_url(const WrsEcResult *ecResult, const char *ecHex,
                               char *outBuf, int32_t outBufSize, int32_t *outLen);
int32_t wrs_filter_categories(uint32_t catBits, char *catHexStr, int32_t hexLen);
int32_t wrs_build_cat_block_url(const WrsUrlResult *urlResult, int32_t httpStatus,
                                int32_t hasError, char *outBuf, int32_t outBufSize,
                                int32_t *outLen);
int32_t wrs_cache_add(const char *url, int32_t urlLen, int32_t ttl);
int32_t wrs_cache_lookup(const char *url, int32_t urlLen);
int32_t wrs_cache_clear(void);

/* reg_settings.c */
int32_t wf_reg_get_int(int32_t key, int32_t *outVal);
int32_t wf_reg_set_int(int32_t key, int32_t val);
int32_t wf_reg_get_bin(int32_t key, void *buf, uint32_t size);
int32_t wf_reg_set_bin(int32_t key, const void *buf, uint32_t size);

/* SceRegMgrForGame system param imports */
int32_t sceRegMgrSystemParamGetInt(int32_t id, int32_t *buf);
int32_t sceRegMgrSystemParamSetInt(int32_t id, int32_t val);
int32_t sceRegMgrSystemParamGetBin(int32_t id, void *buf, uint32_t size);
int32_t sceRegMgrSystemParamSetBin(int32_t id, const void *buf, uint32_t size);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
#include <webcore/vita_jsextobj.h>

namespace SceWebCore {

#ifndef SCE_WEB_PLUGIN_MINIMAL
class WebFilteringJSExtObject : public VitaJSExtObject {
public:
	WebFilteringJSExtObject();
	virtual ~WebFilteringJSExtObject();

	virtual void OnInitialize(void);
	virtual uint32_t GetPropertyCount(void);
	virtual VitaJSExtPropertyDesc *GetPropertyDesc(uint32_t index);
	virtual uint32_t GetMethodCount(void);
	virtual VitaJSExtMethodDesc *GetMethodDesc(uint32_t index);

	virtual int32_t GetProperty(int32_t propId, void *outValue, int32_t *outType);
	virtual int32_t SetProperty(int32_t propId, const void *value, int32_t type,
	                            void *context);
	virtual int32_t InvokeMethod(int32_t methodId, const void *args, uint32_t argCount,
	                             void *outResult, int32_t *outType);
};

class WebFilteringJSExtObjectFactory : public VitaJSExtObjectFactory {
public:
	WebFilteringJSExtObjectFactory();

	virtual int32_t IsUrlAllowed(ICEUrl *url);
	virtual int32_t GetAllowedHostCount(void);
	virtual const char *GetAllowedHost(int32_t index);

	static VitaJSExtObject *CreateObjectInstance(void);
};
#endif /* !SCE_WEB_PLUGIN_MINIMAL */

class WebFilteringJSExtPlugin : public IJSExtObjectPlugin {
public:
	WebFilteringJSExtPlugin();
	virtual ~WebFilteringJSExtPlugin();

	virtual void Initialize(void);
	virtual void Finalize(void);
	virtual VitaJSExtObjectFactory *GetFactory(void);

private:
	int32_t m_refCount;
};

class WebPluginBase : public IWebPlugin {
public:
	WebPluginBase();
	virtual ~WebPluginBase();

	virtual void GetModuleHandle(SceUID *outModId, void **outFuncTable);
	virtual void SetModuleHandle(SceUID modId, void *funcTable);

protected:
	SceUID m_modId;
	void *m_funcTable;
};

class WebFilteringPlugin : public WebPluginBase {
public:
	virtual ~WebFilteringPlugin();
	virtual int32_t QueryInterface(uint32_t iid, void **outInterface);
};

} /* namespace SceWebCore */
#endif /* __cplusplus */

#endif /* VSH_LOWLAYER_WEB_FILTERING_INTERNAL_H */
