/* Directory, text and system helpers of the message middleware. */
#ifndef MAIL_MIDDLEWARE_DIRECTORY_UTIL_H
#define MAIL_MIDDLEWARE_DIRECTORY_UTIL_H

#include <scetypes.h>
#include <std/string>
#include "json_sax_parser.h"

namespace msgmw {

/* what WalkDirectory calls for a directory's entries */
class DirectoryVisitor {
public:
	/* whether to walk the directory */
	virtual bool Begin() = 0;
	virtual void End() = 0;
	virtual void OnFile(const paf::string &path) = 0;
	/* after the directory was walked */
	virtual void OnDirectory(const paf::string &path) = 0;
	~DirectoryVisitor() {}
};

void WalkDirectory(paf::string &path, DirectoryVisitor *visitor);

/* removes what the directory has, down to maxDepth directories (0: all), and itself */
int RemoveDirectory(const paf::string &path, bool removeSelf, SceUInt32 maxDepth);
int MakeDirectory(const paf::string &path);
int RenameFile(const paf::string &from, const paf::string &to);

SceUInt64 ParseDateTime(const paf::string &str);
SceUInt32 GetTickResolution();
/* the system language's code, for NP's servers */
const char *GetLanguageCode();

paf::string ToLower(const paf::string &src);
/* appends src to dst as the inside of a JSON string, by way of the caller's buffer */
void AppendEscaped(paf::wstring *dst, wchar_t *buf, SceSize bufLen, const wchar_t *src);

/* a word and its number */
struct NamedValue {
	const char *name;
	SceUInt32 value;
};

/* sets *value to that of the word that the event's text is */
void FindNamedValue(const JsonSaxParser::Event &event, SceUInt32 *value, const NamedValue *table,
		    SceSize count);

/* whether the title ID or the NP communication ID is that of the party application */
bool IsPartyApp(const char *titleId, const char *npCommId);

}

#endif
