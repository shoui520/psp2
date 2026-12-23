#include "pub_theme_xml.h"
#include "pub_version.h"

#define THEME_NAME_SIZE		20
#define THEME_TAG_SIZE		32
#define THEME_FORMAT_VERSION		0x990000
#define THEME_FORMAT_VERSION_1_00	0x1000000
#define THEME_SYSTEM_VERSION_1_00	0x3500000

CThemeInfo::CThemeInfo()
	: m_formatVersion(0), m_packageKind(-1), m_contentVersion(0), m_defaultTitle(NULL),
	  m_defaultProvider(NULL), m_preview(NULL), m_noticeIcon(NULL), m_newNoticeIcon(NULL),
	  m_homePreview(NULL), m_startPreview(NULL), m_package(NULL), m_sound(NULL),
	  m_basePage(NULL), m_currentPage(NULL)
{
	for (int i = 0; i < THEME_LANGUAGE_NUM; i++) {
		m_titles[i] = NULL;
		m_providers[i] = NULL;
	}
	for (int i = 0; i < THEME_ICON_NUM; i++)
		m_icons[i] = NULL;
	for (int i = 0; i < THEME_BACKGROUND_NUM; i++) {
		m_backgrounds[i] = NULL;
		m_thumbnails[i] = NULL;
	}
}

void CThemeInfo::clear()
{
	m_formatVersion = 0;
	m_packageKind = -1;
	m_contentVersion = 0;
	delete[] m_defaultTitle;
	m_defaultTitle = NULL;
	delete[] m_defaultProvider;
	m_defaultProvider = NULL;
	for (int i = 0; i < THEME_LANGUAGE_NUM; i++) {
		delete[] m_titles[i];
		m_titles[i] = NULL;
		delete[] m_providers[i];
		m_providers[i] = NULL;
	}
	delete[] m_preview;
	m_preview = NULL;
	delete[] m_noticeIcon;
	m_noticeIcon = NULL;
	delete[] m_newNoticeIcon;
	m_newNoticeIcon = NULL;
	delete[] m_homePreview;
	m_homePreview = NULL;
	delete[] m_startPreview;
	m_startPreview = NULL;
	delete[] m_package;
	m_package = NULL;
	delete[] m_sound;
	m_sound = NULL;
	delete[] m_basePage;
	m_basePage = NULL;
	delete[] m_currentPage;
	m_currentPage = NULL;
	for (int i = 0; i < THEME_ICON_NUM; i++) {
		delete[] m_icons[i];
		m_icons[i] = NULL;
	}
	for (int i = 0; i < THEME_BACKGROUND_NUM; i++) {
		delete[] m_backgrounds[i];
		m_backgrounds[i] = NULL;
		delete[] m_thumbnails[i];
		m_thumbnails[i] = NULL;
	}
}

CThemeInfo::~CThemeInfo()
{
	clear();
}

CThemeXml::CThemeXml() : m_info(NULL)
{
	m_info = new CThemeInfo;
}

CThemeXml::~CThemeXml()
{
	delete m_info;
}

