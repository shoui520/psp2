#include "SqliteCrypto.h"
#include "../IbisMailEngine/PRXMain.h"
#include <vshbridge.h>
#include <string.h>

struct SblAppKeyBuf {
	SceUInt32 size;
	char data[32];
};

static const char s_appKeySeed[16] = "NPXS10072_00001";

SqliteCrypto::SqliteCrypto()
	: m_initialized(false)
{
	memset(&m_aesContext, 0, sizeof(m_aesContext));
}

SqliteCrypto::~SqliteCrypto()
{
}

SqliteCrypto *SqliteCrypto::GetInstance()
{
	static SqliteCrypto s_instance;
	return &s_instance;
}

int SqliteCrypto::ScheduleKey(SceAesContext *ctx, const void *key)
{
	return sceAesScheduleKey(ctx, 128, 128, key);
}

int SqliteCrypto::Initialize()
{
	if (m_initialized)
		return 0;

	SblAppKeyBuf inKey;
	SblAppKeyBuf outKey;
	email_memset(&inKey, 0, sizeof(inKey));
	email_memset(&outKey, 0, sizeof(outKey));

	inKey.size = 16;
	email_memcpy(inKey.data, s_appKeySeed, 16);

	int err = vshSblSsGenerateAppKey(&inKey, &outKey);
	if (err < 0)
		return err;

	err = sceAesScheduleKey(&m_aesContext, 128, 128, outKey.data);
	if (err < 0)
		return err;

	m_initialized = true;
	return err;
}

int SqliteCrypto::Encrypt(SceAesContext *ctx, unsigned int inLen, const char *in, unsigned int outLen, char *out)
{
	if (!m_initialized)
		return static_cast<int>(0x80106A01u);
	if (inLen != outLen)
		return static_cast<int>(0x80106A03u);
	if ((inLen & 0xFu) != 0)
		return static_cast<int>(0x80106A03u);

	unsigned int blocks = inLen >> 4;
	int err = 0;
	for (unsigned int i = 0; i < blocks; ++i) {
		char inBlock[16];
		char outBlock[16];
		email_memset(inBlock, 0, sizeof(inBlock));
		email_memset(outBlock, 0, sizeof(outBlock));
		email_memcpy(inBlock, in, sizeof(inBlock));
		err = sceAesEncrypt(ctx, inBlock, outBlock);
		if (err < 0)
			break;
		email_memcpy(out, outBlock, sizeof(outBlock));
		in += 16;
		out += 16;
	}
	return err;
}

int SqliteCrypto::Decrypt(SceAesContext *ctx, unsigned int inLen, const char *in, unsigned int outLen, char *out)
{
	if (!m_initialized)
		return static_cast<int>(0x80106A01u);
	if (inLen != outLen)
		return static_cast<int>(0x80106A03u);
	if ((inLen & 0xFu) != 0)
		return static_cast<int>(0x80106A03u);

	unsigned int blocks = inLen >> 4;
	int err = 0;
	for (unsigned int i = 0; i < blocks; ++i) {
		char inBlock[16];
		char outBlock[16];
		email_memset(inBlock, 0, sizeof(inBlock));
		email_memset(outBlock, 0, sizeof(outBlock));
		email_memcpy(inBlock, in, sizeof(inBlock));
		err = sceAesDecrypt(ctx, inBlock, outBlock);
		if (err < 0)
			break;
		email_memcpy(out, outBlock, sizeof(outBlock));
		in += 16;
		out += 16;
	}
	return err;
}
