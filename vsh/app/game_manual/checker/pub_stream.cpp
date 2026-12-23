#include <kernel/iofilemgr.h>
#include <std/string.h>
#include "pub_stream.h"

#define STREAM_CLOSED	(-1LL)

#define STREAM_OPERATIONS(type, separator)                                                       \
	{                                                                                        \
		separator, &CStream::create##type, &CStream::open##type, &CStream::close##type,  \
			&CStream::is##type##Open, &CStream::seek##type, &CStream::read##type,    \
			&CStream::open##type##Directory, &CStream::close##type##Directory,       \
			&CStream::is##type##DirectoryOpen, &CStream::enter##type##Entry          \
	}

const CStream::Operations CStream::s_operations[] = {
	STREAM_OPERATIONS(Native, "/"),
	STREAM_OPERATIONS(File, "/"),
	STREAM_OPERATIONS(Section, ":"),
	STREAM_OPERATIONS(Memory, "/"),
	STREAM_OPERATIONS(Temporary, "*"),
};

CStream::CStream(int type, void *userdata)
{
	m_path[0] = 0;
	m_state.m_time = PubTime();
	m_suffixLength = 0;
	m_state.m_previous = NULL;
	m_state.m_isFile = 1;
	m_state.m_kind = 0;
	m_state.m_name = NULL;
	m_state.m_size = 0;
	m_state.m_type = type;
	m_state.m_handle = 0;
	m_userdata = userdata;
	m_state.m_position = 0;
}

int CStream::rewindDirectory()
{
	if (m_state.m_isFile)
		return -1;
	if (isDirectoryOpen())
		closeDirectory();
	return openDirectory();
}

int CStream::push(int type, const char *name, bool named)
{
	int length = sce_paf_strlen(m_path);
	int nameLength = sce_paf_strlen(name);
	int separatorLength = sce_paf_strlen(s_operations[type].separator);

	if (length + separatorLength + nameLength + 1 > PUB_PATH_MAX)
		return -2;
	sce_paf_strncat(m_path, s_operations[type].separator, separatorLength);
	sce_paf_strncat(m_path, name, nameLength);

	State *previous = new State;
	*previous = m_state;
	m_state.m_previous = previous;
	m_state.m_isFile = 0;
	m_state.m_kind = 0;
	if (named)
		m_state.m_name = &m_path[length + separatorLength];
	else
		m_state.m_name = previous->m_name;
	m_state.m_size = 0;
	m_state.m_time = PubTime();
	m_state.m_type = type;
	m_state.m_handle = 0;
	m_state.m_position = 0;
	return 0;
}

int CStream::pop(bool keepOpen)
{
	if (!keepOpen) {
		int ret;

		if (isOpen()) {
			ret = close();
			if (ret != 0)
				return ret;
		} else if (isDirectoryOpen()) {
			ret = closeDirectory();
			if (ret != 0)
				return ret;
		}
	}

	char *end = sce_paf_strrchr(m_path, s_operations[m_state.m_type].separator[0]);
	if (end == NULL)
		return -10;
	*end = 0;

	State *previous = m_state.m_previous;
	m_state = *previous;
	delete previous;
	return 0;
}

int CStream::enterSection(const char *name, int64_t offset, int64_t size)
{
	int ret;

	if (!m_state.m_isFile)
		return -1;
	if ((uint64_t)m_state.m_size < (uint64_t)(size + offset))
		return -2;
	if (!isOpen()) {
		ret = open();
		if (ret != 0)
			return ret;
	}
	ret = push(TYPE_SECTION, name, false);
	if (ret != 0)
		return ret;

	m_state.m_isFile = 1;
	State *previous = m_state.m_previous;
	m_state.m_kind = previous->m_kind;
	m_state.m_size = size;
	m_state.m_time = previous->m_time;
	m_state.m_handle = offset;
	m_state.m_position = 0;
	return 0;
}

int CStream::leaveSection()
{
	if (m_state.m_previous == NULL || !m_state.m_isFile)
		return -1;

	int ret = pop(true);
	if (ret != 0)
		return ret;
	return close();
}

void CStream::clearSuffix()
{
	if (m_suffixLength > 0) {
		m_path[sce_paf_strlen(m_path) - m_suffixLength] = 0;
		m_suffixLength = 0;
	}
}

void CStream::setSuffix(const char *suffix)
{
	clearSuffix();

	int length = sce_paf_strlen(m_path);
	if (length <= PUB_PATH_MAX) {
		m_suffixLength = sce_paf_strlen(suffix);
		if (length + m_suffixLength > PUB_PATH_MAX)
			m_suffixLength = PUB_PATH_MAX - length;
		sce_paf_strncat(m_path, suffix, m_suffixLength);
	}
}

/* sections: an offset into what the state before is */

int CStream::createSection(bool isFile, const char *path, int64_t size, const PubTime &time,
			   const void *source)
{
}

int CStream::openSection()
{
	if (!m_state.m_isFile || isOpen())
		return -1;
	m_state.m_open = true;
	if (seek(0) != 0) {
		m_state.m_open = false;
		return -1;
	}
	return 0;
}

int CStream::closeSection()
{
	if (!m_state.m_isFile || !isOpen())
		return -1;
	m_state.m_open = false;
	return 0;
}

bool CStream::isSectionOpen()
{
	if (!m_state.m_isFile)
		return false;
	return m_state.m_open;
}

int CStream::seekSection(int64_t offset)
{
	if (!m_state.m_isFile || !isOpen())
		return -1;

	State *previous = m_state.m_previous;
	int64_t start = m_state.m_handle;
	int64_t position = m_state.m_position;

	m_state.m_handle = previous->m_handle;
	m_state.m_position = previous->m_position;
	m_state.m_type = previous->m_type;
	int ret = seek(offset + start);
	m_state.m_handle = start;
	m_state.m_position = position;
	m_state.m_type = TYPE_SECTION;
	return ret;
}