static bool FindLanguage(const char *name, int *language)
{
	if (PubStrncmp(name, "m_ja", THEME_NAME_SIZE) == 0) {
		*language = 0;
		return true;
	}
	if (PubStrncmp(name, "m_en", THEME_NAME_SIZE) == 0) {
		*language = 1;
		return true;
	}
	if (PubStrncmp(name, "m_fr", THEME_NAME_SIZE) == 0) {
		*language = 2;
		return true;
	}
	if (PubStrncmp(name, "m_es", THEME_NAME_SIZE) == 0) {
		*language = 3;
		return true;
	}
	if (PubStrncmp(name, "m_de", THEME_NAME_SIZE) == 0) {
		*language = 4;
		return true;
	}
	if (PubStrncmp(name, "m_it", THEME_NAME_SIZE) == 0) {
		*language = 5;
		return true;
	}
	if (PubStrncmp(name, "m_nl", THEME_NAME_SIZE) == 0) {
		*language = 6;
		return true;
	}
	if (PubStrncmp(name, "m_pt", THEME_NAME_SIZE) == 0) {
		*language = 7;
		return true;
	}
	if (PubStrncmp(name, "m_ru", THEME_NAME_SIZE) == 0) {
		*language = 8;
		return true;
	}
	if (PubStrncmp(name, "m_ko", THEME_NAME_SIZE) == 0) {
		*language = 9;
		return true;
	}
	if (PubStrncmp(name, "m_ch", THEME_NAME_SIZE) == 0) {
		*language = 10;
		return true;
	}
	if (PubStrncmp(name, "m_zh", THEME_NAME_SIZE) == 0) {
		*language = 11;
		return true;
	}
	if (PubStrncmp(name, "m_fi", THEME_NAME_SIZE) == 0) {
		*language = 12;
		return true;
	}
	if (PubStrncmp(name, "m_sv", THEME_NAME_SIZE) == 0) {
		*language = 13;
		return true;
	}
	if (PubStrncmp(name, "m_da", THEME_NAME_SIZE) == 0) {
		*language = 14;
		return true;
	}
	if (PubStrncmp(name, "m_no", THEME_NAME_SIZE) == 0) {
		*language = 15;
		return true;
	}
	if (PubStrncmp(name, "m_pl", THEME_NAME_SIZE) == 0) {
		*language = 16;
		return true;
	}
	if (PubStrncmp(name, "m_pt_br", THEME_NAME_SIZE) == 0) {
		*language = 17;
		return true;
	}
	if (PubStrncmp(name, "m_en_gb", THEME_NAME_SIZE) == 0) {
		*language = 18;
		return true;
	}
	if (PubStrncmp(name, "m_tr", THEME_NAME_SIZE) == 0) {
		*language = 19;
		return true;
	}
	return false;
}

static bool FindIcon(const char *name, int *icon)
{
	if (PubStrncmp(name, "m_browser", THEME_NAME_SIZE) == 0) {
		*icon = 0;
		return true;
	}
	if (PubStrncmp(name, "m_video", THEME_NAME_SIZE) == 0) {
		*icon = 16;
		return true;
	}
	if (PubStrncmp(name, "m_music", THEME_NAME_SIZE) == 0) {
		*icon = 6;
		return true;
	}
	if (PubStrncmp(name, "m_ps3Link", THEME_NAME_SIZE) == 0) {
		*icon = 12;
		return true;
	}
	if (PubStrncmp(name, "m_party", THEME_NAME_SIZE) == 0) {
		*icon = 9;
		return true;
	}
	if (PubStrncmp(name, "m_trophy", THEME_NAME_SIZE) == 0) {
		*icon = 15;
		return true;
	}
	if (PubStrncmp(name, "m_near", THEME_NAME_SIZE) == 0) {
		*icon = 7;
		return true;
	}
	if (PubStrncmp(name, "m_hostCollabo", THEME_NAME_SIZE) == 0) {
		*icon = 2;
		return true;
	}
	if (PubStrncmp(name, "m_ps4Link", THEME_NAME_SIZE) == 0) {
		*icon = 13;
		return true;
	}
	if (PubStrncmp(name, "m_friend", THEME_NAME_SIZE) == 0) {
		*icon = 4;
		return true;
	}
	if (PubStrncmp(name, "m_email", THEME_NAME_SIZE) == 0) {
		*icon = 3;
		return true;
	}
	if (PubStrncmp(name, "m_calendar", THEME_NAME_SIZE) == 0) {
		*icon = 1;
		return true;
	}
	if (PubStrncmp(name, "m_message", THEME_NAME_SIZE) == 0) {
		*icon = 5;
		return true;
	}
	if (PubStrncmp(name, "m_parental", THEME_NAME_SIZE) == 0) {
		*icon = 8;
		return true;
	}
	if (PubStrncmp(name, "m_camera", THEME_NAME_SIZE) == 0) {
		*icon = 10;
		return true;
	}
	if (PubStrncmp(name, "m_settings", THEME_NAME_SIZE) == 0) {
		*icon = 14;
		return true;
	}
	if (PubStrncmp(name, "m_power", THEME_NAME_SIZE) == 0) {
		*icon = 11;
		return true;
	}
	return false;
}

