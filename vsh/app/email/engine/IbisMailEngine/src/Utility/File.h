#pragma once

#include "Object.h"
#include "StringBase.h"
#include "List.h"
#include <kernel/iofilemgr.h>

class IbisFile : public IbisObject {
public:
	explicit IbisFile(const char *path, bool allowExternal = false);
	virtual ~IbisFile();

	bool Exists();
	StringBase *GetParent();
	IbisFile *GetParentFile();
	bool IsDirectory();
	SceOff Length();
	bool Delete();
	bool RenameTo(const char *newPath);
	IbisVector *List();
	IbisVector *ListFiles();
	bool Mkdirs();
	SceOff GetTotalSize();

	StringBase *GetPathString() const { return m_path; }
	int GetLastError() const { return m_lastError; }

private:
	friend class FileInputStream;
	friend class FileOutputStream;

	StringBase *m_path;
	SceIoStat m_stat;
	int m_statResult;
	int m_lastError;
};
