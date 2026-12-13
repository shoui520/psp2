/*
 * SceLibLocationPermission (vs0:vsh/shell/liblocation_permission.suprx):
 * Client library for querying per-app location permissions from ur0:shell/db/app.db and
 * updating global/parental/per-app location permissions via "SceLocationPerm" IPMI.
 */
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include "vsh/lowlayer/src/ipmi/client.h"
#include "../../../livespace_db/appinfo_sclient_g.h"

extern "C" {
void lsdbModuleInit(void);
void lsdbModuleTerm(void);
}

int locationPermIpcSetAppStatus(IPMI::Client *client, const char *titleId, int status);
int locationPermIpcGetMainStatus(IPMI::Client *client, int *outStatus);
int locationPermIpcSetMainStatus(IPMI::Client *client, int status);
int locationPermIpcGetParentalStatus(IPMI::Client *client, int *outStatus);
int locationPermIpcSetParentalStatus(IPMI::Client *client, int status);
int locationPermIpcGetGlobalStatus(IPMI::Client *client, int *outStatus);
int locationPermIpcGetAppSetting(IPMI::Client *client, int *outStatus);

#define LOCPERM_ERROR_NULL_ARG		((int)0x801012C0)
#define LOCPERM_ERROR_NO_MEMORY		((int)0x801012C1)
#define LOCPERM_ERROR_OUT_OF_RANGE	((int)0x801012C2)
#define LOCPERM_ERROR_INVALID_ARG	((int)0x801012C3)
#define LOCPERM_ERROR_IPC_FAILED	((int)0x801012CF)

#define LSDB_KEY_LIBLOCATION		0xA9492ECAu

PAF_VECTOR_NOINLINE_PUSH_BACK(LsdbValue, paf::allocator<LsdbValue>)

extern const SceModuleThreadParam sce_module_start_thread_parameter = {
	4, 0, 0x2000, 0, 0
};
extern const SceModuleThreadParam sce_module_stop_thread_parameter = {
	4, 0, 0x2000, 0, 0
};

struct LocationPermissionAppInfo {
	paf::string titleId;
	paf::string title;
	paf::string iconPath;
	int status;
};

class LocationPermissionClient {
public:
	LocationPermissionClient();
	~LocationPermissionClient();

	static __attribute__((noinline)) LocationPermissionClient *GetInstance();
	static __attribute__((noinline)) int DestroyInstance();

	int Connect();
	int GetAppNum(SceUInt32 *outCount);
	int GetAppInfo(SceUInt32 index, LocationPermissionAppInfo *outInfo);
	int SetAppStatus(SceUInt32 index, int status);
	int ResetAppStatus(SceUInt32 index);
	__attribute__((noinline)) int GetMainStatus(int *outStatus);
	__attribute__((noinline)) int SetMainStatus(int status);
	__attribute__((noinline)) int GetParentalStatus(int *outStatus);
	__attribute__((noinline)) int SetParentalStatus(int status);
	__attribute__((noinline)) int GetGlobalStatus(int *outStatus);
	__attribute__((noinline)) int GetAppSetting(int *outStatus);

	IPMI::Client *m_client;
	int m_lsdbReady;
	AppInfoSClientG m_appInfoClient;
	paf::vector<paf::string> m_titleIds;
};

static LocationPermissionClient *s_permClient = NULL;

LocationPermissionClient::LocationPermissionClient()
	: m_client(NULL)
	, m_lsdbReady(0)
	, m_appInfoClient()
	, m_titleIds()
{
	if (m_appInfoClient.Initialize() == 0)
		m_lsdbReady = 1;
	m_titleIds.clear();
}

LocationPermissionClient::~LocationPermissionClient()
{
	m_appInfoClient.Terminate();
	m_titleIds.clear();
	m_lsdbReady = 0;
}

LocationPermissionClient *LocationPermissionClient::GetInstance()
{
	if (s_permClient == NULL)
		s_permClient = new LocationPermissionClient();
	return s_permClient;
}

int LocationPermissionClient::Connect()
{
	int connectRes = 0;
	IPMI::Client::Config cfg;
	sce_paf_strncpy(cfg.serviceName, "SceLocationPerm", sizeof(cfg.serviceName));
	cfg.budget = 2;

	SceSize bufSize = IPMI::Client::getBufferSize(&cfg);
	void *mem = sce_paf_malloc(bufSize);
	if (mem == NULL)
		return LOCPERM_ERROR_NO_MEMORY;

	int ret = IPMI::Client::create(&m_client, &cfg, this, mem);
	if (ret != 0) {
		sce_paf_printf_dummy();
		sce_paf_free(mem);
		return ret;
	}

	ret = m_client->connect(NULL, 0, &connectRes);
	if (ret != 0) {
		int err = LOCPERM_ERROR_IPC_FAILED;

		switch (ret) {
		case (int)0x80020580:
			break;
		case (int)0x80020581:
			err = connectRes;
			break;
		case (int)0x80020583:
			break;
		default:
			break;
		}
		m_client->destroy();
		sce_paf_free(mem);
		return err;
	}
	return 0;
}