/* an element that has only a text, which is kept */
static inline int ReadText(CFileXmlReader &reader, char **text)
{
	int token;

	if (reader.read(&token) != 0)
		return -1;
	if (token == CFileXmlReader::TOKEN_TEXT) {
		int size = PubStrlen(reader.getText(true)) + 1;

		if (*text != NULL)
			return -1;
		*text = new char[size];
		PubStrncpy(*text, reader.getText(true), size);
		if (reader.read(&token) != 0)
			return -1;
	}
	if (token != CFileXmlReader::TOKEN_END)
		return -1;
	return 0;
}

static inline int ReadVersion(CFileXmlReader &reader, uint32_t *version)
{
	int token;

	if (reader.read(&token) != 0)
		return -1;
	if (token == CFileXmlReader::TOKEN_TEXT) {
		bool failed;

		*version = ParseVersion(reader.getText(true), VERSION_TEXT_2, VERSION_FROM_SECOND,
					&failed);
		if (failed)
			return -1;
		if (reader.read(&token) != 0)
			return -1;
	}
	if (token != CFileXmlReader::TOKEN_END)
		return -1;
	return 0;
}

/* an element whose text does not matter */
static inline int SkipText(CFileXmlReader &reader)
{
	int token;

	if (reader.read(&token) != 0)
		return -1;
	if (token == CFileXmlReader::TOKEN_TEXT && reader.read(&token) != 0)
		return -1;
	if (token != CFileXmlReader::TOKEN_END)
		return -1;
	return 0;
}

static inline bool IsNamed(CFileXmlReader &reader, const char *name)
{
	return PubStrncmp(reader.getName(), name, THEME_TAG_SIZE) == 0;
}

inline __attribute__((always_inline)) int CThemeXml::parseStartScreen(CFileXmlReader &reader)
{
	int token;

	for (;;) {
		if (!reader.readTag(&token))
			return -1;
		if (token == CFileXmlReader::TOKEN_END)
			return 0;
		if (IsNamed(reader, "m_filePath")) {
			if (ReadText(reader, &m_info->m_preview) != 0)
				return -1;
		} else if (SkipText(reader) != 0) {
			return -1;
		}
	}
}

inline __attribute__((always_inline)) int CThemeXml::parseInformationBar(CFileXmlReader &reader)
{
	int token;

	for (;;) {
		if (!reader.readTag(&token))
			return -1;
		if (token == CFileXmlReader::TOKEN_END)
			return 0;
		if (IsNamed(reader, "m_noNoticeFilePath")) {
			if (ReadText(reader, &m_info->m_noticeIcon) != 0)
				return -1;
		} else if (IsNamed(reader, "m_newNoticeFilePath")) {
			if (ReadText(reader, &m_info->m_newNoticeIcon) != 0)
				return -1;
		} else if (SkipText(reader) != 0) {
			return -1;
		}
	}
}

/* a name and what it is in the languages */
inline __attribute__((always_inline)) int CThemeXml::parseNames(CFileXmlReader &reader, char **defaultName, char **names)
{
	int token;

	for (;;) {
		if (!reader.readTag(&token))
			return -1;
		if (token == CFileXmlReader::TOKEN_END)
			return 0;
		if (IsNamed(reader, "m_default")) {
			if (ReadText(reader, defaultName) != 0)
				return -1;
		} else if (IsNamed(reader, "m_param")) {
			for (;;) {
				int language = -1;

				if (!reader.readTag(&token))
					return -1;
				if (token == CFileXmlReader::TOKEN_END)
					break;
				if (!FindLanguage(reader.getName(), &language))
					return -1;
				if (ReadText(reader, &names[language]) != 0)
					return -1;
			}
		} else {
			return -1;
		}
	}
}

