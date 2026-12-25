#pragma once

#include "data_accessor.h"

class RegistryDataAccessor : public DataAccessor {
public:
	virtual int create();
	virtual int initialize(paf::common::SharedPtr<paf::File>, SceInt32)
	{
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	}
	virtual int getString(const char *key, char *buf, SceSize size, SceInt32 option);
	virtual int getInt(const char *key, SceInt32 *value, SceInt32 option = 1);
	virtual int getBool(const char *key, bool *value);
	virtual int getBinary(const char *key, void *buf, SceSize size);
	virtual int setString(const char *key, const char *value);
	virtual int setInt(const char *key, SceInt32 value);
	virtual int setBool(const char *key, bool value);
	virtual int setBinary(const char *key, const void *buf, SceSize size);
	virtual int terminate();
	virtual int remove(const char *category);
};
