#include <fw.h>
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/string>
#include <std/string.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <kernel/regmgr.h>
#include "registry_data_accessor.h"

void shellRegMgrLogError(int errorCode, int showErrorDialog);

#define SETTINGS_ERROR_BAD_VALUE (-2146432927) /* 0x80100861 */
#define SETTINGS_RESET_LEVEL 32

enum RegistryValueType {
	REGISTRY_INT,
	REGISTRY_STRING,
	REGISTRY_BINARY
};

static inline paf::string categoryOf(const paf::string &path)
{
	SceSize slash = path.rfind('/', path.length());
	if (slash != paf::string::npos)
		return path.substr(0, slash);
	return paf::string("");
}

static inline int registryResult(int result)
{
	if (result != SCE_OK)
		shellRegMgrLogError(result, 1);
	return result;
}

static inline bool parseInt(const char *text, SceInt32 *value)
{
	char *end;
	long long number = sce_paf_strtoll(text, &end, 10);
	if (*end != '\0' || number < -2147483647LL - 1 || number > 2147483647LL)
		return false;
	*value = (SceInt32)number;
	return true;
}

#if FW_TYPE_TOOL
extern "C" void ScePafAutoTestTty_9E10E873(int32_t type, const char *format, ...);

static inline paf::string selection(const char *key)
{
	paf::string message("select");
	message += sce_paf_strncmp(key, "/CONFIG", 7) == 0 ? key + 7 : key;
	for (SceSize i = 0; i < message.length(); ++i) {
		if (message[i] == '/')
			message[i] = '_';
	}
	message += "_";
	return message;
}
#endif

int RegistryDataAccessor::create()
{
	return SCE_OK;
}

