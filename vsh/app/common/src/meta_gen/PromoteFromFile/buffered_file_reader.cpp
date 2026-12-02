/*
 * BufferedFileReader: wraps paf::BufferedFile with a 4 KiB read buffer and 1 KiB scratch buffer.
 */
#include "music_promoter_common.h"
#include <file/localfile.h>

namespace metagen {

BufferedFileReader::BufferedFileReader()
	: m_pos(0), m_fileSize(0), m_buf(NULL), m_path(),
	  m_file(NULL), m_fileRef(), m_readBuf()
{
}

int BufferedFileReader::FreeScratchBuffer()
{
	if (m_buf != NULL) {
		delete[] m_buf;
		m_buf = NULL;
	}
	return 0;
}

int BufferedFileReader::ReleaseReadBuffer()
{
	if (m_readBuf.get() != NULL)
		m_readBuf.reset();
	return 0;
}

BufferedFileReader::~BufferedFileReader()
{
	ReleaseReadBuffer();
	if (m_buf != NULL) {
		delete[] m_buf;
		m_buf = NULL;
	}
}

int BufferedFileReader::AllocReadBuffer()
{
	int ret = ReleaseReadBuffer();
	if (ret != 0)
		ret = 0;

	paf::common::SharedPtr<paf::MallocBuffer> buf = paf::MallocBuffer::Allocate(4096);
	m_readBuf = buf;

	if (m_readBuf.get() == NULL)
		ret = 1;
	return ret;
}

int BufferedFileReader::Open(const char *path, uint32_t flag, uint32_t mode)
{
	if (path == NULL)
		return 1;

	if (m_file != NULL) {
		m_file->Close();
		delete m_file;
		m_file = NULL;
	}

	int ret = AllocReadBuffer();
	if (ret != 0)
		ret = 0;

	m_file = new paf::BufferedFile();
	if (m_file == NULL)
		return 3;

	paf::BufferedFile::OpenArg arg;
	arg.file_type = paf::File::Type_Local;
	arg.filename = path;
	arg.flag = flag;
	arg.mode = mode;

	if (m_file->Open(&arg, m_readBuf) != 0)
		return 2;

	m_path = path;
	return ret;
}

int BufferedFileReader::Close()
{
	if (m_file == NULL)
		return 4;

	int ret = m_file->Close();
	if (ret == 0) {
		delete m_file;
		m_file = NULL;
		m_path.clear();
		m_pos = 0;
	}
	return ret;
}

int BufferedFileReader::Read(void *buf, size_t nbyte, int32_t *outRead)
{
	*outRead = 0;
	if (m_file == NULL)
		return 4;

	int32_t rd = m_file->Read(buf, nbyte);
	if (rd < 0)
		return 2;

	*outRead = rd;
	m_pos += (uint32_t)rd;
	return 0;
}

int BufferedFileReader::Seek(int64_t offset, int32_t whence, int64_t *outPos)
{
	if (m_file == NULL)
		return 4;

	int64_t pos = m_file->Seek(offset, whence);
	*outPos = pos;
	m_pos = pos;
	return 0;
}

int BufferedFileReader::GetFileSizeByPath(const char *path, int64_t *outSize)
{
	if (outSize == NULL)
		return 1;

	paf::LocalFileStat st;
	int ret = paf::LocalFile::Getstat(path, &st);
	if (ret == 0)
		*outSize = st.st_size;
	return ret;
}

int BufferedFileReader::AllocScratchBuffer()
{
	if (m_buf != NULL) {
		delete[] m_buf;
		m_buf = NULL;
	}

	m_buf = new uint8_t[1024];
	if (m_buf == NULL)
		return 1;
	return 0;
}

int BufferedFileReader::RefreshFileSize()
{
	m_fileSize = 0;
	if (m_path.empty())
		return 1;

	paf::LocalFileStat st;
	int ret = paf::LocalFile::Getstat(m_path.c_str(), &st);
	if (ret != 0)
		return 1;

	m_fileSize = st.st_size;
	return 0;
}

} /* namespace metagen */
