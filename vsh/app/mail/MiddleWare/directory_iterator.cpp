#include <rtc.h>
#include <std/string.h>
#include "directory_iterator.h"

namespace msgmw {

DirectoryIterator::DirectoryIterator() : m_valid(false), m_dir(-1), m_entry(NULL)
{
}

void DirectoryIterator::Close()
{
	if (m_dir != -1) {
		sceIoDclose(m_dir);
		m_dir = -1;
	}
	m_buffer.Reset();
}

DirectoryIterator::~DirectoryIterator()
{
	Close();
}

bool DirectoryIterator::Next()
{
	m_valid = sceIoDread(m_dir, m_entry) > 0;
	return m_valid;
}

int DirectoryIterator::Open(const paf::string &path)
{
	int err = 0;
	SceUID dir = sceIoDopen(path.c_str());

	if (dir < 0) {
		m_dir = -1;
		return MSG_ERROR_FILE;
	}
	m_dir = dir;
	m_buffer = new Buffer(sizeof(SceIoDirent));
	m_entry = (SceIoDirent *)m_buffer->m_data;
	m_valid = sceIoDread(m_dir, m_entry) > 0;
	return err;
}

bool DirectoryIterator::IsEnd() const
{
	return !m_valid;
}

bool DirectoryIterator::IsDirectory() const
{
	return m_valid && (m_entry->d_stat.st_mode & SCE_STM_FDIR) != 0;
}

const char *DirectoryIterator::GetName() const
{
	return m_valid ? m_entry->d_name : "";
}

SceUInt64 DirectoryIterator::GetTime(int kind) const
{
	SceDateTime time;
	SceRtcTick tick;

	if (!m_valid)
		return 0;

	switch (kind) {
	case TIME_ACCESSED:
		time = m_entry->d_stat.st_atime;
		break;
	case TIME_CREATED:
		time = m_entry->d_stat.st_ctime;
		break;
	case TIME_MODIFIED:
		time = m_entry->d_stat.st_mtime;
		break;
	}
	sce_paf_memset(&tick, 0, sizeof(tick));
	sceRtcGetTick(&time, &tick);
	return tick.tick;
}

int DirectoryIterator::GetSize() const
{
	return m_valid ? (int)m_entry->d_stat.st_size : 0;
}

}
