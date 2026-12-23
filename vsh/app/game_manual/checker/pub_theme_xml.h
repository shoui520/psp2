/* theme.xml: a theme's description and the names of its files. */
#ifndef CHECKER_PUB_THEME_XML_H
#define CHECKER_PUB_THEME_XML_H

#include "pub_file_xml_reader.h"

#define THEME_LANGUAGE_NUM	20
#define THEME_ICON_NUM		17
#define THEME_BACKGROUND_NUM	10

class CThemeInfo {
public:
	CThemeInfo();
	virtual ~CThemeInfo();

	void clear();

	uint32_t m_formatVersion;
	/* 1 for a theme that comes with the system, which places its icons too */
	int m_packageKind;
	uint32_t m_contentVersion;
	char *m_defaultTitle;
	char *m_titles[THEME_LANGUAGE_NUM];
	char *m_defaultProvider;
	char *m_providers[THEME_LANGUAGE_NUM];
	/* the files */
	char *m_preview;
	char *m_noticeIcon;
	char *m_newNoticeIcon;
	char *m_homePreview;
	char *m_startPreview;
	char *m_package;
	char *m_sound;
	char *m_basePage;
	char *m_currentPage;
	char *m_icons[THEME_ICON_NUM];
	char *m_backgrounds[THEME_BACKGROUND_NUM];
	char *m_thumbnails[THEME_BACKGROUND_NUM];
};

class CThemeXml {
public:
	CThemeXml();
	virtual ~CThemeXml();

	int load(CFile *file);
	int getSystemVersion(uint32_t *version);

	CThemeInfo *m_info;

private:
	int parse(CFile *file);
	int parseStartScreen(CFileXmlReader &reader);
	int parseInformationBar(CFileXmlReader &reader);
	int parseInformation(CFileXmlReader &reader);
	int parseNames(CFileXmlReader &reader, char **defaultName, char **names);
	int parseHome(CFileXmlReader &reader);
	int parseBackgrounds(CFileXmlReader &reader);
	int parseBackground(CFileXmlReader &reader, int index);
	int parseIcon(CFileXmlReader &reader, int index);
	int parsePosition(CFileXmlReader &reader);
};

#endif
