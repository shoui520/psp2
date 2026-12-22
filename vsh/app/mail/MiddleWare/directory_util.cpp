#include <kernel/iofilemgr.h>
#include <kernel/regmgr.h>
#include <rtc.h>
#include <sceerror.h>
#include <std/string.h>
#include "directory_iterator.h"
#include "directory_util.h"
#include "mw_buffer.h"
#include "mw_util.h"

namespace msgmw {

/* removes what it visits */
class RemovingVisitor : public DirectoryVisitor {
public:
	explicit RemovingVisitor(SceUInt32 maxDepth) : m_result(0), m_depth(0), m_maxDepth(maxDepth + 1)
	{
	}

	virtual bool Begin()
	{
		SceUInt32 depth = m_depth + 1;

		if (m_maxDepth > 1 && depth >= m_maxDepth)
			return false;
		m_depth = depth;
		return true;
	}

	virtual void End()
	{
		--m_depth;
	}

	virtual void OnFile(const paf::string &path)
	{
		if (!FileRemove(path) && m_result == 0)
			m_result = MSG_ERROR_FILE;
	}

	virtual void OnDirectory(const paf::string &path)
	{
		if (sceIoRmdir(path.c_str()) != 0 && m_result == 0)
			m_result = MSG_ERROR_FILE;
	}

	virtual ~RemovingVisitor()
	{
	}

	int m_result;			/* +0x04 */
	SceUInt32 m_depth;		/* +0x08 */
	SceUInt32 m_maxDepth;		/* +0x0C: 1 for any */
};

void WalkDirectory(paf::string &path, DirectoryVisitor *visitor)
{
	if (!visitor->Begin())
		return;

	DirectoryIterator it;

	if (it.Open(path) != 0)
		return;

	while (!it.IsEnd()) {
		const char *name = it.GetName();

		if (sce_paf_strcmp(name, ".") == 0 || sce_paf_strcmp(name, "..") == 0) {
			it.Next();
			continue;
		}

		bool isDirectory = it.IsDirectory();
		SceSize length = path.size();

		if (isDirectory) {
			path = path + "/" + name;
			WalkDirectory(path, visitor);
			visitor->OnDirectory(path);
			path = path.substr(0, length);
		} else {
			path = path + "/" + name;
			visitor->OnFile(path);
			path = path.substr(0, length);
		}
		it.Next();
	}
	it.Close();
	visitor->End();
}

int RemoveDirectory(const paf::string &path, bool removeSelf, SceUInt32 maxDepth)
{
	RemovingVisitor visitor(maxDepth);
	paf::string current(path);

	WalkDirectory(current, &visitor);
	if (removeSelf && sceIoRmdir(path.c_str()) != 0)
		return MSG_ERROR_FILE;
	return visitor.m_result;
}

int MakeDirectory(const paf::string &path)
{
	switch (sceIoMkdir(path.c_str(), SCE_STM_RWU | 06)) {
	case 0:
	case SCE_ERROR_ERRNO_EEXIST:
		return 0;
	default:
		return MSG_ERROR_FILE;
	}
}

int RenameFile(const paf::string &from, const paf::string &to)
{
	return sceIoRename(from.c_str(), to.c_str()) != 0 ? MSG_ERROR_FILE : 0;
}

SceUInt64 ParseDateTime(const paf::string &str)
{
	SceRtcTick tick;

	sceRtcParseDateTime(&tick, str.c_str());
	return tick.tick;
}

SceUInt32 GetTickResolution()
{
	return sceRtcGetTickResolution();
}

const char *GetLanguageCode()
{
	int language;

	if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &language) != 0)
		return "en";

	switch (language) {
	case 0:		return "ja";
	case 1:		return "en";
	case 2:		return "fr";
	case 3:		return "es";
	case 4:		return "de";
	case 5:		return "it";
	case 6:		return "nl";
	case 7:		return "pt";
	case 8:		return "ru";
	case 9:		return "ko";
	case 10:	return "zh-TW";
	case 11:	return "zh-CN";
	case 12:	return "fi";
	case 13:	return "sv";
	case 14:	return "da";
	case 15:	return "no";
	case 16:	return "pl";
	case 17:	return "pt-BR";
	case 18:	return "en-GB";
	case 19:	return "tr";
	default:	return "en";
	}
}

paf::string ToLower(const paf::string &src)
{
	Buffer buffer(src.size() + 1);
	char *str = (char *)buffer.m_data;
	char *p = str;

	sce_paf_strncpy(str, src.c_str(), src.size());

	SceSize length = src.size();

	for (SceSize i = 0; i < length; ++i, ++p) {
		if (*p <= 'Z' && *p >= 'A')
			*p += 'a' - 'A';
	}
	return str;
}

void AppendEscaped(paf::wstring *dst, wchar_t *buf, SceSize bufLen, const wchar_t *src)
{
	SceSize used = 0;
	SceSize length = sce_paf_wcslen(src);

	for (SceSize i = 0; i < length; ++i, ++src) {
		switch (*src) {
		case L'\b':
			buf[used++] = L'\\';
			buf[used++] = L'f';	/* sic */
			break;
		case L'\f':
			buf[used++] = L'\\';
			buf[used++] = L'f';
			break;
		case L'\t':
			buf[used++] = L'\\';
			buf[used++] = L't';
			break;
		case L'\n':
			buf[used++] = L'\\';
			buf[used++] = L'n';
			break;
		case L'\r':
			buf[used++] = L'\\';
			buf[used++] = L'r';
			break;
		case L'"':
		case L'/':
		case L'\\':
			buf[used++] = L'\\';
			/* fall through */
		default:
			buf[used++] = *src;
			if (used >= bufLen - 2) {
				dst->append(buf, used);
				used = 0;
			}
			break;
		}
	}
	if (used != 0)
		dst->append(buf, used);
}

void FindNamedValue(const JsonSaxParser::Event &event, SceUInt32 *value, const NamedValue *table,
		    SceSize count)
{
	for (SceSize i = 0; i < count; ++i) {
		if (sce_paf_strncmp(event.text, table[i].name,
				    sce_paf_strlen(table[i].name) < event.length ?
					    event.length : sce_paf_strlen(table[i].name)) == 0) {
			*value = table[i].value;
			return;
		}
	}
}

bool IsPartyApp(const char *titleId, const char *npCommId)
{
	if (sce_paf_strncmp(titleId, "NPXS10001", sce_paf_strlen("NPXS10001")) == 0 ||
	    sce_paf_strncmp(npCommId, "NPXS10001_00", sce_paf_strlen("NPXS10001_00")) == 0)
		return true;
	return false;
}

}
