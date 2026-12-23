#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_dirent.h>
#include <kernel/iofilemgr_stat.h>
#include "pub_stream.h"

#define STREAM_HANDLE_NONE	(-1LL)
#define STREAM_ERROR_NOT_FOUND	((int)0x80010002)
#define STREAM_MICROSECONDS	10000

/* files of a file system */

int CStream::createFile(bool isFile, const char *path, int64_t size, const PubTime &time,
			const void *source)
{
	PubStrncpy(m_path, path, PUB_PATH_MAX);
	m_pathEnd = 0;
	m_state.m_previous = NULL;
	m_state.m_isFile = 1;
	m_state.m_kind = 0;

	char *name = PubStrrchr(m_path, s_operations[m_state.m_type].separator[0]);
	m_state.m_name = name != NULL ? name + 1 : m_path;
	m_state.m_size = size;
	m_state.m_time = time;
	m_state.m_file = (CFile *)source;
	m_state.m_position = 0;
	return 0;
}

int CStream::openFile()
{
	if (!m_state.m_isFile || isOpen())
		return -1;
	return m_state.m_file->open(true, true);
}

int CStream::closeFile()
{
	if (!m_state.m_isFile || !isOpen())
		return -1;
	return m_state.m_file->close();
}

bool CStream::isFileOpen()
{
	return m_state.m_file->isOpen();
}

int CStream::seekFile(int64_t offset)
{
	return m_state.m_file->seek(offset);
}

int CStream::readFile(void *data, int size)
{
	return m_state.m_file->read(data, size);
}

int CStream::openFileDirectory()
{
	return -1;
}

int CStream::closeFileDirectory()
{
	return -1;
}

bool CStream::isFileDirectoryOpen()
{
	return false;
}

int CStream::enterFileEntry(bool *found, bool next, const char *name)
{
	return -1;
}

/* the console's own files and directories */

int CStream::createNative(bool isFile, const char *path, int64_t size, const PubTime &time,
			  const void *source)
{
	PubStrncpy(m_path, path, PUB_PATH_MAX);
	m_pathEnd = 0;
	m_state.m_previous = NULL;
	m_state.m_isFile = isFile;
	m_state.m_kind = 0;

	char *name = PubStrrchr(m_path, s_operations[m_state.m_type].separator[0]);
	m_state.m_name = name != NULL ? name + 1 : m_path;
	m_state.m_size = size;
	m_state.m_time = time;
	m_state.m_handle = STREAM_HANDLE_NONE;
	m_state.m_position = 0;
}

int CStream::openNative()
{
	if (!m_state.m_isFile || isOpen())
		return -1;

	int file = sceIoOpen(m_path, SCE_O_RDONLY, 0x100);
	if (file < 0)
		return -1;
	m_state.m_handle = file;
	return 0;
}

int CStream::closeNative()
{
	if (!m_state.m_isFile || !isOpen())
		return -1;
	sceIoClose(m_state.m_handle);
	m_state.m_handle = STREAM_HANDLE_NONE;
	return 0;
}

bool CStream::isNativeOpen()
{
	if (!m_state.m_isFile)
		return false;
	return m_state.m_handle != STREAM_HANDLE_NONE;
}

int CStream::seekNative(int64_t offset)
{
	if (!m_state.m_isFile || !isOpen())
		return -1;
	if (sceIoLseek(m_state.m_handle, offset, SCE_SEEK_SET) < 0)
		return -1;
	return 0;
}

int CStream::readNative(void *data, int size)
{
	if (!m_state.m_isFile || !isOpen())
		return -1;

	int length = sceIoRead(m_state.m_handle, data, size);
	if (length < 0)
		return -1;
	return length;
}

int CStream::openNativeDirectory()
{
	if (m_state.m_isFile || isDirectoryOpen())
		return -1;

	int directory = sceIoDopen(m_path);
	if (directory < 0)
		return -1;
	m_state.m_handle = directory;
	return 0;
}

int CStream::closeNativeDirectory()
{
	if (m_state.m_isFile || !isDirectoryOpen())
		return -1;
	sceIoClose(m_state.m_handle);
	m_state.m_handle = STREAM_HANDLE_NONE;
	return 0;
}

bool CStream::isNativeDirectoryOpen()
{
	if (m_state.m_isFile)
		return false;
	return m_state.m_handle != STREAM_HANDLE_NONE;
}

static inline PubTime MakeTime(const SceDateTime &from)
{
	PubTime time;

	time.timezone = 0;
	time.year = from.year;
	time.month = from.month;
	time.day = from.day;
	time.hour = from.hour;
	time.minute = from.minute;
	time.second = from.second;
	time.centisecond = from.microsecond / STREAM_MICROSECONDS;
	return time;
}

int CStream::enterNativeEntry(bool *found, bool next, const char *name)
{
	*found = false;
	if (m_state.m_isFile)
		return -1;
	if (!next && name == NULL && rewindDirectory() != 0)
		return -2;

	int length = PubStrlen(m_path);
	if (name != NULL) {
		int nameLength = PubStrlen(name);
		if (nameLength + length + 2 > PUB_PATH_MAX)
			return -2;

		SceIoStat stat;
		PubStrncat(m_path, s_operations[m_state.m_type].separator, 1);
		PubStrncat(m_path, name, nameLength);
		int ret = sceIoGetstat(m_path, &stat);
		m_path[length] = 0;
		if (ret == STREAM_ERROR_NOT_FOUND)
			return 0;
		if (ret != 0)
			return -3;

		ret = push(m_state.m_type, name, true);
		if (ret != 0)
			return ret;
		*found = true;
		m_state.m_isFile = (stat.st_mode & PUB_MODE_TYPE) == PUB_MODE_FILE;
		m_state.m_kind = 0;
		m_state.m_size = stat.st_size;
		m_state.m_handle = STREAM_HANDLE_NONE;
		m_state.m_position = 0;
		m_state.m_time = MakeTime(stat.st_mtime);
	} else {
		SceIoDirent entry;

		PubMemset(&entry, 0, sizeof(entry));
		int ret = sceIoDread(m_state.m_handle, &entry);
		if (ret == 0)
			return 0;
		if (ret < 0)
			return -5;
		*found = true;
		if ((int)(PubStrlen(entry.d_name) + length + 2) > PUB_PATH_MAX) {
			*found = false;
			return -6;
		}
		ret = push(m_state.m_type, entry.d_name, true);
		if (ret != 0) {
			*found = false;
			return ret;
		}
		m_state.m_isFile = (entry.d_stat.st_mode & PUB_MODE_TYPE) == PUB_MODE_FILE;
		m_state.m_kind = 0;
		m_state.m_size = entry.d_stat.st_size;
		m_state.m_handle = STREAM_HANDLE_NONE;
		m_state.m_position = 0;
		m_state.m_time = MakeTime(entry.d_stat.st_mtime);
	}
	return 0;
}
