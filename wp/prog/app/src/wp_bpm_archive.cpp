#include "wp_bpm_archive.h"
#include "wp_bpm_path.h"

#include <string.h>

BpmArchiveBase::BpmArchiveBase()
	: m_buffer(0)
	, m_header(0)
	, m_entries(0)
	, m_strings(0)
{
}

BpmArchiveBase::~BpmArchiveBase()
{
}

int BpmArchiveBase::loadHeader()
{
	if (m_buffer != 0)
		BpmMemory::deallocate(m_buffer);

	m_buffer = 0;
	m_header = 0;
	m_entries = 0;
	m_strings = 0;

	BpmArchiveHeader *hdr = static_cast<BpmArchiveHeader *>(getOffsetPtr(0, 16));
	if (hdr == 0)
		return -1;

	uint32_t tableBytes = static_cast<uint32_t>(hdr->m_reserved) << 4;
	uint32_t dataSize = hdr->m_dataSize;
	BpmMemory::deallocate(hdr);

	uint32_t totalBytes = dataSize + tableBytes + 16u;
	void *buf = getOffsetPtr(0, static_cast<int>(totalBytes));
	m_buffer = buf;
	if (buf == 0)
		return -1;

	m_header = static_cast<BpmArchiveHeader *>(buf);
	uint8_t *entriesPtr = static_cast<uint8_t *>(buf) + 16;
	m_entries = reinterpret_cast<BpmArchiveEntry *>(entriesPtr);
	m_strings = reinterpret_cast<const char *>(entriesPtr + tableBytes);
	return 0;
}

int BpmArchiveBase::findEntry(const char *path, int *outSize, int *outOffset) const
{
	if (m_buffer == 0 || path == 0 || m_header->m_fileCount <= 0)
		return -1;

	char localized[256];
	int idx = -1;
	if (applySuffix(localized, path) != 0) {
		idx = static_cast<int>(bpmHashPath(localized) % static_cast<unsigned int>(m_header->m_fileCount));
		while (idx != -1) {
			const char *name = m_strings + m_entries[idx].m_nameOffset;
			if (*name == '/')
				++name;
			if (strcasecmp(localized, name) == 0)
				break;
			idx = m_entries[idx].m_next;
		}
	}

	if (idx == -1) {
		idx = static_cast<int>(bpmHashPath(path) % static_cast<unsigned int>(m_header->m_fileCount));
		while (idx != -1) {
			const char *name = m_strings + m_entries[idx].m_nameOffset;
			if (*name == '/')
				++name;
			if (strcasecmp(path, name) == 0)
				break;
			idx = m_entries[idx].m_next;
		}
		if (idx == -1)
			return -1;
	}

	if (outSize != 0)
		*outSize = static_cast<int>(m_entries[idx].m_size);
	if (outOffset != 0)
		*outOffset = static_cast<int>(m_header->m_dataOffset + m_entries[idx].m_dataOffset);
	return 0;
}

int BpmArchiveBase::getFileSize(const char *path)
{
	char lower[256];
	int size;
	bpmLowerCopyPath(lower, path, 256);
	if (findEntry(lower, &size, 0) < 0)
		return -1;
	return size;
}

int BpmArchiveBase::loadFile(const char *path, void **outBuf, int *outSize)
{
	if (m_buffer == 0 || path == 0)
		return -1;

	char lower[256];
	int offset;
	int size;
	bpmLowerCopyPath(lower, path, 256);
	if (findEntry(lower, &size, &offset) < 0)
		return -1;

	void *data = getOffsetPtr(offset, size);
	if (data == 0)
		return -1;

	if (outSize != 0)
		*outSize = size;
	*outBuf = data;
	return 0;
}
