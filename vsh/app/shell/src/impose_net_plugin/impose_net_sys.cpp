/*
 * SceImposeNet (vs0:vsh/shell/impose_net_plugin.suprx):
 * SceShell NetCtl thin wrappers and SceRegMgr key read/write helpers.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string>
#include "impose_net_plugin.h"

using namespace paf;

/* SceRegMgrGetKeysInfo entry (16 bytes) */
struct RegMgrKeyInfo {
	int32_t size;
	const char *name;
	uint16_t type;
	uint16_t keySize;
	uint32_t reserved;
};

int32_t ImposeNetSysRegisterInetCallback(NetCtlEventCallback cb, void *arg, int32_t *outId)
{
	return SceShell_2E0B6FA6(cb, arg, outId);
}

int32_t ImposeNetSysUnregisterInetCallback(int32_t cid)
{
	return SceShell_B4D888D5(cid);
}

int32_t ImposeNetSysRegisterAdhocCallback(NetCtlEventCallback cb, void *arg, int32_t *outId)
{
	return SceShell_42053414(cb, arg, outId);
}

int32_t ImposeNetSysUnregisterAdhocCallback(int32_t cid)
{
	return SceShell_FDAA5D2E(cid);
}

int32_t ImposeNetSysConnect(const NetCtlNetConfig *cfg)
{
	return SceShell_8C1D932A(cfg);
}

int32_t ImposeNetSysDisconnect(void)
{
	return SceShell_3F41E440();
}

int32_t ImposeNetSysDisconnectAdhoc(void)
{
	return SceShell_C1886828();
}

int32_t ImposeNetSysGetMode(int32_t *outMode)
{
	return SceShell_36788D70(outMode);
}

int32_t ImposeNetSysSetWifiEnabled(int32_t enable)
{
	return SceShell_29A14252(enable);
}

int32_t ImposeNetSysGetWifiEnabled(int32_t *outEnabled)
{
	return SceShell_8858B876(outEnabled);
}

int32_t ImposeNetSysUpdateRegConfig(const NetCtlRegConfig *entries, uint32_t count)
{
	return SceShell_60129092(entries, count);
}

int32_t ImposeNetSysStartScan(const char **ssids, uint32_t count)
{
	return SceShell_449348B6(ssids, count, NULL);
}

int32_t ImposeNetSysGetScanBssidList(SceNetEtherAddr *outList, uint32_t maxCount)
{
	return SceShell_0025417F(outList, maxCount);
}

int32_t ImposeNetSysGetSingleSsidScanInfo(NetCtlScanInfo *outInfo, void *outIe, SceSize *ioIeSize)
{
	return SceShell_05D6FCB0(outInfo, outIe, ioIeSize);
}

int32_t ImposeNetSysGetHiddenScanBssidList(SceNetEtherAddr *outList, uint32_t maxCount)
{
	return SceShell_3059EEBC(outList, maxCount);
}

int32_t ImposeNetSysGetScanInfoByBssid(const SceNetEtherAddr *bssid, NetCtlScanInfo *outInfo,
				       void *outIe, SceSize *ioIeSize)
{
	return SceShell_EC75C2F3(bssid, outInfo, outIe, ioIeSize);
}

int32_t ImposeNetSysGetHiddenScanInfoByBssid(const SceNetEtherAddr *bssid, NetCtlScanInfo *outInfo,
					     void *outIe, SceSize *ioIeSize)
{
	return SceShell_3E737FBE(bssid, outInfo, outIe, ioIeSize);
}

int32_t ImposeNetSysGetEthLinkStatus(int32_t ifId, int32_t *outStatus)
{
	return sceNetEthGetLinkStatus(ifId, outStatus);
}

int32_t ImposeNetRegSetValueByStr(const char *fullPath, const char *valueStr)
{
	if (fullPath == NULL || valueStr == NULL)
		return -1;

	string pathStr(fullPath);
	size_t slashPos = pathStr.rfind('/');
	string category = (slashPos == string::npos) ? string("") : pathStr.substr(0, slashPos);
	const char *lastSlash = sce_paf_strrchr(fullPath, '/');

	if (*fullPath == '\0' || lastSlash == NULL)
		return -1;

	const char *keyName = lastSlash + 1;
	RegMgrKeyInfo info;

	info.size = sizeof(info);
	info.name = keyName;
	int32_t ret = sceRegMgrGetKeysInfo(category.c_str(), &info, 1);

	if (ret != 0)
		return ret;

	if (info.type == 0) {
		char *endPtr = NULL;
		long long parsed = sce_paf_strtoll(valueStr, &endPtr, 10);

		if (*endPtr != '\0')
			return -1;
		if (parsed < -2147483648LL || parsed > 2147483647LL)
			return -1;
		return sceRegMgrSetKeyInt(category.c_str(), keyName, (int32_t)parsed);
	}
	if (info.type == 1) {
		size_t len = sce_paf_strlen(valueStr);

		return sceRegMgrSetKeyStr(category.c_str(), keyName, valueStr, len + 1);
	}
	return -1;
}

