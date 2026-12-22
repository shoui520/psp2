/* A file as a stream. */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include "mw_util.h"

namespace msgmw {

FileStream::FileStream() : m_fd(-1)
{
}

void FileStream::Close()
{
	if (m_fd != -1) {
		sceIoClose(m_fd);
		m_fd = -1;
	}
}

FileStream::~FileStream()
{
	Close();
}

bool FileStream::Open(const char *path, int mode)
{
	switch (mode) {
	case OPEN_READ:
		m_fd = sceIoOpen(path, 0x10001, 0400);
		break;
	case OPEN_WRITE_NEW:
		m_fd = sceIoOpen(path, 0x10602, 0607);
		break;
	case OPEN_WRITE:
		m_fd = sceIoOpen(path, 0x10202, 0607);
		break;
	case OPEN_READ_WRITE_NEW:
		m_fd = sceIoOpen(path, 0x10603, 0607);
		break;
	}
	if (m_fd < 0) {
		m_fd = -1;
		return false;
	}
	return true;
}

int FileStream::Read(void *buf, SceSize size)
{
	if (m_fd == -1)
		return -3;
	return sceIoRead(m_fd, buf, size);
}

int FileStream::Write(const void *buf, SceSize size)
{
	if (m_fd == -1)
		return -3;
	return sceIoWrite(m_fd, buf, size);
}

int FileStream::Seek(int offset, int whence)
{
	if (m_fd == -1)
		return -3;
	switch (whence) {
	case SEEK_BEGIN:
		return (int)sceIoLseek(m_fd, offset, SCE_SEEK_SET);
	case SEEK_CURRENT:
		return (int)sceIoLseek(m_fd, offset, SCE_SEEK_CUR);
	case SEEK_LAST:
		return (int)sceIoLseek(m_fd, offset, SCE_SEEK_END);
	}
	return -1;
}

int FileStream::GetSize()
{
	int pos = Seek(0, SEEK_CURRENT);
	int size = Seek(0, SEEK_LAST);

	Seek(pos, SEEK_BEGIN);
	return size;
}

}
