#include "pub_file_checker.h"
#include "pub_theme_xml.h"
#include "pub_version.h"

#define THEME_LOG_SIZE		64
#define THEME_VERSION_SIZE	16
#define THEME_TEXT_MAX		127
#define THEME_SOUND_SIZE_MAX	0x500000

/* a WAVE file's parts, little endian */
struct WaveHead {
	char id[4];
	uint8_t size[4];
	char format[4];
};

struct WaveFormat {
	uint8_t tag[2];
	uint8_t channelNum[2];
	uint8_t samplingRate[4];
	uint8_t byteRate[4];
	uint8_t blockSize[2];
	uint8_t depth[2];
	uint8_t extraSize[2];
	uint8_t blockSamples[2];
	uint8_t channelMask[4];
	uint8_t guid[16];
};

struct WaveSampler {
	uint8_t values[7][4];
	uint8_t loopNum[4];
};

struct WaveLoop {
	uint8_t id[4];
	uint8_t type[4];
	uint8_t start[4];
	uint8_t end[4];
	uint8_t fraction[4];
};

#define WAVE_FORMAT_EXTENSIBLE	0xfffe

static inline bool IsTextRight(const char *text)
{
	int length = PubStrlen(text);

	return length > 0 && length <= THEME_TEXT_MAX;
}

static inline void KeepWorse(uint32_t &ret, uint32_t code)
{
	if (PUB_LEVEL(code) > PUB_LEVEL(ret))
		ret = code;
}

