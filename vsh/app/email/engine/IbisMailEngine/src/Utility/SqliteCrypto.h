#pragma once

#include <sbl/libaes.h>

class SqliteCrypto {
public:
	virtual ~SqliteCrypto();

	static SqliteCrypto *GetInstance();

	int Initialize();
	int ScheduleKey(SceAesContext *ctx, const void *key);
	int Encrypt(SceAesContext *ctx, unsigned int inLen, const char *in, unsigned int outLen, char *out);
	int Decrypt(SceAesContext *ctx, unsigned int inLen, const char *in, unsigned int outLen, char *out);

	SceAesContext *GetMasterContext() { return &m_aesContext; }

private:
	SqliteCrypto();

	bool m_initialized;
	SceAesContext m_aesContext;
};
