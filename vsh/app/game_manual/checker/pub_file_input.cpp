#include "pub_crt.h"
#include "pub_file_input.h"

int CFileInput::read(char *data, int size)
{
	int length = 0;

	if (m_returnedNum > 0) {
		length = size;
		if (length >= m_returnedNum)
			length = m_returnedNum;
		PubMemcpy(data, m_returned, length);
		m_returnedNum -= length;
		if (m_returnedNum > 0)
			PubMemmove(m_returned, &m_returned[length], m_returnedNum);
	}
	while (size != length) {
		if (m_position == m_end) {
			m_position %= FILE_INPUT_BUFFER_SIZE;
			m_end = m_position;

			int ret = m_file->read(&m_buffer[m_position],
						 FILE_INPUT_BUFFER_SIZE - m_position);
			if (ret < 0)
				return ret;
			if (ret == 0)
				return length;
			m_end += ret;
		}

		int part = size - length;
		if (part > m_end - m_position)
			part = m_end - m_position;
		PubMemcpy(&data[length], &m_buffer[m_position], part);
		length += part;
		m_position += part;
	}
	return length;
}

int CFileInput::putBack(const char *data, int size)
{
	if (m_returnedNum + size > FILE_INPUT_RETURNED_MAX)
		return -1;
	if (m_returnedNum > 0)
		PubMemmove(&m_returned[size], m_returned, m_returnedNum);
	PubMemcpy(m_returned, data, size);
	m_returnedNum += size;
	return 0;
}