int CStream::readSection(void *data, int size)
{
	if (!m_state.m_isFile || !isOpen())
		return -1;

	State *previous = m_state.m_previous;
	int64_t start = m_state.m_handle;
	int64_t position = m_state.m_position;

	m_state.m_handle = previous->m_handle;
	m_state.m_position = previous->m_position;
	m_state.m_type = previous->m_type;
	int ret = read(data, size);
	m_state.m_handle = start;
	m_state.m_position = position;
	m_state.m_type = TYPE_SECTION;
	return ret;
}

int CStream::openSectionDirectory()
{
	if (!m_state.m_isFile)
		isDirectoryOpen();
	return -1;
}

int CStream::closeSectionDirectory()
{
	if (!m_state.m_isFile)
		isDirectoryOpen();
	return -1;
}

bool CStream::isSectionDirectoryOpen()
{
	return false;
}

int CStream::enterSectionEntry(bool *found, bool next, const char *name)
{
	return -1;
}

/* blocks of memory */

int CStream::createMemory(bool isFile, const char *path, int64_t size, const PubTime &time,
			  const void *source)
{
	sce_paf_strncpy(m_path, path, PUB_PATH_MAX);
	m_pathEnd = 0;
	m_state.m_previous = NULL;
	m_state.m_isFile = isFile;
	m_state.m_kind = 0;

	char *name = sce_paf_strrchr(m_path, s_operations[m_state.m_type].separator[0]);
	m_state.m_name = name != NULL ? name + 1 : m_path;
	m_state.m_size = size;
	m_state.m_time = time;
	m_state.m_data = (const uint8_t *)source;
	m_state.m_position = STREAM_CLOSED;
	return -1;
}

int CStream::openMemory()
{
	if (!m_state.m_isFile || isOpen())
		return -1;
	m_state.m_position = 0;
	return 0;
}

int CStream::closeMemory()
{
	if (!m_state.m_isFile || !isOpen())
		return -1;
	m_state.m_position = STREAM_CLOSED;
	return 0;
}

bool CStream::isMemoryOpen()
{
	if (!m_state.m_isFile)
		return false;
	return m_state.m_position != STREAM_CLOSED;
}

int CStream::seekMemory(int64_t offset)
{
	if (!m_state.m_isFile || !isOpen())
		return -1;
	m_state.m_position = offset;
	return 0;
}

int CStream::readMemory(void *data, int size)
{
	if (!m_state.m_isFile || !isOpen())
		return -1;
	if ((uint64_t)m_state.m_position >= (uint64_t)m_state.m_size)
		return 0;

	int length = size;
	if ((uint64_t)(m_state.m_position + length) > (uint64_t)m_state.m_size)
		length = m_state.m_size - m_state.m_position;
	sce_paf_memcpy(data, m_state.m_data + (int)m_state.m_position, length);
	m_state.m_position += length;
	return length;
}

int CStream::openMemoryDirectory()
{
	if (!m_state.m_isFile)
		isDirectoryOpen();
	return -1;
}

int CStream::closeMemoryDirectory()
{
	if (!m_state.m_isFile)
		isDirectoryOpen();
	return -1;
}

bool CStream::isMemoryDirectoryOpen()
{
	return false;
}

int CStream::enterMemoryEntry(bool *found, bool next, const char *name)
{
	return -1;
}

/* temporary files: the console's, by a path of their own */

int CStream::createTemporary(bool isFile, const char *path, int64_t size, const PubTime &time,
			     const void *source)
{
}

int CStream::openTemporary()
{
	if (!m_state.m_isFile || isOpen())
		return -1;

	int file = sceIoOpen(m_state.m_temporaryPath, SCE_O_RDONLY, 0x100);
	if (file < 0)
		return -1;
	m_state.m_handle = file;
	return 0;
}

int CStream::closeTemporary()
{
	return (this->*s_operations[TYPE_NATIVE].close)();
}

bool CStream::isTemporaryOpen()
{
	return (this->*s_operations[TYPE_NATIVE].isOpen)();
}

int CStream::seekTemporary(int64_t offset)
{
	return (this->*s_operations[TYPE_NATIVE].seek)(offset);
}

int CStream::readTemporary(void *data, int size)
{
	return (this->*s_operations[TYPE_NATIVE].read)(data, size);
}

int CStream::openTemporaryDirectory()
{
	if (!m_state.m_isFile)
		isDirectoryOpen();
	return -1;
}

int CStream::closeTemporaryDirectory()
{
	if (!m_state.m_isFile)
		isDirectoryOpen();
	return -1;
}

bool CStream::isTemporaryDirectoryOpen()
{
	return false;
}

int CStream::enterTemporaryEntry(bool *found, bool next, const char *name)
{
	return -1;
}

int CStream::enterTemporary(const char *path, int64_t size)
{
	if (!m_state.m_isFile)
		return -1;

	int ret = push(TYPE_TEMPORARY, "", false);
	if (ret != 0)
		return ret;

	State *previous = m_state.m_previous;
	m_state.m_isFile = previous->m_isFile;
	m_state.m_kind = previous->m_kind;
	m_state.m_size = size;
	m_state.m_time = previous->m_time;
	m_state.m_handle = STREAM_CLOSED;
	m_state.m_temporaryPath = path;
	return 0;
}

int CStream::leaveTemporary()
{
	if (m_state.m_previous == NULL || !m_state.m_isFile)
		return -1;

	int ret = pop(false);
	if (ret != 0)
		return ret;
	return 0;
}
