#include "Mac.h"
#include "MessageDigest.h"
#include "../IbisMailEngine/PRXMain.h"
#include <scetypes.h>

extern "C" SceInt32 sceHmacMd5Digest(const void *secretkey, SceUInt32 keylen,
				     const void *plain, SceUInt32 datalen, SceUChar8 *digest);

IbisHmacMd5::IbisHmacMd5()
{
	m_buffer = new ByteArrayOutputStream();
	m_error = 0;
}

IbisHmacMd5::~IbisHmacMd5()
{
	if (m_buffer) {
		delete m_buffer;
		m_buffer = NULL;
	}
}

int IbisHmacMd5::Update(const char *data, int offset, int length)
{
	if (m_error != 0)
		return m_error;
	if (!m_buffer) {
		m_error = -1;
		return -1;
	}
	if (!data || length < 0) {
		m_error = static_cast<int>(0x80106A03u);
		return m_error;
	}
	int written = 0;
	while (true) {
		int n = m_buffer->Write(data, offset + written, length - written);
		written += n;
		if (written == length || n == 0)
			break;
		if (n < 0) {
			m_error = n;
			return n;
		}
	}
	return 0;
}

int IbisHmacMd5::Update(IbisInputStream *stream)
{
	if (m_error != 0)
		return m_error;
	if (!m_buffer) {
		m_error = -1;
		return -1;
	}
	if (!stream) {
		m_error = static_cast<int>(0x80106A03u);
		return m_error;
	}
	char buf[256];
	for (;;) {
		int n = stream->Read(buf, 0, sizeof(buf));
		if (n == 0)
			break;
		if (n < 0) {
			m_error = n;
			return n;
		}
		int err = Update(buf, 0, n);
		if (err < 0) {
			m_error = err;
			return err;
		}
	}
	return 0;
}

int IbisHmacMd5::GetMacLength()
{
	return 32;
}

int IbisHmacMd5::DoFinal(char *out, int offset, int length)
{
	if (m_error != 0)
		return m_error;
	SceUChar8 digest[16];
	const char *key = m_key->m_encoded->GetString();
	int keyLen = m_key->m_encoded->GetLength();
	char *data = m_buffer->GetBuffer();
	int dataLen = m_buffer->GetLength();
	int err = sceHmacMd5Digest(key, static_cast<SceUInt32>(keyLen), data, static_cast<SceUInt32>(dataLen), digest);
	if (err != 0) {
		m_error = err;
		return err;
	}
	err = IbisMessageDigest::ToHexString(digest, sizeof(digest), out, offset, length);
	if (err != 0) {
		m_error = err;
		return err;
	}
	return 0;
}
