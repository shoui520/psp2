/* A file read through a buffer, into which a few bytes can be put back. */
#ifndef CHECKER_PUB_FILE_INPUT_H
#define CHECKER_PUB_FILE_INPUT_H

#include "pub_fs.h"

#define FILE_INPUT_BUFFER_SIZE		256
#define FILE_INPUT_RETURNED_MAX		16

class CFileInput {
public:
	CFileInput(CFile *file) : m_file(file), m_position(0), m_end(0), m_returnedNum(0)
	{
	}

	int read(char *data, int size);
	int putBack(const char *data, int size);
	int peek(char *data, int size)
	{
		int ret = read(data, size);

		if (ret > 0 && putBack(data, ret) != 0)
			ret = -1;
		return ret;
	}

	CFile *m_file;
	char m_buffer[FILE_INPUT_BUFFER_SIZE];
	char m_returned[FILE_INPUT_RETURNED_MAX];
	int m_position;
	int m_end;
	int m_returnedNum;
};

#endif