uint32_t CFileChecker::checkThemeXml(CFile *file)
{
	CThemeXml theme;
	uint32_t ret = 0;
	char version[THEME_VERSION_SIZE];
	char text[THEME_LOG_SIZE];
	bool failed;

	if (theme.load(file) != 0)
		return m_log->put(PUB_ERROR_FILE_FORMAT, "theme", file->getName(), 0);

	PubSnprintf(text, sizeof(text), "format=%s",
		    PrintVersion(version, sizeof(version), theme.m_info->m_formatVersion,
				 VERSION_FROM_SECOND, VERSION_TEXT_2, &failed));
	m_log->put(PUB_MSG_LOG_ITEM, file->getName(), text, 0);
	PubSnprintf(text, sizeof(text), "Content Version=%s",
		    PrintVersion(version, sizeof(version), theme.m_info->m_contentVersion,
				 VERSION_FROM_SECOND, VERSION_TEXT_2, &failed));
	m_log->put(PUB_MSG_LOG_ITEM, file->getName(), text, 0);
	if (theme.m_info->m_packageKind != 0)
		KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme", file->getName(),
					  "Package Mode is not normal"));
	if (theme.m_info->m_defaultTitle == NULL)
		KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme", file->getName(),
					  "Title(Default) is not specified"));
	else if (!IsTextRight(theme.m_info->m_defaultTitle))
		KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme", file->getName(),
					  "Invalid Title(Default)"));
	for (int i = 0; i < THEME_LANGUAGE_NUM; i++) {
		if (theme.m_info->m_titles[i] != NULL &&
		    !IsTextRight(theme.m_info->m_titles[i])) {
			PubSnprintf(text, sizeof(text), "Invalid Title(lang=%02d)", i);
			KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme",
						  file->getName(), text));
		}
	}
	if (theme.m_info->m_defaultProvider == NULL)
		KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme", file->getName(),
					  "Provider Name(Default) is not specified"));
	else if (!IsTextRight(theme.m_info->m_defaultProvider))
		KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme", file->getName(),
					  "Invalid Provider Name(Default)"));
	for (int i = 0; i < THEME_LANGUAGE_NUM; i++) {
		if (theme.m_info->m_providers[i] != NULL &&
		    !IsTextRight(theme.m_info->m_providers[i])) {
			PubSnprintf(text, sizeof(text), "Invalid Provider(lang=%02d)", i);
			KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme",
						  file->getName(), text));
		}
	}

	if (theme.m_info->m_preview != NULL)
		m_log->put(PUB_MSG_LOG_ITEM, file->getName(),
			   "Start Screen Background Image is specified", 0);
	int num = 0;
	for (int i = 0; i < THEME_BACKGROUND_NUM; i++) {
		if (theme.m_info->m_backgrounds[i] != NULL)
			num++;
	}
	if (num > 0) {
		PubSnprintf(text, sizeof(text),
			    "Home Screen Background Image(s) are specified (%d)", num);
		m_log->put(PUB_MSG_LOG_ITEM, file->getName(), text, 0);
	}
	if (theme.m_info->m_basePage != NULL || theme.m_info->m_currentPage != NULL)
		m_log->put(PUB_MSG_LOG_ITEM, file->getName(),
			   "Home Screen Page Indicator Image(s) are specified", 0);
	if (theme.m_info->m_sound != NULL)
		m_log->put(PUB_MSG_LOG_ITEM, file->getName(), "Home Screen BGM is specified", 0);
	num = 0;
	for (int i = 0; i < THEME_ICON_NUM; i++) {
		if (theme.m_info->m_icons[i] != NULL)
			num++;
	}
	if (num > 0) {
		PubSnprintf(text, sizeof(text), "Icon Image(s) are specified (%d)", num);
		m_log->put(PUB_MSG_LOG_ITEM, file->getName(), text, 0);
	}
	if (theme.m_info->m_noticeIcon != NULL || theme.m_info->m_newNoticeIcon != NULL)
		m_log->put(PUB_MSG_LOG_ITEM, file->getName(),
			   "Notice Indicator Image(s) are specified", 0);
	if (theme.m_info->m_package != NULL)
		m_log->put(PUB_MSG_LOG_ITEM, file->getName(), "Package Image is specified", 0);
	else
		KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme", file->getName(),
					  "Package Image is not specified"));
	if (theme.m_info->m_homePreview != NULL)
		m_log->put(PUB_MSG_LOG_ITEM, file->getName(),
			   "Home Screen Preview Image is specified", 0);
	else
		KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme", file->getName(),
					  "Home Screen Preview Image is not specified"));
	if (theme.m_info->m_startPreview != NULL)
		m_log->put(PUB_MSG_LOG_ITEM, file->getName(),
			   "Start Screen Preview Image is specified", 0);
	else
		KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme", file->getName(),
					  "Start Screen Preview Image is not specified"));
	return ret;
}

/* what ReadSound found */
struct ThemeSound {
	int channelNum;
	int samplingRate;
	int bitRate;
	bool isLooped;
};

enum {
	SOUND_OK = 0,
	SOUND_WRONG = 1,
	SOUND_READ_ERROR = 2
};

