#include "pub_log.h"

#define LOG_BUFFER_SIZE		0x800
#define LOG_LINE_SIZE		0x400
#define LOG_PATH_SIZE		0x100

CFileLog::CFileLog()
	: m_buffer(NULL), m_used(0), m_line(NULL), m_path(NULL), m_file(NULL), m_failed(false)
{
	m_buffer = new char[LOG_BUFFER_SIZE];
	m_line = new char[LOG_LINE_SIZE];
}

int CFileLog::flush()
{
	if (m_file == NULL)
		return -1;

	int ret = -1;
	int size = m_used;
	if (size == m_file->write(m_buffer, size))
		ret = 0;
	m_used = 0;
	return ret;
}

CFileLog::~CFileLog()
{
	flush();
	delete m_file;
	m_file = NULL;
	delete[] m_path;
	m_path = NULL;
	delete[] m_line;
	m_line = NULL;
	delete[] m_buffer;
	m_buffer = NULL;
}

void CFileLog::setPath(const char *path)
{
	if (m_path == NULL) {
		m_path = new char[LOG_PATH_SIZE];
		if (m_path != NULL) {
			PubStrncpy(m_path, path, LOG_PATH_SIZE);
			m_path[LOG_PATH_SIZE - 1] = '\0';
		}
	}
}

int CFileLog::write(const char *text, int size)
{
	int written = 0;

	while (size > 0) {
		if (m_used < LOG_BUFFER_SIZE) {
			int length = LOG_BUFFER_SIZE - m_used;

			if (size < length)
				length = size;
			PubMemcpy(&m_buffer[m_used], text, length);
			m_used += length;
			text += length;
			size -= length;
			written += length;
		}
		if (m_used == LOG_BUFFER_SIZE) {
			if (flush() != 0)
				return -1;
		}
	}
	return written;
}

uint32_t CFileLog::put(CLogMessage *message)
{
	uint32_t code = 0;

	if (m_file == NULL && !m_failed) {
		if (m_path != NULL) {
			m_file = CNativeFs::openFile(m_path, false);
			if (m_file == NULL) {
				uint32_t ret = CLog::put(new CLogMessage(PUB_ERROR_FILE_WRITE, "log",
									 "", 0));

				if (PUB_LEVEL(ret) > PUB_LEVEL(code))
					code = ret;
				m_failed = true;
			}
			if (m_file->open(false, true) != 0) {
				uint32_t ret = CLog::put(new CLogMessage(PUB_ERROR_FILE_WRITE, "log",
									 "", 0));

				if (PUB_LEVEL(ret) > PUB_LEVEL(code))
					code = ret;
				delete m_file;
				m_file = NULL;
				m_failed = true;
			}
		} else {
			uint32_t ret = CLog::put(new CLogMessage(PUB_ERROR_FILE_WRITE, "log", "",
								 0));

			if (PUB_LEVEL(ret) > PUB_LEVEL(code))
				code = ret;
			m_failed = true;
		}
	}

	if (m_file != NULL && m_line != NULL && !m_failed) {
		message->write(CLogMessage::STYLE_FILE_CRLF, m_line, LOG_LINE_SIZE);

		int length = PubStrlen(m_line);
		if (length != write(m_line, length)) {
			uint32_t ret = CLog::put(new CLogMessage(PUB_ERROR_FILE_WRITE, "log", "",
								 0));

			if (PUB_LEVEL(ret) > PUB_LEVEL(code))
				code = ret;
			m_failed = true;
		}
	}

	uint32_t ret = CLog::put(message);
	if (PUB_LEVEL(ret) > PUB_LEVEL(code))
		code = ret;
	return code;
}
