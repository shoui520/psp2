#include "MessageDigest.h"
#include "../IbisMailEngine/PRXMain.h"

IbisMd5MessageDigest::IbisMd5MessageDigest()
{
	m_context = new SceMd5Context();
	m_error = sceMd5BlockInit(m_context);
}

IbisMd5MessageDigest::~IbisMd5MessageDigest()
{
	if (m_context) {
		delete m_context;
		m_context = NULL;
	}
}

int IbisMd5MessageDigest::Update(const char *data, int offset, int length)
{
	if (!data || length <= 0)
		return static_cast<int>(0x80106A03u);
	if (m_error != 0)
		return m_error;
	m_error = sceMd5BlockUpdate(m_context, data + offset, static_cast<SceUInt32>(length));
	if (m_error != 0)
		return m_error;
	return 0;
}

int IbisMd5MessageDigest::Update(const StringBase *text)
{
	if (!text || text->GetLength() <= 0)
		return static_cast<int>(0x80106A03u);
	return Update(text->GetString(), 0, text->GetLength());
}

int IbisMd5MessageDigest::Update(IbisInputStream *stream)
{
	if (!stream)
		return static_cast<int>(0x80106A03u);
	if (m_error != 0)
		return m_error;
	char buf[256];
	int n;
	while ((n = stream->Read(buf, 0, sizeof(buf))) > 0) {
		m_error = sceMd5BlockUpdate(m_context, buf, static_cast<SceUInt32>(n));
		if (m_error != 0)
			return m_error;
	}
	return 0;
}

int IbisMd5MessageDigest::GetDigestLength()
{
	return SCE_MD5_DIGEST_SIZE;
}

int IbisMd5MessageDigest::Digest(char *out, int offset, int length)
{
	if (!out || static_cast<unsigned int>(length) < SCE_MD5_DIGEST_SIZE)
		return static_cast<int>(0x80106A03u);
	SceUChar8 digest[SCE_MD5_DIGEST_SIZE];
	sceMd5BlockResult(m_context, digest);
	if (m_error != 0)
		return m_error;
	email_memcpy(out + offset, digest, SCE_MD5_DIGEST_SIZE);
	return 0;
}
