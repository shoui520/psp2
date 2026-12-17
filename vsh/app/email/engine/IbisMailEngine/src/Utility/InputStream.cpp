#include "InputStream.h"

IbisInputStream::IbisInputStream()
{
	m_mutex = new IbisMutex("SceEmailEngineInputStream");
}

IbisInputStream::~IbisInputStream()
{
	if (m_mutex) {
		delete m_mutex;
		m_mutex = NULL;
	}
}

int IbisInputStream::Read(char *, int, int)
{
	return 0;
}

int IbisInputStream::Read()
{
	return -1;
}

void IbisInputStream::Close()
{
}

int IbisInputStream::Skip(int)
{
	return 0;
}

int IbisInputStream::GetPosition()
{
	return -1;
}

int IbisInputStream::ReadTail(void *, int)
{
	return 0;
}

int IbisInputStream::FilterControlChars(char *dst, const char *src, unsigned int length)
{
	if (!dst || !src || length == 0)
		return 0;
	int outLen = 0;
	for (unsigned int i = 0; i < length; ++i) {
		if (*src >= 0x20) {
			*dst++ = *src;
			++outLen;
		}
		++src;
	}
	return outLen;
}
