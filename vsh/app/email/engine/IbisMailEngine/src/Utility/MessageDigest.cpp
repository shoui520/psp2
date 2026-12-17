#include "MessageDigest.h"
#include "../IbisMailEngine/PRXMain.h"

IbisMessageDigest::IbisMessageDigest()
{
	m_mutex = new IbisMutex("SceEmailEngineMessageDigest");
}

IbisMessageDigest::~IbisMessageDigest()
{
	if (m_mutex) {
		delete m_mutex;
		m_mutex = NULL;
	}
}

IbisMessageDigest *IbisMessageDigest::GetInstance(const char *algorithm)
{
	const int kAlgoIds[2] = { 1, 0 };
	if (!algorithm)
		return NULL;
	const char *kAlgoNames[2] = { "MD5", NULL };
	int len = static_cast<int>(email_strlen(algorithm));
	for (int i = 0; kAlgoNames[i] != NULL; ++i) {
		if (len != static_cast<int>(email_strlen(kAlgoNames[i])))
			continue;
		bool match = true;
		for (int j = 0; j < len; ++j) {
			if (emailToUpper(algorithm[j]) != kAlgoNames[i][j]) {
				match = false;
				break;
			}
		}
		if (!match)
			continue;
		if (kAlgoIds[i] == 1)
			return new IbisMd5MessageDigest();
	}
	return NULL;
}

int IbisMessageDigest::ToHexString(const unsigned char *src, int srcLen, char *dst, int dstOffset, int dstLen)
{
	if (!src || !dst || srcLen < 0 || dstLen < 0)
		return static_cast<int>(0x80106A03u);
	if (dstLen < srcLen * 2)
		return static_cast<int>(0x80106A03u);
	char *out = dst + dstOffset;
	for (int i = 0; i < srcLen; ++i) {
		int hi = (src[i] >> 4) & 0xF;
		out[0] = (hi < 10) ? static_cast<char>(hi + '0') : static_cast<char>(hi + 'W');
		int lo = src[i] & 0xF;
		out[1] = (lo < 10) ? static_cast<char>(lo + '0') : static_cast<char>(lo + 'W');
		out += 2;
	}
	return 0;
}
