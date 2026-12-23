/* A stream read through a buffer, into which a few bytes can be put back. */
#ifndef CHECKER_PUB_INPUT_H
#define CHECKER_PUB_INPUT_H

#include <stdint.h>
#include "pub_stream.h"

#define INPUT_BUFFER_SIZE	256
#define INPUT_RETURNED_MAX	16

class CInput {
public:
	CInput(CStream *stream) : m_stream(stream), m_position(0), m_end(0), m_returnedNum(0)
	{
	}

	/* the number of the bytes read, less than asked for at the end; negative for an error */
	int read(char *data, int size);
	int putBack(const char *data, int size);
	int peek(char *data, int size)
	{
		int ret = read(data, size);

		if (ret > 0 && putBack(data, ret) != 0)
			ret = -1;
		return ret;
	}

	CStream *m_stream;
	char m_buffer[INPUT_BUFFER_SIZE];
	char m_returned[INPUT_RETURNED_MAX];
	int m_position;
	int m_end;
	int m_returnedNum;
};

#endif
