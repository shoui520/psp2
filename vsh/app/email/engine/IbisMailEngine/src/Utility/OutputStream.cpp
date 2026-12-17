#include "OutputStream.h"

IbisOutputStream::IbisOutputStream()
{
	m_mutex = new IbisMutex("SceEmailEngineOutputStream");
}

IbisOutputStream::~IbisOutputStream()
{
	if (m_mutex) {
		delete m_mutex;
		m_mutex = NULL;
	}
}

int IbisOutputStream::Write(const char *, int, int)
{
	return 0;
}

void IbisOutputStream::Close()
{
}

void IbisOutputStream::Flush()
{
}