/* an ATRAC9 file and its loop */
static inline int ReadSound(CFile *file, ThemeSound *sound)
{
	static const uint8_t s_atrac9[16] = {
		0xd2, 0x42, 0xe1, 0x47, 0xba, 0x36, 0x8d, 0x4d,
		0x88, 0xfc, 0x61, 0x65, 0x4f, 0x8c, 0x83, 0x6c
	};
	union {
		WaveHead head;
		WaveFormat format;
		WaveSampler sampler;
		WaveLoop loop;
	} data;

	if (file->open(true, true) != 0)
		return SOUND_READ_ERROR;
	if (file->read(&data.head, 12) != 12)
		return SOUND_READ_ERROR;
	if (PubMemcmp(data.head.id, "RIFF", 4) != 0)
		return SOUND_WRONG;
	if (file->getSize() != (int64_t)PubGetU32(data.head.size) + 8)
		return SOUND_WRONG;
	if (PubMemcmp(data.head.format, "WAVE", 4) != 0)
		return SOUND_WRONG;

	if (file->read(&data.head, 8) != 8)
		return SOUND_READ_ERROR;
	uint32_t size = PubGetU32(data.head.size);
	if (PubMemcmp(data.head.id, "fmt ", 4) != 0)
		return SOUND_WRONG;
	if (file->read(&data.format, sizeof(data.format)) != sizeof(data.format))
		return SOUND_READ_ERROR;
	if (PubGetU16(data.format.tag) != WAVE_FORMAT_EXTENSIBLE ||
	    PubMemcmp(data.format.guid, s_atrac9, sizeof(s_atrac9)) != 0)
		return SOUND_WRONG;
	sound->channelNum = PubGetU16(data.format.channelNum);
	sound->samplingRate = PubGetU32(data.format.samplingRate);
	sound->bitRate = PubGetU32(data.format.byteRate) * 8;

	int64_t offset = 12 + (int64_t)(size + 8);
	for (;;) {
		if (file->seek(offset) != 0)
			return SOUND_READ_ERROR;
		if (file->read(&data.head, 8) != 8)
			return SOUND_READ_ERROR;
		size = PubGetU32(data.head.size);
		if (PubMemcmp(data.head.id, "smpl", 4) == 0 && !sound->isLooped) {
			if (size < sizeof(data.sampler))
				return SOUND_WRONG;
			if (file->read(&data.sampler, sizeof(data.sampler)) !=
			    sizeof(data.sampler))
				return SOUND_READ_ERROR;
			if (PubGetU32(data.sampler.loopNum) != 0) {
				if (size < sizeof(data.sampler) + sizeof(data.loop))
					return SOUND_WRONG;
				if (file->read(&data.loop, sizeof(data.loop)) !=
				    sizeof(data.loop))
					return SOUND_READ_ERROR;
				if (PubGetU32(data.loop.start) > PubGetU32(data.loop.end))
					return SOUND_WRONG;
				sound->isLooped = true;
			}
		}
		offset += size + 8;
		if (offset == file->getSize())
			break;
	}
	if (file->close() != 0)
		return SOUND_READ_ERROR;
	return SOUND_OK;
}

uint32_t CFileChecker::checkThemeSound(CFile *file)
{
	uint32_t ret = 0;
	char text[THEME_LOG_SIZE];
	ThemeSound sound;

	sound.isLooped = false;
	if (file->getSize() <= 0)
		return m_log->put(PUB_ERROR_FILE_FORMAT, "theme BGM", file->getName(), 0);
	if (file->getSize() > THEME_SOUND_SIZE_MAX) {
		PubSnprintf(text, sizeof(text), "File size is too large (%lld > %dMiB)",
			    file->getSize(), THEME_SOUND_SIZE_MAX >> 20);
		KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme BGM", file->getName(),
					  text));
	}
	switch (ReadSound(file, &sound)) {
	case SOUND_WRONG:
		return m_log->put(PUB_ERROR_FILE_FORMAT, "theme BGM", file->getName(), 0);
	case SOUND_READ_ERROR:
		if (file->isOpen())
			file->close();
		return m_log->put(PUB_ERROR_FILE_READ, "theme BGM", file->getName(), 0);
	}

	PubSnprintf(text, sizeof(text), "%dKiB, %dch/%dHz/%dbps/%s",
		    (int)((file->getSize() + 1023) / 1024), sound.channelNum, sound.samplingRate,
		    sound.bitRate, sound.isLooped ? "loop" : "noloop");
	m_log->put(PUB_MSG_LOG_ITEM, file->getName(), text, 0);
	if (sound.channelNum != 2)
		KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme BGM", file->getName(),
					  "invalid number of channels"));
	if (sound.samplingRate != 48000)
		KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme BGM", file->getName(),
					  "invalid sampling frequency"));
	if (sound.bitRate != 144000)
		KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme BGM", file->getName(),
					  "invalid bps"));
	if (!sound.isLooped)
		KeepWorse(ret, m_log->put(PUB_ERROR_FILE_CONTENT, "theme BGM", file->getName(),
					  "no loop"));
	return ret;
}