int LocationPermissionClient::DestroyInstance()
{
	LocationPermissionClient *inst = s_permClient;
	if (inst != NULL) {
		if (inst->m_client != NULL &&
		    inst->m_client->disconnect() != (int)0x8002050A) {
			inst->m_client->destroy();
			sce_paf_free(inst->m_client);
			inst->m_client = NULL;
		}
		if (s_permClient != NULL)
			delete s_permClient;
		s_permClient = NULL;
	}
	return 0;
}

int LocationPermissionClient::GetAppNum(SceUInt32 *outCount)
{
	*outCount = 0;
	LsdbQueryCondition cond;
	cond.key = 0;
	cond.op = 0;
	cond.next = NULL;

	m_titleIds.clear();

	cond.key = LSDB_KEY_LIBLOCATION;
	cond.op = LSDB_QUERY_OP_BITS;
	cond.mask = 3;

	{
		LsdbValue permDenied;

		permDenied.type = 0;
		permDenied.integer = 2;
		cond.values.push_back(permDenied);
	}
	{
		LsdbValue permAllowed;

		permAllowed.type = 0;
		permAllowed.integer = 3;
		cond.values.push_back(permAllowed);
	}

	int ret = m_appInfoClient.FindTitles(&cond, &m_titleIds, 0);
	if (ret == 0)
		*outCount = (SceUInt32)m_titleIds.size();
	return ret;
}

int LocationPermissionClient::GetAppInfo(SceUInt32 index, LocationPermissionAppInfo *outInfo)
{
	LsdbIconPtr icon(new LsdbIcon());
	LsdbAppInfoPtr appInfo(new LsdbAppInfo());

	if (index >= m_titleIds.size())
		return LOCPERM_ERROR_OUT_OF_RANGE;

	int ret = m_appInfoClient.FindTitleIcon(&m_titleIds[index], &icon, false);
	if (ret != 0)
		return ret;

	outInfo->titleId = icon->titleId;
	outInfo->title = icon->title;
	outInfo->iconPath = icon->iconPath;

	ret = m_appInfoClient.GetAppInfo(&m_titleIds[index], &appInfo);
	if (ret == 0) {
		LsdbAppInfo::iterator it = appInfo->find(LSDB_KEY_LIBLOCATION);
		if (it != appInfo->end()) {
			int bits = 0;
			if (it->second.type == 0)
				bits = (int)(it->second.integer & 3);
			switch (bits) {
			case 0:
				outInfo->status = 0;
				break;
			case 1:
				outInfo->status = 1;
				break;
			case 2:
				outInfo->status = 2;
				break;
			case 3:
				outInfo->status = 3;
				break;
			default:
				break;
			}
		}
	}
	return ret;
}

int LocationPermissionClient::SetAppStatus(SceUInt32 index, int status)
{
	LsdbIconPtr icon(new LsdbIcon());

	if (index >= m_titleIds.size())
		return LOCPERM_ERROR_OUT_OF_RANGE;

	char titleIdBuf[129];
	sce_paf_memset(titleIdBuf, 0, sizeof(titleIdBuf));

	int ret = m_appInfoClient.FindTitleIcon(&m_titleIds[index], &icon, false);
	if (ret != 0)
		return ret;

	SceSize len = icon->titleId.size();
	if (len >= 0x80)
		sce_paf_memcpy(titleIdBuf, icon->titleId.c_str(), 0x80);
	else
		sce_paf_memcpy(titleIdBuf, icon->titleId.c_str(), len);

	return locationPermIpcSetAppStatus(m_client, titleIdBuf, status);
}

int LocationPermissionClient::ResetAppStatus(SceUInt32 index)
{
	LsdbIconPtr icon(new LsdbIcon());

	if (index >= m_titleIds.size())
		return LOCPERM_ERROR_OUT_OF_RANGE;

	char titleIdBuf[129];
	sce_paf_memset(titleIdBuf, 0, sizeof(titleIdBuf));

	int ret = m_appInfoClient.FindTitleIcon(&m_titleIds[index], &icon, false);
	if (ret != 0)
		return ret;

	SceSize len = icon->titleId.size();
	if (len >= 0x80)
		sce_paf_memcpy(titleIdBuf, icon->titleId.c_str(), 0x80);
	else
		sce_paf_memcpy(titleIdBuf, icon->titleId.c_str(), len);

	LsdbAppInfoPtr appInfo(new LsdbAppInfo());
	m_appInfoClient.GetAppInfo(&m_titleIds[index], &appInfo);
	LsdbAppInfo::iterator it = appInfo->find(LSDB_KEY_ATTRIBUTE);
	if (it == appInfo->end())
		return LOCPERM_ERROR_IPC_FAILED;

	SceInt64 attr = 0;
	if (it->second.type == 0)
		attr = it->second.integer;

	unsigned int bits = ((unsigned int)attr >> 1) & 3;
	int defaultStatus;
	switch (bits) {
	case 0:
		defaultStatus = 0;
		break;
	case 1:
		defaultStatus = 1;
		break;
	case 2:
		defaultStatus = 2;
		break;
	case 3:
		defaultStatus = 3;
		break;
	default:
		defaultStatus = 0;
		break;
	}

	return locationPermIpcSetAppStatus(m_client, titleIdBuf, defaultStatus);
}

