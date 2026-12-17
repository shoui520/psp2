#pragma once

#include "InputStream.h"
#include "File.h"
#include <kernel/iofilemgr.h>

class FileInputStream : public IbisInputStream {
public:
	FileInputStream(IbisFile *file, bool ownFile);
	virtual ~FileInputStream();

	void SetReadLimit(int limit);

	virtual int Read(char *buffer, int offset, int length);
	virtual int Read();
	virtual void Close();
	virtual int Skip(int count);

private:
	SceUID m_fd;
	int m_error;
	IbisFile *m_file;
	bool m_ownFile;
	int m_readLimit;
	int m_readBytes;
};
