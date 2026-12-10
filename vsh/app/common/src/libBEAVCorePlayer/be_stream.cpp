/*
 * BECore's stream base classes.
 */
#include "be_os.h"
#include "be_stream.h"

BeStream::BeStream()
{
	m_capabilities = 0;
	g_beOsClib.memset(m_url, 0, sizeof(m_url));
}

BeStream::~BeStream()
{
}

BeRandomAccessStream::BeRandomAccessStream()
{
	m_capabilities |= BE_STREAM_RANDOM_ACCESS;
}