int LocationPermissionClient::GetMainStatus(int *outStatus)
{
	return locationPermIpcGetMainStatus(m_client, outStatus);
}

int LocationPermissionClient::SetMainStatus(int status)
{
	return locationPermIpcSetMainStatus(m_client, status);
}

int LocationPermissionClient::GetParentalStatus(int *outStatus)
{
	return locationPermIpcGetParentalStatus(m_client, outStatus);
}

int LocationPermissionClient::SetParentalStatus(int status)
{
	return locationPermIpcSetParentalStatus(m_client, status);
}

int LocationPermissionClient::GetGlobalStatus(int *outStatus)
{
	return locationPermIpcGetGlobalStatus(m_client, outStatus);
}

int LocationPermissionClient::GetAppSetting(int *outStatus)
{
	return locationPermIpcGetAppSetting(m_client, outStatus);
}

extern "C" {

int SceLibLocationPermission_35A05111(SceUInt32 *outCount)
{
	if (outCount == NULL)
		return LOCPERM_ERROR_NULL_ARG;
	return LocationPermissionClient::GetInstance()->GetAppNum(outCount);
}

int SceLibLocationPermission_04B96CDD(SceUInt32 index, LocationPermissionAppInfo *outInfo)
{
	if (outInfo == NULL)
		return LOCPERM_ERROR_NULL_ARG;
	return LocationPermissionClient::GetInstance()->GetAppInfo(index, outInfo);
}

int SceLibLocationPermission_6ACFB882(SceUInt32 index, int status)
{
	if (status <= 0 || status > 3)
		return LOCPERM_ERROR_INVALID_ARG;
	return LocationPermissionClient::GetInstance()->SetAppStatus(index, status);
}

int SceLibLocationPermission_94C110F2(void)
{
	SceUInt32 count = 0;
	int ret = LocationPermissionClient::GetInstance()->GetAppNum(&count);
	if (ret == 0) {
		for (SceUInt32 i = 0; i < count; i++) {
			ret = LocationPermissionClient::GetInstance()->ResetAppStatus(i);
			if (ret != 0)
				break;
		}
	}
	return ret;
}

int SceLibLocationPermission_3B8D755E(int *outStatus)
{
	if (outStatus == NULL)
		return LOCPERM_ERROR_NULL_ARG;
	return LocationPermissionClient::GetInstance()->GetMainStatus(outStatus);
}

int SceLibLocationPermission_7899CA29(int status)
{
	if (status != 0 && status != 1)
		return LOCPERM_ERROR_INVALID_ARG;
	return LocationPermissionClient::GetInstance()->SetMainStatus(status);
}

int SceLibLocationPermission_810F3D2A(int *outStatus)
{
	if (outStatus == NULL)
		return LOCPERM_ERROR_NULL_ARG;
	return LocationPermissionClient::GetInstance()->GetParentalStatus(outStatus);
}

int SceLibLocationPermission_AB8EBF86(int status)
{
	if (status != 0 && status != 1)
		return LOCPERM_ERROR_INVALID_ARG;
	return LocationPermissionClient::GetInstance()->SetParentalStatus(status);
}

int SceLibLocationPermission_861AB52D(int *outStatus)
{
	if (outStatus == NULL)
		return LOCPERM_ERROR_NULL_ARG;
	return LocationPermissionClient::GetInstance()->GetGlobalStatus(outStatus);
}

int SceLibLocationPermission_EAC9023C(int *outStatus)
{
	if (outStatus == NULL)
		return LOCPERM_ERROR_NULL_ARG;
	return LocationPermissionClient::GetInstance()->GetAppSetting(outStatus);
}

int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	lsdbModuleInit();
	if (s_permClient == NULL)
		s_permClient = new LocationPermissionClient();
	int ret = (s_permClient != NULL) ? s_permClient->Connect() : LOCPERM_ERROR_NO_MEMORY;
	return (ret == 0) ? 0 : 2;
}

int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	LocationPermissionClient::DestroyInstance();
	lsdbModuleTerm();
	return 0;
}

} /* extern "C" */
