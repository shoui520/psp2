/* String, file and clock helpers of the message middleware. */
#ifndef MAIL_MIDDLEWARE_MW_UTIL_H
#define MAIL_MIDDLEWARE_MW_UTIL_H

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "mw_types.h"

extern "C" unsigned long long sce_paf_strtoull(const char *str, char **endptr, int base);

namespace msgmw {

paf::string FormatString(const char *fmt, ...);
int AssignFormat(paf::string *out, const char *fmt, ...);

/* whether the path exists, with the file's size in *size when that is not NULL */
bool FileExists(const paf::string &path, SceSize *size);
bool FileRemove(const paf::string &path);

paf::string Utf16ToUtf8(const paf::wstring &src);
paf::wstring Utf8ToUtf16(const paf::string &src);

/* the network clock's tick, the local clock's without it, or 0 */
SceUInt64 GetCurrentTick();

void *Alloc(SceSize size);
void Free(void *ptr);

/* a byte stream */
class Stream : public RefObj {
public:
	enum {
		SEEK_BEGIN	= 0,
		SEEK_CURRENT	= 1,
		SEEK_LAST	= 2
	};

	virtual int Read(void *buf, SceSize size) = 0;
	virtual int Write(const void *buf, SceSize size) = 0;
	virtual int Seek(int offset, int whence) = 0;
	virtual int GetSize() = 0;
};

class FileStream : public Stream {
public:
	enum OpenMode {
		OPEN_READ		= 0,
		OPEN_WRITE_NEW		= 1,
		OPEN_WRITE		= 2,
		OPEN_READ_WRITE_NEW	= 3
	};

	FileStream();
	virtual ~FileStream();

	bool Open(const char *path, int mode);
	void Close();

	virtual int Read(void *buf, SceSize size);
	virtual int Write(const void *buf, SceSize size);
	virtual int Seek(int offset, int whence);
	virtual int GetSize();

	SceUID m_fd;			/* +0x08 */
};

}

#endif
