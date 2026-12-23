#include <std/stdio.h>
#include <std/string.h>
#include "pub_param.h"
#include "pub_trophy_archive.h"
#include "pub_trophy_conf.h"

#define TROPHY_ENTRY_MAX	921
#define TROPHY_ENTRY_SIZE	0x40
#define TROPHY_VERSION_MASK	0xfffff000

/* the file's header and its entries, big endian */
struct TrophyHeader {
	uint8_t magic[4];
	uint8_t version[4];
	uint8_t size[8];
	uint8_t entryNum[4];
	uint8_t entrySize[4];
	uint8_t isDevelopment[4];
	uint8_t digest[TROPHY_DIGEST_SIZE];
	uint8_t flags[2];
	uint8_t reservedText[14];
};

struct TrophyEntry {
	uint8_t name[TROPHY_NAME_SIZE];
	uint8_t offset[8];
	uint8_t size[8];
	uint8_t flags[4];
	uint8_t reserved[12];
};

/* whether the bytes up to the end are zeros */
static inline bool IsZero(const uint8_t *data, int start, int end)
{
	for (int i = start; i < end; i++) {
		if (data[i] != 0)
			return false;
	}
	return true;
}

CTrophyArchive::CTrophyArchive(CStream *stream) : m_valid(false), m_entryNum(-1), m_entries(NULL)
{
	uint8_t data[TROPHY_ENTRY_SIZE];
	const TrophyHeader *header = (const TrophyHeader *)data;

	sce_paf_memset(m_flags, 0, sizeof(m_flags));
	m_serviceLabel[0] = 0;
	if (stream->open() != 0)
		return;
	do {
		if (stream->read(data, sizeof(data)) != sizeof(data))
			break;
		if (sce_paf_memcmp(header->magic, "\xdc\xa2\x4d\x00", sizeof(header->magic)) != 0)
			break;
		m_version = PubGetBigU32(header->version);
		if (m_version != 1 && m_version != 2 && m_version != 3)
			break;
		if ((uint64_t)stream->m_state.m_size != PubGetBigU64(header->size))
			break;
		m_entryNum = PubGetBigU32(header->entryNum);
		if (PubGetBigU32(header->entrySize) != TROPHY_ENTRY_SIZE)
			break;
		m_isDevelopment = PubGetBigU32(header->isDevelopment);
		sce_paf_memcpy(m_digest, header->digest, sizeof(m_digest));

		bool isRight = false;
		if (m_version == 1) {
			isRight = IsZero(data, 28, TROPHY_ENTRY_SIZE);
		} else if (m_version == 2) {
			isRight = IsZero(data, 48, TROPHY_ENTRY_SIZE);
		} else if (m_version == 3) {
			uint8_t rest[32];

			if (stream->read(rest, sizeof(rest)) == sizeof(rest)) {
				sce_paf_memcpy(m_flags, header->flags, sizeof(m_flags));
				sce_paf_memcpy(m_serviceLabel, header->reservedText, 16);
				isRight = IsZero(rest, 2, sizeof(rest));
			}
		}
		if (!isRight)
			break;
		if (m_entryNum <= 0 || m_entryNum > TROPHY_ENTRY_MAX)
			break;

		m_entries = (Entry *)new uint8_t[m_entryNum * sizeof(Entry)];
		int i;
		for (i = 0; i < m_entryNum; i++) {
			const TrophyEntry *entry = (const TrophyEntry *)data;

			if (stream->read(data, sizeof(data)) != sizeof(data))
				break;
			if (entry->name[TROPHY_NAME_SIZE - 1] != 0)
				break;
			sce_paf_memcpy(m_entries[i].m_name, entry->name, TROPHY_NAME_SIZE);
			m_entries[i].m_offset = PubGetBigU64(entry->offset);
			m_entries[i].m_size = PubGetBigU64(entry->size);
			m_entries[i].m_flags = PubGetBigU32(entry->flags);
			if ((m_entries[i].m_offset & 0xf) != 0)
				break;
			if (i > 0 && m_entries[i].m_offset <
					     m_entries[i - 1].m_offset + m_entries[i - 1].m_size)
				break;
			if (!IsZero(data, 52, TROPHY_ENTRY_SIZE))
				break;
		}
		if (i >= m_entryNum)
			m_valid = true;
	} while (false);
	stream->close();
}

