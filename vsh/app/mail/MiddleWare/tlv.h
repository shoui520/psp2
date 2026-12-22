/* Files of values that have a tag and a size each. */
#ifndef MAIL_MIDDLEWARE_TLV_H
#define MAIL_MIDDLEWARE_TLV_H

#include <scetypes.h>
#include "mw_util.h"

namespace msgmw {

/* what comes before a value */
struct TlvHeader {
	TlvHeader();

	int tag;		/* +0x00 */
	SceSize size;		/* +0x04 */
};

/* writes a file through the caller's buffer */
class TlvWriter {
public:
	TlvWriter(void *buf, SceSize size, const char *path);
	~TlvWriter();

	int Write(int tag, const void *value, SceSize size);
	/* the same, but leaves m_valueOffset */
	int Add(int tag, const void *value, SceSize size);
	int Flush();

private:
	FileStream m_file;	/* +0x00 */
	bool m_isOpen;		/* +0x0C */
	char *m_buf;		/* +0x10 */
	char *m_cur;		/* +0x14 */
	char *m_end;		/* +0x18 */
	SceSize m_size;		/* +0x1C */
	int m_flushed;		/* +0x20: what the file has of the values */
	int m_valueOffset;	/* +0x24: where the file has the last value's size or data */
};

/* reads a file through the caller's buffer */
class TlvReader {
public:
	TlvReader();
	~TlvReader();

	int Open(void *buf, SceSize size, const char *path);
	int ReadHeader(TlvHeader *header);
	int ReadValue(void *value, SceSize size);
	bool IsEnd();
	int Next();

private:
	const char *m_path;	/* +0x00 */
	FileStream m_file;	/* +0x04 */
	bool m_isOpen;		/* +0x10 */
	char *m_buf;		/* +0x14 */
	char *m_cur;		/* +0x18 */
	SceSize m_size;		/* +0x1C */
	int m_filled;		/* +0x20: what the buffer has */
	int m_offset;		/* +0x24: where the file is */
	int m_reserved;		/* +0x28 */
	int m_limit;		/* +0x2C: where the values end, 0 for the file's end */
};

}

#endif
