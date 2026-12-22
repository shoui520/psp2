/* The entries of a directory, one after the other. */
#ifndef MAIL_MIDDLEWARE_DIRECTORY_ITERATOR_H
#define MAIL_MIDDLEWARE_DIRECTORY_ITERATOR_H

#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <std/string>
#include "mw_buffer.h"
#include "mw_types.h"

namespace msgmw {

class DirectoryIterator {
public:
	enum Time {
		TIME_ACCESSED	= 0,
		TIME_CREATED	= 1,
		TIME_MODIFIED	= 2
	};

	DirectoryIterator();
	~DirectoryIterator();

	int Open(const paf::string &path);
	void Close();
	bool Next();

	bool IsEnd() const;
	bool IsDirectory() const;
	const char *GetName() const;
	SceUInt64 GetTime(int kind) const;
	int GetSize() const;

private:
	IntrusivePtr<Buffer> m_buffer;	/* +0x00 */
	bool m_valid;			/* +0x04 */
	SceUID m_dir;			/* +0x08 */
	SceIoDirent *m_entry;		/* +0x0C */
};

}

#endif