CTrophyArchive::~CTrophyArchive()
{
	delete[] (uint8_t *)m_entries;
	m_entries = NULL;
}

bool IsTrophyCommunicationId(const char *id)
{
	if (id == NULL)
		return false;
	return id[0] >= 'A' && id[0] <= 'Z' && id[1] >= 'A' && id[1] <= 'Z' && id[2] >= 'A' &&
	       id[2] <= 'Z' && id[3] >= 'A' && id[3] <= 'Z' && id[4] >= '0' && id[4] <= '9' &&
	       id[5] >= '0' && id[5] <= '9' && id[6] >= '0' && id[6] <= '9' && id[7] >= '0' &&
	       id[7] <= '9' && id[8] >= '0' && id[8] <= '9' && id[9] == '_' && id[10] >= '0' &&
	       id[10] <= '9' && id[11] >= '0' && id[11] <= '9' && id[12] == 0;
}

bool IsTrophySetVersion(const char *version)
{
	if (version == NULL)
		return false;
	return version[0] >= '0' && version[0] <= '9' && version[1] >= '0' && version[1] <= '9' &&
	       version[2] == '.' && version[3] >= '0' && version[3] <= '9' && version[4] >= '0' &&
	       version[4] <= '9' && version[5] == 0;
}

static inline void RaiseVersion(uint32_t *version, uint32_t least)
{
	if ((*version & TROPHY_VERSION_MASK) < least)
		*version = least;
}

int CTrophyArchive::getSystemVersion(const CTrophyConf *conf, int platform, uint32_t *version)
{
	*version = 0;
	switch (platform) {
	case CTrophyConf::PLATFORM_PS3:
		if (conf->m_platform & CTrophyConf::PLATFORM_PS3) {
			if (m_version > 1 ||
			    (conf->m_trophyNum > 0 &&
			     conf->m_trophies[0].m_group != TROPHY_GROUP_NONE) ||
			    (conf->m_platform & CTrophyConf::PLATFORM_PSP2))
				*version = 0x420000;
			if (conf->m_platform & CTrophyConf::PLATFORM_PS4)
				*version = 0x450000;
			if ((conf->m_platform & CTrophyConf::PLATFORM_PSP2) &&
			    (conf->m_platform & CTrophyConf::PLATFORM_PS4))
				*version = 0x450000;
		}
		break;
	case CTrophyConf::PLATFORM_PSP2:
		if (conf->m_platform & CTrophyConf::PLATFORM_PSP2) {
			if ((conf->m_trophyNum > 0 &&
			     conf->m_trophies[0].m_group != TROPHY_GROUP_NONE) ||
			    (conf->m_platform & CTrophyConf::PLATFORM_PS3))
				*version = 0x1800000;
			if (conf->m_platform & CTrophyConf::PLATFORM_PS4)
				*version = 0x3000000;
		}
		break;
	case CTrophyConf::PLATFORM_PS4:
		if (conf->m_platform & CTrophyConf::PLATFORM_PS4) {
			if (conf->m_platform & CTrophyConf::PLATFORM_PS3)
				*version = 0x1500000;
			if (conf->m_platform & CTrophyConf::PLATFORM_PSP2)
				*version = 0x1500000;
			for (int i = 0; i < m_entryNum; i++) {
				char name[TROPHY_NAME_SIZE];

				/* the translations that came with system software 2.50 */
				sce_paf_snprintf(name, sizeof(name), "TROP_%02d.SFM", 22);
				if (sce_paf_strncmp(m_entries[i].m_name, name, sizeof(name)) == 0)
					RaiseVersion(version, 0x2500000);
				sce_paf_snprintf(name, sizeof(name), "TROP_%02d.ESFM", 22);
				if (sce_paf_strncmp(m_entries[i].m_name, name, sizeof(name)) == 0)
					RaiseVersion(version, 0x2500000);
				sce_paf_snprintf(name, sizeof(name), "TROP_%02d.SFM", 21);
				if (sce_paf_strncmp(m_entries[i].m_name, name, sizeof(name)) == 0)
					RaiseVersion(version, 0x2500000);
				sce_paf_snprintf(name, sizeof(name), "TROP_%02d.ESFM", 21);
				if (sce_paf_strncmp(m_entries[i].m_name, name, sizeof(name)) == 0)
					RaiseVersion(version, 0x2500000);
			}
		}
		break;
	default:
		return -1;
	}
	return 0;
}