inline __attribute__((always_inline)) int CThemeXml::parseInformation(CFileXmlReader &reader)
{
	int token;

	for (;;) {
		if (!reader.readTag(&token))
			return -1;
		if (token == CFileXmlReader::TOKEN_END)
			return 0;
		if (IsNamed(reader, "m_contentVer")) {
			if (ReadVersion(reader, &m_info->m_contentVersion) != 0)
				return -1;
		} else if (IsNamed(reader, "m_title")) {
			if (parseNames(reader, &m_info->m_defaultTitle, m_info->m_titles) != 0)
				return -1;
		} else if (IsNamed(reader, "m_provider")) {
			if (parseNames(reader, &m_info->m_defaultProvider, m_info->m_providers) !=
			    0)
				return -1;
		} else if (IsNamed(reader, "m_homePreviewFilePath")) {
			if (ReadText(reader, &m_info->m_homePreview) != 0)
				return -1;
		} else if (IsNamed(reader, "m_startPreviewFilePath")) {
			if (ReadText(reader, &m_info->m_startPreview) != 0)
				return -1;
		} else if (IsNamed(reader, "m_packageImageFilePath")) {
			if (ReadText(reader, &m_info->m_package) != 0)
				return -1;
		} else if (SkipText(reader) != 0) {
			return -1;
		}
	}
}

inline __attribute__((always_inline)) int CThemeXml::parseBackground(CFileXmlReader &reader, int index)
{
	int token;

	for (;;) {
		if (!reader.readTag(&token))
			return -1;
		if (token == CFileXmlReader::TOKEN_END)
			return 0;
		if (IsNamed(reader, "m_thumbnailFilePath")) {
			if (ReadText(reader, &m_info->m_thumbnails[index]) != 0)
				return -1;
		} else if (IsNamed(reader, "m_imageFilePath")) {
			if (ReadText(reader, &m_info->m_backgrounds[index]) != 0)
				return -1;
		} else if (IsNamed(reader, "m_waveType")) {
			if (SkipText(reader) != 0)
				return -1;
		} else if (IsNamed(reader, "m_fontColor")) {
			if (SkipText(reader) != 0)
				return -1;
		} else if (IsNamed(reader, "m_fontShadow")) {
			if (SkipText(reader) != 0)
				return -1;
		} else {
			return -1;
		}
	}
}

inline __attribute__((always_inline)) int CThemeXml::parseBackgrounds(CFileXmlReader &reader)
{
	int token;

	for (int i = 0;; i++) {
		if (!reader.readTag(&token))
			return -1;
		if (token == CFileXmlReader::TOKEN_END)
			return 0;
		if (!IsNamed(reader, "BackgroundParam"))
			return -1;
		if (i >= THEME_BACKGROUND_NUM)
			return -1;
		if (parseBackground(reader, i) != 0)
			return -1;
	}
}

inline __attribute__((always_inline)) int CThemeXml::parseIcon(CFileXmlReader &reader, int index)
{
	int token;

	for (;;) {
		if (!reader.readTag(&token))
			return -1;
		if (token == CFileXmlReader::TOKEN_END)
			return 0;
		if (IsNamed(reader, "m_iconFilePath")) {
			if (ReadText(reader, &m_info->m_icons[index]) != 0)
				return -1;
		} else if (m_info->m_packageKind == 1 && IsNamed(reader, "m_pagePos")) {
			if (SkipText(reader) != 0)
				return -1;
		} else if (m_info->m_packageKind == 1 && IsNamed(reader, "m_iconPos")) {
			if (SkipText(reader) != 0)
				return -1;
		} else {
			return -1;
		}
	}
}

inline __attribute__((always_inline)) int CThemeXml::parsePosition(CFileXmlReader &reader)
{
	int token;

	for (;;) {
		if (!reader.readTag(&token))
			return -1;
		if (token == CFileXmlReader::TOKEN_END)
			return 0;
		if (IsNamed(reader, "m_pagePos")) {
			if (SkipText(reader) != 0)
				return -1;
		} else if (IsNamed(reader, "m_iconPos")) {
			if (SkipText(reader) != 0)
				return -1;
		} else {
			return -1;
		}
	}
}

