/*
 * PhotoFileReader: paf::LocalFile wrapper shared by all photo promoters.
 */
#include "photo_promoter.h"

namespace metagen {

PhotoFileReader::PhotoFileReader(const char *path)
	: m_file(), m_fileSize(0), m_pos(0), m_opened(false)
{
	int32_t err = 0;
	m_file = paf::LocalFile::Open(path, 1, 0, &err);
	m_opened = (err == 0);
}

PhotoFileReader::~PhotoFileReader()
{
}

int PhotoFileReader::Read(size_t size, void *buf)
{
	if (buf == NULL || m_file.get() == NULL)
		return SCE_PHOTO_ERROR_IO;

	int32_t ret = m_file->Read(buf, size);
	if (ret < 0)
		return SCE_PHOTO_ERROR_IO;

	m_pos += ret;
	return ret;
}

int PhotoFileReader::Seek(int64_t offset, bool fromStart)
{
	int32_t whence = fromStart ? 0 : 1;
	if (m_file.get() == NULL)
		return SCE_PHOTO_ERROR_IO;

	int64_t pos = m_file->Seek(offset, whence);
	if (pos < 0)
		return SCE_PHOTO_ERROR_IO;

	m_pos = pos;
	return 0;
}

#ifdef PHOTO_FILE_READER_OVERRIDE_SIZE
int PhotoFileReader::InitFileSize(int64_t overrideSize)
{
	if (overrideSize != 0) {
		m_fileSize = overrideSize;
		return 0;
	}
	if (!m_opened)
		return SCE_PHOTO_ERROR_NOT_OPENED;

	int64_t pos = m_file->Seek(0, 2);
	if (pos < 0)
		return SCE_PHOTO_ERROR_IO;

	m_fileSize = pos;
	return 0;
}
#else
int PhotoFileReader::InitFileSize()
{
	if (!m_opened)
		return SCE_PHOTO_ERROR_NOT_OPENED;

	int64_t pos = m_file->Seek(0, 2);
	if (pos < 0)
		return SCE_PHOTO_ERROR_IO;

	m_fileSize = pos;
	return 0;
}
#endif

} /* namespace metagen */
