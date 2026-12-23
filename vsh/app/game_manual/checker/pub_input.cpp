#include <std/string.h>
#include "pub_input.h"

int CInput::read(char *data, int size)
{
	int length = 0;

	if (m_returnedNum > 0) {
		length = size;
		if (length >= m_returnedNum)
			length = m_returnedNum;
		sce_paf_memcpy(data, m_returned, length);
		m_returnedNum -= length;
		if (m_returnedNum > 0)
			sce_paf_memmove(m_returned, &m_returned[length], m_returnedNum);
	}
	while (size != length) {
		if (m_position == m_end) {
			m_position %= INPUT_BUFFER_SIZE;
			m_end = m_position;

			int ret = m_stream->read(&m_buffer[m_position],
						 INPUT_BUFFER_SIZE - m_position);
			if (ret < 0)
				return ret;
			if (ret == 0)
				return length;
			m_end += ret;
		}

		int part = size - length;
		if (part > m_end - m_position)
			part = m_end - m_position;
		sce_paf_memcpy(&data[length], &m_buffer[m_position], part);
		length += part;
		m_position += part;
	}
	return length;
}

int CInput::putBack(const char *data, int size)
{
	if (m_returnedNum + size > INPUT_RETURNED_MAX)
		return -1;
	if (m_returnedNum > 0)
		sce_paf_memmove(&m_returned[size], m_returned, m_returnedNum);
	sce_paf_memcpy(m_returned, data, size);
	m_returnedNum += size;
	return 0;
}
