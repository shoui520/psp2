#include "Mac.h"
#include "../IbisMailEngine/PRXMain.h"

IbisKey::~IbisKey()
{
	if (m_encoded) {
		delete m_encoded;
		m_encoded = NULL;
	}
}

SecretKeySpec::SecretKeySpec(const char *data, int offset, int length, const char *)
{
	m_encoded = NULL;
	m_encoded = new StringBase(data + offset, length);
}

SecretKeySpec::~SecretKeySpec()
{
}

const char *SecretKeySpec::GetAlgorithm()
{
	return "MD5";
}

IbisMac::IbisMac()
{
	m_mutex = new IbisMutex("SceEmailEngineMac");
}

IbisMac::~IbisMac()
{
	if (m_mutex) {
		delete m_mutex;
		m_mutex = NULL;
	}
}

IbisMac *IbisMac::GetInstance(const char *)
{
	return new IbisHmacMd5();
}
