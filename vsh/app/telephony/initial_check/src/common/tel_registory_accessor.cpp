/*
 * tel_registory_accessor.cpp: SceRegistryMgr user accessor wrapper
 * (3.650.011-CEX: 0x8100791c..0x81007bd7).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include "tel_common.h"

extern "C" {
extern int sceRegMgrGetKeyInt(const char *category, const char *name, int *buf);
extern int sceRegMgrGetKeyStr(const char *category, const char *name, char *buf,
			      SceSize size);
extern int sceRegMgrGetKeyBin(const char *category, const char *name, void *buf,
			      SceSize size);
extern int sceRegMgrSetKeyInt(const char *category, const char *name, int buf);
extern int sceRegMgrSetKeyStr(const char *category, const char *name, const char *buf,
			      SceSize size);
extern int sceRegMgrSetKeyBin(const char *category, const char *name, const void *buf,
			      SceSize size);
}

extern void shellRegMgrLogError(int err, int flag);

namespace telephony {

TelRegistoryAccessor::TelRegistoryAccessor()
	: m_category()
{
}

TelRegistoryAccessor::~TelRegistoryAccessor()
{
}

TelephonyResult TelRegistoryAccessor::Open(const paf::string &category)
{
	m_category = category;
	return TelephonyResult(TEL_OK);
}

TelephonyResult TelRegistoryAccessor::Close()
{
	m_category = "";
	return TelephonyResult(TEL_OK);
}

TelephonyResult TelRegistoryAccessor::GetInt(const paf::string &key, int *outValue)
{
	int err = sceRegMgrGetKeyInt(m_category.c_str(), key.c_str(), outValue);
	if (err != 0) {
		shellRegMgrLogError(err, 1);
		return TelephonyResult(TEL_ERR_FAILED);
	}
	return TelephonyResult(TEL_OK);
}

TelephonyResult TelRegistoryAccessor::GetFloat(const paf::string &key, float *outValue)
{
	return GetBinary(key, outValue, sizeof(float));
}

TelephonyResult TelRegistoryAccessor::GetString(const paf::string &key, paf::string *outValue)
{
	char *buf = (char *)telMalloc(256);
	if (buf == NULL)
		return TelephonyResult(TEL_ERR_NO_MEMORY);

	sce_paf_memset(buf, 0, 256);
	int err = sceRegMgrGetKeyStr(m_category.c_str(), key.c_str(), buf, 256);
	TelephonyResult res(TEL_OK);
	if (err != 0) {
		shellRegMgrLogError(err, 1);
		res = TelephonyResult(TEL_ERR_FAILED);
	} else {
		*outValue = telFormatString("%s", buf);
	}
	telFree(buf);
	return res;
}

__attribute__((noinline))
TelephonyResult TelRegistoryAccessor::GetBinary(const paf::string &key, void *outBuf, SceSize size)
{
	int err = sceRegMgrGetKeyBin(m_category.c_str(), key.c_str(), outBuf, size);
	if (err != 0) {
		shellRegMgrLogError(err, 1);
		return TelephonyResult(TEL_ERR_FAILED);
	}
	return TelephonyResult(TEL_OK);
}

TelephonyResult TelRegistoryAccessor::SetInt(const paf::string &key, int value)
{
	int err = sceRegMgrSetKeyInt(m_category.c_str(), key.c_str(), value);
	if (err != 0) {
		shellRegMgrLogError(err, 1);
		return TelephonyResult(TEL_ERR_FAILED);
	}
	return TelephonyResult(TEL_OK);
}

TelephonyResult TelRegistoryAccessor::SetFloat(const paf::string &key, float value)
{
	return SetBinary(key, &value, sizeof(float));
}

TelephonyResult TelRegistoryAccessor::SetString(const paf::string &key, const paf::string &value,
						SceSize maxSize)
{
	SceSize len = value.size() + 1;
	if (len > maxSize)
		len = maxSize;
	int err = sceRegMgrSetKeyStr(m_category.c_str(), key.c_str(), value.c_str(), len);
	if (err != 0) {
		shellRegMgrLogError(err, 1);
		return TelephonyResult(TEL_ERR_FAILED);
	}
	return TelephonyResult(TEL_OK);
}

__attribute__((noinline))
TelephonyResult TelRegistoryAccessor::SetBinary(const paf::string &key, const void *buf, SceSize size)
{
	int err = sceRegMgrSetKeyBin(m_category.c_str(), key.c_str(), buf, size);
	if (err != 0) {
		shellRegMgrLogError(err, 1);
		return TelephonyResult(TEL_ERR_FAILED);
	}
	return TelephonyResult(TEL_OK);
}

} /* namespace telephony */