int RegistryDataAccessor::getString(const char *key, char *buf, SceSize size, SceInt32 option)
{
	if (key == NULL || buf == NULL || size == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	paf::string category = categoryOf(key);
	const char *slash = sce_paf_strrchr(key, '/');
	if (*key == '\0' || slash == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	const char *name = slash + 1;
	RegMgrKeyInfo info;
	info.size = sizeof(info);
	info.name = name;
	int ret = sceRegMgrGetKeysInfo(category.c_str(), &info, 1);
	if (ret != SCE_OK)
		return registryResult(ret);
	if (info.type == REGISTRY_INT) {
		int value;
		ret = sceRegMgrGetKeyInt(category.c_str(), name, &value);
		if (ret != SCE_OK)
			return registryResult(ret);
		sce_paf_snprintf(buf, size, "%d", value);
		return SCE_OK;
	}
	if (info.type == REGISTRY_STRING) {
		ret = sceRegMgrGetKeyStr(category.c_str(), name, buf, size);
		if (ret != SCE_OK)
			return registryResult(ret);
		return SCE_OK;
	}
	return SETTINGS_ERROR_BAD_VALUE;
}

int RegistryDataAccessor::getInt(const char *key, SceInt32 *value, SceInt32 option)
{
	if (key == NULL || value == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	paf::string category = categoryOf(key);
	const char *slash = sce_paf_strrchr(key, '/');
	if (*key == '\0' || slash == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	const char *name = slash + 1;
	RegMgrKeyInfo info;
	info.size = sizeof(info);
	info.name = name;
	int ret = sceRegMgrGetKeysInfo(category.c_str(), &info, 1);
	if (ret != SCE_OK)
		return registryResult(ret);
	if (info.type == REGISTRY_INT) {
		ret = sceRegMgrGetKeyInt(category.c_str(), name, value);
		if (ret != SCE_OK)
			return registryResult(ret);
		return SCE_OK;
	}
	if (info.type == REGISTRY_STRING) {
		char text[16];
		ret = sceRegMgrGetKeyStr(category.c_str(), name, text, sizeof(text));
		if (ret != SCE_OK)
			return registryResult(ret);
		if (parseInt(text, value))
			return SCE_OK;
	}
	return SETTINGS_ERROR_BAD_VALUE;
}

int RegistryDataAccessor::getBool(const char *key, bool *value)
{
	if (key == NULL || value == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	paf::string category = categoryOf(key);
	const char *slash = sce_paf_strrchr(key, '/');
	if (*key == '\0' || slash == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	const char *name = slash + 1;
	RegMgrKeyInfo info;
	info.size = sizeof(info);
	info.name = name;
	int ret = sceRegMgrGetKeysInfo(category.c_str(), &info, 1);
	if (ret != SCE_OK)
		return registryResult(ret);
	if (info.type != REGISTRY_INT)
		return SETTINGS_ERROR_BAD_VALUE;
	int number;
	ret = sceRegMgrGetKeyInt(category.c_str(), name, &number);
	if (ret != SCE_OK)
		return registryResult(ret);
	if (number != 0 && number != 1)
		return SETTINGS_ERROR_BAD_VALUE;
	*value = number == 1;
	return SCE_OK;
}

int RegistryDataAccessor::getBinary(const char *key, void *buf, SceSize size)
{
	if (key == NULL || buf == NULL || size == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	paf::string category = categoryOf(key);
	const char *slash = sce_paf_strrchr(key, '/');
	if (*key == '\0' || slash == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	const char *name = slash + 1;
	RegMgrKeyInfo info;
	info.size = sizeof(info);
	info.name = name;
	int ret = sceRegMgrGetKeysInfo(category.c_str(), &info, 1);
	if (ret != SCE_OK)
		return registryResult(ret);
	if (info.type != REGISTRY_BINARY)
		return SETTINGS_ERROR_BAD_VALUE;
	ret = sceRegMgrGetKeyBin(category.c_str(), name, buf, size);
	if (ret != SCE_OK)
		return registryResult(ret);
	return SCE_OK;
}

int RegistryDataAccessor::setString(const char *key, const char *value)
{
	if (key == NULL || value == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
#if FW_TYPE_TOOL
	{
		paf::string message = selection(key);
		message += value;
		ScePafAutoTestTty_9E10E873(3, message.c_str());
	}
#endif
	paf::string category = categoryOf(key);
	const char *slash = sce_paf_strrchr(key, '/');
	if (*key == '\0' || slash == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	const char *name = slash + 1;
	RegMgrKeyInfo info;
	info.size = sizeof(info);
	info.name = name;
	int ret = sceRegMgrGetKeysInfo(category.c_str(), &info, 1);
	if (ret != SCE_OK)
		return registryResult(ret);
	if (info.type == REGISTRY_INT) {
		char *end;
		long long number = sce_paf_strtoll(value, &end, 10);
		if (*end != '\0')
			return SETTINGS_ERROR_BAD_VALUE;
		if (number < -2147483647LL - 1 || number > 2147483647LL)
			return SETTINGS_ERROR_BAD_VALUE;
		ret = sceRegMgrSetKeyInt(category.c_str(), name, (SceInt32)number);
		if (ret != SCE_OK)
			return registryResult(ret);
		return SCE_OK;
	}
	if (info.type == REGISTRY_STRING) {
		SceSize size = sce_paf_strlen(value) + 1;
		ret = sceRegMgrSetKeyStr(category.c_str(), name, value, size);
		if (ret != SCE_OK)
			return registryResult(ret);
		return SCE_OK;
	}
	return SETTINGS_ERROR_BAD_VALUE;
}

int RegistryDataAccessor::setInt(const char *key, SceInt32 value)
{
	if (key == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
#if FW_TYPE_TOOL
	{
		paf::string message = selection(key);
		char text[16];
		sce_paf_snprintf(text, sizeof(text), "%d", value);
		message += text;
		ScePafAutoTestTty_9E10E873(3, message.c_str());
	}
#endif
	paf::string category = categoryOf(key);
	const char *slash = sce_paf_strrchr(key, '/');
	if (*key == '\0' || slash == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	const char *name = slash + 1;
	RegMgrKeyInfo info;
	info.size = sizeof(info);
	info.name = name;
	int ret = sceRegMgrGetKeysInfo(category.c_str(), &info, 1);
	if (ret != SCE_OK)
		return registryResult(ret);
	if (info.type == REGISTRY_INT) {
		ret = sceRegMgrSetKeyInt(category.c_str(), name, value);
		if (ret != SCE_OK)
			return registryResult(ret);
		return SCE_OK;
	}
	if (info.type != REGISTRY_STRING)
		return SETTINGS_ERROR_BAD_VALUE;

	char *text = new char[info.valueSize];
	sce_paf_memset(text, 0, info.valueSize);
	if (sce_paf_snprintf(text, info.valueSize, "%d", value) >= info.valueSize) {
		delete[] text;
		return SETTINGS_ERROR_BAD_VALUE;
	}
	ret = sceRegMgrSetKeyStr(category.c_str(), name, text, info.valueSize);
	delete[] text;
	return registryResult(ret);
}

int RegistryDataAccessor::setBool(const char *key, bool value)
{
	if (key == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	paf::string category = categoryOf(key);
	const char *slash = sce_paf_strrchr(key, '/');
	if (*key == '\0' || slash == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	const char *name = slash + 1;
	RegMgrKeyInfo info;
	info.size = sizeof(info);
	info.name = name;
	int ret = sceRegMgrGetKeysInfo(category.c_str(), &info, 1);
	if (ret != SCE_OK)
		return registryResult(ret);
	if (info.type != REGISTRY_INT)
		return SETTINGS_ERROR_BAD_VALUE;
	ret = sceRegMgrSetKeyInt(category.c_str(), name, value == true);
	if (ret != SCE_OK)
		return registryResult(ret);
	return SCE_OK;
}

int RegistryDataAccessor::setBinary(const char *key, const void *buf, SceSize size)
{
	if (key == NULL || buf == NULL || size == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	paf::string category = categoryOf(key);
	const char *slash = sce_paf_strrchr(key, '/');
	if (*key == '\0' || slash == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	const char *name = slash + 1;
	RegMgrKeyInfo info;
	info.size = sizeof(info);
	info.name = name;
	int ret = sceRegMgrGetKeysInfo(category.c_str(), &info, 1);
	if (ret != SCE_OK)
		return registryResult(ret);
	if (info.type != REGISTRY_BINARY)
		return SETTINGS_ERROR_BAD_VALUE;
	ret = sceRegMgrSetKeyBin(category.c_str(), name, buf, size);
	if (ret != SCE_OK)
		return registryResult(ret);
	return SCE_OK;
}

int RegistryDataAccessor::terminate()
{
	return SCE_OK;
}

int RegistryDataAccessor::remove(const char *category)
{
	if (category == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	int ret = sceRegMgrResetRegistryLv(category, SETTINGS_RESET_LEVEL);
	if (ret != SCE_OK)
		return registryResult(ret);
	return SCE_OK;
}