inline __attribute__((always_inline)) int CThemeXml::parseHome(CFileXmlReader &reader)
{
	int token;

	for (;;) {
		int icon;

		if (!reader.readTag(&token))
			return -1;
		if (token == CFileXmlReader::TOKEN_END)
			return 0;
		if (IsNamed(reader, "m_bgParam")) {
			if (parseBackgrounds(reader) != 0)
				return -1;
		} else if (IsNamed(reader, "m_bgmFilePath")) {
			if (ReadText(reader, &m_info->m_sound) != 0)
				return -1;
		} else if (IsNamed(reader, "m_basePageFilePath")) {
			if (ReadText(reader, &m_info->m_basePage) != 0)
				return -1;
		} else if (IsNamed(reader, "m_curPageFilePath")) {
			if (ReadText(reader, &m_info->m_currentPage) != 0)
				return -1;
		} else if (FindIcon(reader.getName(), &icon)) {
			if (parseIcon(reader, icon) != 0)
				return -1;
		} else if (m_info->m_packageKind == 1 &&
			   (IsNamed(reader, "m_welcomePark") || IsNamed(reader, "m_store"))) {
			if (parsePosition(reader) != 0)
				return -1;
		} else {
			return -1;
		}
	}
}

inline __attribute__((always_inline)) int CThemeXml::parse(CFile *file)
{
	CFileXmlReader reader(file);
	int token;

	for (;;) {
		if (reader.readNext(&token) != 0)
			return -1;
		if (token == CFileXmlReader::TOKEN_START)
			break;
		if (token == CFileXmlReader::TOKEN_INSTRUCTION ||
		    token == CFileXmlReader::TOKEN_COMMENT)
			continue;
		/* a byte order mark is not a text */
		if (token != CFileXmlReader::TOKEN_TEXT ||
		    PubStrcmp(reader.getText(true), "\xef\xbb\xbf") != 0)
			return -1;
	}
	if (PubStrncmp(reader.getName(), "theme", 10) != 0)
		return -1;

	const char *value = reader.getAttribute("format-ver");
	bool failed;
	if (value == NULL)
		return -1;
	m_info->m_formatVersion = ParseVersion(value, VERSION_TEXT_2, VERSION_FROM_SECOND, &failed);
	if (failed)
		return -1;
	value = reader.getAttribute("package");
	if (value == NULL)
		return -1;
	m_info->m_packageKind = PubStrtoul(value, NULL, 10);
	if (m_info->m_packageKind != 0 && m_info->m_packageKind != 1)
		return -1;

	for (;;) {
		if (reader.readNext(&token) != 0)
			return -1;
		if (token == CFileXmlReader::TOKEN_END)
			break;
		if (token != CFileXmlReader::TOKEN_START)
			return -1;
		if (IsNamed(reader, "StartScreenProperty")) {
			if (parseStartScreen(reader) != 0)
				return -1;
		} else if (IsNamed(reader, "InfomationBarProperty")) {
			if (parseInformationBar(reader) != 0)
				return -1;
		} else if (IsNamed(reader, "InfomationProperty")) {
			if (parseInformation(reader) != 0)
				return -1;
		} else if (IsNamed(reader, "HomeProperty")) {
			if (parseHome(reader) != 0)
				return -1;
		} else {
			return -1;
		}
	}
	return 0;
}

int CThemeXml::load(CFile *file)
{
	m_info->clear();
	if (file->open(true, true) != 0)
		return -1;

	int ret = parse(file);
	if (file->close() != 0)
		ret = -1;
	if (ret != 0)
		m_info->clear();
	return ret;
}

/* the system software that a theme's format needs */
int CThemeXml::getSystemVersion(uint32_t *version)
{
	*version = 0;
	if (this == NULL || m_info == NULL)
		return -1;
	switch (m_info->m_formatVersion) {
	case THEME_FORMAT_VERSION:
		*version = 0;
		break;
	case THEME_FORMAT_VERSION_1_00:
		*version = THEME_SYSTEM_VERSION_1_00;
		break;
	default:
		return -1;
	}
	return 0;
}
