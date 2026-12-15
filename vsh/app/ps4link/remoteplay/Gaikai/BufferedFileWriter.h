#ifndef GAIKAI_BUFFERED_FILE_WRITER_H
#define GAIKAI_BUFFERED_FILE_WRITER_H

#include "GaikaiQueue.h"
#include "Thread.h"

#include <stddef.h>
#include <fstream>
#include <string>

class BufferedFileWriter {
public:
	struct BufferChunk {
		char *data;
		size_t size;

		explicit BufferChunk(size_t capacity)
			: data(new char[capacity]),
			  size(0)
		{
		}

		~BufferChunk()
		{
			if (data != NULL) {
				delete[] data;
				data = NULL;
			}
		}
	};

	BufferedFileWriter(const std::string &filename, size_t chunkSize);
	~BufferedFileWriter();

	bool open();
	void close();
	void write(const void *data, size_t size);
	void setStreamBuffer(size_t size);

private:
	void writeLoop();
	static void *threadFunc(void *arg);

	std::string m_filename;
	std::ofstream m_stream;
	GaikaiQueue<BufferChunk *> m_queue;
	BufferChunk *m_currentChunk;
	size_t m_chunkSize;
	GaikaiThread m_thread;
	bool m_open;
	char *m_streamBuf;
};

#endif