int32_t ImposeNetRegGetValueAsStr(const char *fullPath, char *outBuf, uint32_t bufSize)
{
	if (fullPath == NULL || outBuf == NULL || bufSize == 0)
		return -1;

	string pathStr(fullPath);
	size_t slashPos = pathStr.rfind('/');
	string category = (slashPos == string::npos) ? string("") : pathStr.substr(0, slashPos);
	const char *lastSlash = sce_paf_strrchr(fullPath, '/');

	if (*fullPath == '\0' || lastSlash == NULL)
		return -1;

	const char *keyName = lastSlash + 1;
	RegMgrKeyInfo info;

	info.size = sizeof(info);
	info.name = keyName;
	int32_t ret = sceRegMgrGetKeysInfo(category.c_str(), &info, 1);

	if (ret != 0)
		return ret;

	if (info.type == 0) {
		int32_t val = 0;

		ret = sceRegMgrGetKeyInt(category.c_str(), keyName, &val);
		if (ret != 0)
			return ret;
		sce_paf_snprintf(outBuf, bufSize, "%d", val);
		return 0;
	}
	if (info.type == 1)
		return sceRegMgrGetKeyStr(category.c_str(), keyName, outBuf, bufSize);

	return -1;
}

int32_t ImposeNetRegSetValueByInt(const char *fullPath, int32_t value)
{
	if (fullPath == NULL)
		return -1;

	string pathStr(fullPath);
	size_t slashPos = pathStr.rfind('/');
	string category = (slashPos == string::npos) ? string("") : pathStr.substr(0, slashPos);
	const char *lastSlash = sce_paf_strrchr(fullPath, '/');

	if (*fullPath == '\0' || lastSlash == NULL)
		return -1;

	const char *keyName = lastSlash + 1;
	RegMgrKeyInfo info;

	info.size = sizeof(info);
	info.name = keyName;
	int32_t ret = sceRegMgrGetKeysInfo(category.c_str(), &info, 1);

	if (ret != 0)
		return ret;

	if (info.type == 0)
		return sceRegMgrSetKeyInt(category.c_str(), keyName, value);

	if (info.type != 1)
		return -1;

	char *buf = new char[info.keySize];

	sce_paf_memset(buf, 0, info.keySize);
	if (sce_paf_snprintf(buf, info.keySize, "%d", value) >= info.keySize) {
		delete[] buf;
		return -1;
	}
	ret = sceRegMgrSetKeyStr(category.c_str(), keyName, buf, info.keySize);
	delete[] buf;
	return ret;
}

int32_t ImposeNetRegGetValueAsInt(const char *fullPath, int32_t *outValue)
{
	if (fullPath == NULL || outValue == NULL)
		return -1;

	string pathStr(fullPath);
	size_t slashPos = pathStr.rfind('/');
	string category = (slashPos == string::npos) ? string("") : pathStr.substr(0, slashPos);
	const char *lastSlash = sce_paf_strrchr(fullPath, '/');

	if (*fullPath == '\0' || lastSlash == NULL)
		return -1;

	const char *keyName = lastSlash + 1;
	RegMgrKeyInfo info;

	info.size = sizeof(info);
	info.name = keyName;
	int32_t ret = sceRegMgrGetKeysInfo(category.c_str(), &info, 1);

	if (ret != 0)
		return ret;

	if (info.type == 0)
		return sceRegMgrGetKeyInt(category.c_str(), keyName, outValue);

	if (info.type != 1)
		return -1;

	char buf[16];

	ret = sceRegMgrGetKeyStr(category.c_str(), keyName, buf, sizeof(buf));
	if (ret != 0)
		return ret;

	char *endPtr = NULL;
	long long parsed = sce_paf_strtoll(buf, &endPtr, 10);

	if (*endPtr != '\0')
		return -1;
	if (parsed < -2147483648LL || parsed > 2147483647LL)
		return -1;
	*outValue = (int32_t)parsed;
	return 0;
}

int32_t ImposeNetRegSetStr(const char *dir, const char *key, const char *val)
{
	char path[64];

	sce_paf_memset(path, 0, sizeof(path));
	sce_paf_snprintf(path, sizeof(path), "%s%s", dir, key);
	return ImposeNetRegSetValueByStr(path, val);
}

int32_t ImposeNetRegGetStr(const char *dir, const char *key, char *outBuf, uint32_t bufSize)
{
	char path[64];

	sce_paf_memset(path, 0, sizeof(path));
	sce_paf_snprintf(path, sizeof(path), "%s%s", dir, key);
	return ImposeNetRegGetValueAsStr(path, outBuf, bufSize);
}

int32_t ImposeNetRegSetInt(const char *dir, const char *key, int32_t val)
{
	char path[64];

	sce_paf_memset(path, 0, sizeof(path));
	sce_paf_snprintf(path, sizeof(path), "%s%s", dir, key);
	return ImposeNetRegSetValueByInt(path, val);
}

int32_t ImposeNetRegGetInt(const char *dir, const char *key, int32_t *outVal)
{
	char path[64];

	sce_paf_memset(path, 0, sizeof(path));
	sce_paf_snprintf(path, sizeof(path), "%s%s", dir, key);
	return ImposeNetRegGetValueAsInt(path, outVal);
}

int32_t ImposeNetRegResetCategory(const char *dir)
{
	return sceRegMgrResetRegistryLv(dir, 32);
}

int32_t ImposeNetRegGetRegion(void)
{
	return sceRegMgrSrvGetRegion();
}

int32_t ImposeNetRegSetSsid(const char *dir, const char *key, const char *ssid)
{
	char path[64];
	char tmp[36];

	sce_paf_memset(path, 0, sizeof(path));
	sce_paf_snprintf(path, sizeof(path), "%s%s", dir, key);
	sce_paf_memset(tmp, 0, 33);
	sce_paf_memcpy(tmp, ssid, sce_paf_strlen(ssid));
	return ImposeNetRegSetValueByStr(path, ssid);
}
