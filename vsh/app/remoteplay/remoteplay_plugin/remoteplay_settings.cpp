/* What Remote Play keeps: the registered PS3 and the application's settings. */
#include <kernel/iofilemgr.h>
#include <std/string.h>
#include "remoteplay_settings.h"

#define RECORD_PATH		"savedata0:remoteplay.dat"

/* the kinds of data in the file */
enum {
	RECORD_TAG_RECORD = 1,
	RECORD_TAG_MAC,
	RECORD_TAG_REVISION
};

struct RecordTag {
	uint32_t type;
	uint32_t size;
};

/* the access rights the file is opened with: others' (st_mode's lowest bits) */
#define RECORD_MODE_READ	04
#define RECORD_MODE_WRITE	06

#define RECORD_FILE_SIZE	(3 * sizeof(RecordTag) + sizeof(PrecliRecord) + 6 + 4)

extern "C" {
int SceAppSettings_272D902F(AppSettings *settings, const char *key, SceInt32 value);
int SceAppSettings_75E3F651(AppSettings *settings);
int SceAppSettings_EC529AF7(AppSettings *settings, const char *key, SceInt32 *value,
			    SceInt32 defaultValue);
}

int RemotePlaySettings::Load()
{
	uint32_t size = 0;
	void *data = NULL;
	int ret;

	SceUID fd = sceIoOpen(RECORD_PATH, SCE_O_RDONLY, RECORD_MODE_READ);
	if (fd < 0) {
		ret = fd;
	} else {
		for (;;) {
			RecordTag tag;

			ret = sceIoRead(fd, &tag, sizeof(tag));
			if (ret == 0)
				break;
			if (ret < 0)
				break;
			if (ret != sizeof(tag)) {
				ret = PREMO_ERROR_INVALID;
				break;
			}
			switch (tag.type) {
			case RECORD_TAG_RECORD:
				size = sizeof(m_record);
				data = &m_record;
				break;
			case RECORD_TAG_MAC:
				size = sizeof(m_mac);
				data = m_mac;
				break;
			case RECORD_TAG_REVISION:
				size = sizeof(m_revision);
				data = &m_revision;
				break;
			default: {
				int skipped = sceIoLseek32(fd, tag.size, SCE_SEEK_CUR);

				if (skipped < 0 || skipped != (int)tag.size)
					continue;
				break;
			}
			}
			if (size != tag.size) {
				ret = PREMO_ERROR_INVALID;
				break;
			}
			ret = sceIoRead(fd, data, size);
			if (ret < 0)
				break;
			if (ret != (int)size) {
				ret = PREMO_ERROR_INVALID;
				break;
			}
		}
	}
	if (fd >= 0)
		sceIoClose(fd);
	return ret;
}

RemotePlaySettings::RemotePlaySettings() : m_connectMode(CONNECT_NONE)
{
	m_revision = 0;
	sce_paf_memset(&m_record, 0, sizeof(m_record));
	sce_paf_memset(m_mac, 0, sizeof(m_mac));
	Load();
}

RemotePlaySettings::~RemotePlaySettings()
{
}

void RemotePlaySettings::Flush()
{
}

bool RemotePlaySettings::IsRegistered() const
{
	return m_record.ps3Mac[0] != 0 || m_record.ps3Mac[1] != 0 || m_record.ps3Mac[2] != 0 ||
	       m_record.ps3Mac[3] != 0 || m_record.ps3Mac[4] != 0 || m_record.ps3Mac[5] != 0;
}

void RemotePlaySettings::Reset()
{
	SceAppSettings_75E3F651(m_settings);
	sceIoRemove(RECORD_PATH);
	m_revision = 0;
	sce_paf_memset(m_mac, 0, sizeof(m_mac));
	sce_paf_memset(&m_record, 0, sizeof(m_record));
}

static inline int8_t GetValue(AppSettings *settings, const char *key, int min, int max)
{
	SceInt32 value;

	SceAppSettings_EC529AF7(settings, key, &value, min);
	if (value < min)
		value = min;
	else if (value > max)
		value = max;
	return value;
}

int8_t RemotePlaySettings::GetQuality() const
{
	return GetValue(m_settings, "Quality", 1, 3);
}

void RemotePlaySettings::SetQuality(int8_t value)
{
	SceAppSettings_272D902F(m_settings, "Quality", value);
}

int8_t RemotePlaySettings::GetPadType() const
{
	return GetValue(m_settings, "PadType", 1, 3);
}

void RemotePlaySettings::SetPadType(int8_t value)
{
	SceAppSettings_272D902F(m_settings, "PadType", value);
}

int8_t RemotePlaySettings::GetOmit() const
{
	return GetValue(m_settings, "Omit", 0, 1);
}

void RemotePlaySettings::SetOmit(int8_t value)
{
	SceAppSettings_272D902F(m_settings, "Omit", value);
}

int8_t RemotePlaySettings::GetViewSize() const
{
	return GetValue(m_settings, "ViewSize", 0, 1);
}

void RemotePlaySettings::SetViewSize(int8_t value)
{
	SceAppSettings_272D902F(m_settings, "ViewSize", value);
}

int8_t RemotePlaySettings::GetPsHint() const
{
	return GetValue(m_settings, "PSHint", 0, 1);
}

void RemotePlaySettings::SetPsHint(int8_t value)
{
	SceAppSettings_272D902F(m_settings, "PSHint", value);
}

int8_t RemotePlaySettings::GetFirstHint() const
{
	return GetValue(m_settings, "Hint1st", 0, 1);
}

void RemotePlaySettings::SetFirstHint(int8_t value)
{
	SceAppSettings_272D902F(m_settings, "Hint1st", value);
}

int RemotePlaySettings::Save()
{
	int ret;

	SceUID fd = sceIoOpen(RECORD_PATH, SCE_O_WRONLY | SCE_O_CREAT, RECORD_MODE_WRITE);
	if (fd < 0) {
		ret = fd;
	} else {
		RecordTag tag;
		char file[RECORD_FILE_SIZE];
		char *p = file;

		tag.type = RECORD_TAG_RECORD;
		tag.size = sizeof(m_record);
		sce_paf_memcpy(p, &tag, sizeof(tag));
		p += sizeof(tag);
		sce_paf_memcpy(p, &m_record, sizeof(m_record));
		p += sizeof(m_record);

		tag.type = RECORD_TAG_MAC;
		tag.size = sizeof(m_mac);
		sce_paf_memcpy(p, &tag, sizeof(tag));
		p += sizeof(tag);
		sce_paf_memcpy(p, m_mac, sizeof(m_mac));
		p += sizeof(m_mac);

		tag.type = RECORD_TAG_REVISION;
		tag.size = sizeof(m_revision);
		sce_paf_memcpy(p, &tag, sizeof(tag));
		p += sizeof(tag);
		sce_paf_memcpy(p, &m_revision, sizeof(m_revision));
		p += sizeof(m_revision);

		int size = p - file;
		ret = sceIoWrite(fd, file, size);
		if (ret >= 0 && ret != size)
			ret = PREMO_ERROR_INVALID;
	}
	if (fd >= 0)
		sceIoClose(fd);
	return ret;
}

void RemotePlaySettings::SetRecord(const PrecliRecord *record, const uint8_t *mac, bool save)
{
	sce_paf_memcpy(&m_record, record, sizeof(m_record));
	sce_paf_memcpy(m_mac, mac, sizeof(m_mac));
	if (save)
		Save();
}

void RemotePlaySettings::SetNickname(const char *nickname)
{
	sce_paf_strncpy(m_record.ps3Nickname, nickname, sizeof(m_record.ps3Nickname));
	Save();
}
