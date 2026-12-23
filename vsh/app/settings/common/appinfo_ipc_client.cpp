/*
 * SceShellSvc AppInfoDB async IPC client helpers (0x811886d0..0x81188a94 CEX/TOOL).
 */
#include "appinfo_ipc_client.h"

#include <vsh/lowlayer/src/shell_svc/shell_svc_client.h>
#include "lsdb_keys.h"

namespace {

enum {
	APPINFO_IPC_SHELL_EVENT = 2,
	APPINFO_IPC_METHOD_SET_KEY_REQ = 0x90004,
	APPINFO_IPC_METHOD_SET_KEY_RES = 0x90005,
	APPINFO_IPC_METHOD_UPDATE_CFG_REQ = 0x90006,
	APPINFO_IPC_METHOD_UPDATE_CFG_RES = 0x90007
};

struct AppInfoIpcSetKeyReq {
	uint32_t key;
	int32_t type;
	SceInt64 intVal;
	SceInt64 mask;
};

struct AppInfoIpcUpdateCfgReq {
	int32_t key;
	int32_t mode;
	SceInt64 bits;
	SceInt64 mask;
};

/* 0x811888a8 */
static __attribute__((noinline)) int32_t invokeSetKeyAsync(
	IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev,
	const char *titleId, uint32_t key, int32_t type,
	SceInt64 intVal, const char *strVal, SceInt64 mask)
{
	AppInfoIpcSetKeyReq req;
	req.key = key;
	req.type = type;
	req.intVal = intVal;
	req.mask = mask;

	IPMI::DataInfo inData[3];
	inData[0].pData = &req;
	inData[0].dataSize = sizeof(req);

	const char *p = titleId;
	uint32_t len = 0;
	while (*p != '\0') {
		++p;
		++len;
	}
	inData[1].pData = titleId;
	inData[1].dataSize = len + 1;

	const char *sp = strVal;
	uint32_t slen = 0;
	while (*sp != '\0') {
		++sp;
		++slen;
	}
	inData[2].pData = strVal;
	inData[2].dataSize = slen + 1;

	int32_t ret = client->invokeAsyncMethod(
		APPINFO_IPC_METHOD_SET_KEY_REQ, inData, 3, reqId, ev);
	if (ret == 0)
		ret = 0;
	return ret;
}

/* 0x81188978 */
static __attribute__((noinline)) int32_t getSetKeyResult(IPMI::Client *client, int reqId)
{
	int res = 0;
	int32_t ret = client->tryGetResult(APPINFO_IPC_METHOD_SET_KEY_RES, reqId, &res, NULL, 0);
	if (ret == 0)
		ret = res;
	return ret;
}

/* 0x811889ba */
static __attribute__((noinline)) int32_t invokeUpdateCfgAsync(
	IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev,
	int32_t key, int32_t mode, SceInt64 bits, const char *strVal, SceInt64 mask)
{
	AppInfoIpcUpdateCfgReq req;
	req.key = key;
	req.mode = mode;
	req.bits = bits;
	req.mask = mask;

	IPMI::DataInfo inData[2];
	inData[0].pData = &req;
	inData[0].dataSize = sizeof(req);

	const char *sp = strVal;
	uint32_t slen = 0;
	while (*sp != '\0') {
		++sp;
		++slen;
	}
	inData[1].pData = strVal;
	inData[1].dataSize = slen + 1;

	int32_t ret = client->invokeAsyncMethod(
		APPINFO_IPC_METHOD_UPDATE_CFG_REQ, inData, 2, reqId, ev);
	if (ret == 0)
		ret = 0;
	return ret;
}

/* 0x81188a52 */
static __attribute__((noinline)) int32_t getUpdateCfgResult(IPMI::Client *client, int reqId)
{
	int res = 0;
	int32_t ret = client->tryGetResult(APPINFO_IPC_METHOD_UPDATE_CFG_RES, reqId, &res, NULL, 0);
	if (ret == 0)
		ret = res;
	return ret;
}

} /* namespace */

/* 0x811886d0 */
int32_t appInfoIpcSetAppInfoValueEx(const paf::string *titleId, uint32_t key,
				    const LsdbValue *value, SceInt64 mask, int32_t flags)
{
	(void)flags;
	int reqId = -1;
	IPMI::Client *client = SceShellSvc_B31E7F1C();
	IPMI::EventFlagInfo ev;
	SceShellSvc_A0B067AC(&ev, APPINFO_IPC_SHELL_EVENT);

	SceInt64 intVal = 0;
	if (value->type == LSDB_VALUE_INTEGER)
		intVal = value->integer;

	const char *strVal = "";
	if (value->type == LSDB_VALUE_TEXT && value->text != NULL)
		strVal = value->text->c_str();

	int32_t ret = invokeSetKeyAsync(client, &reqId, &ev, titleId->c_str(), key,
					value->type, intVal, strVal, mask);
	if (ret == 0) {
		ret = SceShellSvc_8D4F9F2E(APPINFO_IPC_SHELL_EVENT, NULL);
		if (ret == 0) {
			client = SceShellSvc_B31E7F1C();
			ret = getSetKeyResult(client, reqId);
		}
	}
	return ret;
}

/* 0x81188788 */
int32_t appInfoIpcSetAppInfoValue(const paf::string *titleId, uint32_t key,
				  const LsdbValue *value, SceInt64 mask)
{
	return appInfoIpcSetAppInfoValueEx(titleId, key, value, mask, 1);
}

/* 0x811887a2 */
int32_t appInfoIpcUpdateConfigBits(int32_t key, SceInt64 bits, SceInt64 mask)
{
	int reqId = -1;
	IPMI::Client *client = SceShellSvc_B31E7F1C();
	IPMI::EventFlagInfo ev;
	SceShellSvc_A0B067AC(&ev, APPINFO_IPC_SHELL_EVENT);

	int32_t ret = invokeUpdateCfgAsync(client, &reqId, &ev, key, 0, bits, "", mask);
	if (ret == 0) {
		ret = SceShellSvc_8D4F9F2E(APPINFO_IPC_SHELL_EVENT, NULL);
		if (ret == 0) {
			client = SceShellSvc_B31E7F1C();
			ret = getUpdateCfgResult(client, reqId);
		}
	}
	return ret;
}
