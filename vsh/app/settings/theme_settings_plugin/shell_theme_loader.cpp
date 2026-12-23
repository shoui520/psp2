/*
 * SceSettings theme_settings_plugin — ShellThemeReader::Load (0x8117ce74..0x8117e042 CEX).
 */
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <file/localfile.h>
#include <buffer/buffer.h>
#include <datetime/datetime.h>

#include "vsh/app/shell/theme.h"
#include "vsh/app/shell/src/nsx/nsx_internal.h"

using namespace paf;

#define SHELL_THEME_FILE "theme.xml"

static const int kThemeReaderErrorNoMemory = -2146397952;	/* 0x80109100 */
static const int kThemeReaderErrorOpenFailed = -2146397951;	/* 0x80109101 */
static const int kThemeReaderErrorTooLarge = -2146397950;	/* 0x80109102 */
static const int kThemeReaderErrorParseFailed = -2146397949;	/* 0x80109103 */

bool themeParseRootChildren(LsdbThemeInfo *info, Locale locale, int formatVer,
			    bool loadOption, NsxXmlNode &rootNode, bool isFinal);
bool themeParseRootElement(LsdbThemeInfo *info, int *outFormatVer, bool loadOption,
			   NsxXmlNode &rootNode);

/* (0x813BE860) */
int ShellThemeReader::Load()
{
	common::SharedPtr<MallocBuffer> buf = MallocBuffer::Allocate(0x2000);
	if (buf.get() == NULL)
		return kThemeReaderErrorNoMemory;

	string xmlPath = m_path;
	xmlPath += SHELL_THEME_FILE;

	int openErr = 0;
	common::SharedPtr<File> file = LocalFile::Open(xmlPath.c_str(), SCE_O_RDONLY, 0, &openErr);
	if (file.get() == NULL)
		return kThemeReaderErrorOpenFailed;

	if (file->GetFileSize() > 0x8000)
		return kThemeReaderErrorTooLarge;

	m_info.reset(new LsdbThemeInfo());
	if (m_info.get() == NULL)
		return kThemeReaderErrorNoMemory;

	m_info->path = m_path;

	FileStat stat;
	if (file->Getstat(&stat) == 0)
		m_info->m_lastModifiedTime = datetime::DateTime::ConvertDateTimeToRtcTick(stat.st_mtime);

	NsxXmlNode rootNode;
	NsxXmlSaxParser saxParser;
	shellXmlSaxCreate(&saxParser, &rootNode, true, true);

	bool checkedHeader = false;
	bool isFinal = false;
	while (!isFinal) {
		int bytesRead = file->Read(buf->GetAddr(), buf->GetSize());
		if (bytesRead < 0) {
			m_info.reset();
			shellXmlSaxDestroy(&saxParser);
			return kThemeReaderErrorParseFailed;
		}
		isFinal = (bytesRead < (int)buf->GetSize());
		if (shellXmlSaxParse(&saxParser, (const char *)buf->GetAddr(),
				     (SceSize)bytesRead, isFinal) != 0) {
			m_info.reset();
			shellXmlSaxDestroy(&saxParser);
			return kThemeReaderErrorParseFailed;
		}

		if (!checkedHeader) {
			checkedHeader = true;
			if (!themeParseRootElement(m_info.get(), &m_state, m_loadOption,
						   rootNode)) {
				m_info.reset();
				shellXmlSaxDestroy(&saxParser);
				return kThemeReaderErrorParseFailed;
			}
		}

		if (!themeParseRootChildren(m_info.get(), m_locale, m_state, m_loadOption,
					    rootNode, isFinal)) {
			m_info.reset();
			shellXmlSaxDestroy(&saxParser);
			return kThemeReaderErrorParseFailed;
		}
	}

	shellXmlSaxDestroy(&saxParser);
	return 0;
}
