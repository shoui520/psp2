#include "BufferedFileWriter.h"

#include <string.h>

BufferedFileWriter::BufferedFileWriter(const std::string &filename, size_t chunkSize)
	: m_filename(filename),
	  m_stream(),
	  m_queue(0),
	  m_currentChunk(new BufferChunk(chunkSize)),
	  m_chunkSize(chunkSize),
	  m_thread("BufferedFileWriter", 0, 0, 0x8000),
	  m_open(false),
	  m_streamBuf(NULL)
{
}

void BufferedFileWriter::close()
{
	m_open = false;
	if (m_currentChunk != NULL) {
		if (!m_queue.push(m_currentChunk)) {
			delete m_currentChunk;
		}
		m_currentChunk = NULL;
	}
	m_queue.close();
	m_thread.join();
	if (m_stream.good()) {
		m_stream.close();
	}
}

BufferedFileWriter::~BufferedFileWriter()
{
	if (m_open) {
		close();
	}
	BufferChunk *chunk = NULL;
	while (m_queue.pop(&chunk, 0)) {
		delete chunk;
	}
	if (m_currentChunk != NULL) {
		delete m_currentChunk;
	}
	m_currentChunk = NULL;
	delete[] m_streamBuf;
	m_streamBuf = NULL;
}

bool BufferedFileWriter::open()
{
	if (m_open) {
		return false;
	}
	m_stream.open(m_filename.c_str(), std::ios::out | std::ios::binary | std::ios::trunc);
	if (m_stream.good()) {
		m_open = true;
		m_thread.start(threadFunc, this);
		return true;
	}
	return false;
}

void BufferedFileWriter::write(const void *data, size_t size)
{
	if (!m_open) {
		return;
	}
	const char *src = static_cast<const char *>(data);
	size_t remaining = size;
	while (remaining != 0) {
		size_t toCopy = m_chunkSize - m_currentChunk->size;
		if (remaining < toCopy) {
			toCopy = remaining;
		}
		memcpy(m_currentChunk->data + m_currentChunk->size, src, toCopy);
		m_currentChunk->size += toCopy;
		remaining -= toCopy;
		src += toCopy;
		if (m_currentChunk->size >= m_chunkSize) {
			m_queue.push(m_currentChunk);
			m_currentChunk = NULL;
			m_currentChunk = new BufferChunk(m_chunkSize);
		}
	}
}

void BufferedFileWriter::setStreamBuffer(size_t size)
{
	if (m_stream.good()) {
		if (m_streamBuf != NULL) {
			delete[] m_streamBuf;
			m_streamBuf = NULL;
		}
		if (size != 0) {
			m_streamBuf = new char[size];
		}
		m_stream.rdbuf()->pubsetbuf(m_streamBuf, static_cast<std::streamsize>(size));
	}
}

void BufferedFileWriter::writeLoop()
{
	BufferChunk *chunk = NULL;
	while (m_queue.pop(&chunk, -1)) {
		if (chunk->data != NULL && chunk->size != 0) {
			m_stream.write(chunk->data, static_cast<std::streamsize>(chunk->size));
		}
		delete chunk;
	}
}

void *BufferedFileWriter::threadFunc(void *arg)
{
	static_cast<BufferedFileWriter *>(arg)->writeLoop();
	return NULL;
}
