/* Checks a content's files and turns what is found into messages of the log. */
#ifndef CHECKER_PUB_FILE_CHECKER_H
#define CHECKER_PUB_FILE_CHECKER_H

#include "pub_file_check.h"
#include "pub_log.h"

/* a file's log */
#define FILE_LOG_MAX		128
#define FILE_LOG_LENGTH		127

class CFileChecker {
public:
	/* with a storage, a context and a log of its own unless all are given */
	CFileChecker(CLog *log, int options, CTempStorage *storage, CheckContext *context,
		     CCheckAbort *abort, CCheckLog *fileLog);
	virtual ~CFileChecker();

	/* the most severe message's code; the type that the file turned out to be */
	uint32_t check(CFile *file, int unused, int type, int *actualType);

private:
	uint32_t checkThemeXml(CFile *file);
	uint32_t checkThemeSound(CFile *file);

	CLog *m_log;
	int m_options;
	bool m_owns;
	CTempStorage *m_storage;
	CheckContext *m_context;
	CCheckAbort *m_abort;
	CCheckLog *m_fileLog;
};

#endif
