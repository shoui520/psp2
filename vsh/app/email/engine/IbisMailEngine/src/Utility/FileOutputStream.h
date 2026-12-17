#pragma once

#include "OutputStream.h"
#include "File.h"
#include <kernel/iofilemgr.h>

class FileOutputStream : public IbisOutputStream {
public:
	explicit FileOutputStream(IbisFile *file);
	FileOutputStream(IbisFile *file, bool append);
	virtual ~FileOutputStream();

	virtual int Write(const char *buffer, int offset, int length);
	virtual void Close();
	void Flush();
	int GetError() const { return m_error; }

private:
	static int CheckWritePath(const char *path);

	SceUID m_fd;
	IbisFile *m_file;
	int m_error;
};
