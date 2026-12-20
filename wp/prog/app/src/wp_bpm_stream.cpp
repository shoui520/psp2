#include "wp_bpm_stream.h"

WpBpmStream::WpBpmStream()
{
	m_data = 0;
}

WpBpmStream::~WpBpmStream()
{
	m_data = 0;
	loadHeader();
}

void *WpBpmStream::getOffsetPtr(int offset, int size)
{
	(void)size;
	if (m_data == 0)
		return 0;
	return static_cast<uint8_t *>(m_data) + offset;
}

int WpBpmStream::load(const void *data)
{
	if (data == 0)
		return -1;
	m_data = const_cast<void *>(data);
	return loadHeader();
}
