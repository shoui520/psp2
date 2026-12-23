#include <stddef.h>
#include "pub_file_checker.h"

void ProgramInfo::clear()
{
	m_isValid = 0;
	m_library[0] = 0;
	m_module[0] = 0;
	m_name[0] = 0;
}

CFileChecker::CFileChecker(CLog *log, int options, CTempStorage *storage, CheckContext *context,
			   CCheckAbort *abort, CCheckLog *fileLog)
	: m_log(log), m_options(options), m_owns(false), m_storage(NULL), m_context(NULL),
	  m_abort(NULL), m_fileLog(NULL)
{
	if (storage != NULL && context != NULL && abort != NULL && fileLog != NULL) {
		m_storage = storage;
		m_context = context;
		m_abort = abort;
		m_fileLog = fileLog;
	} else {
		m_owns = true;
		m_storage = new CTempStorage(false);
		m_context = new CheckContext;
		m_abort = new CCheckAbort;
		m_fileLog = new CCheckLog(FILE_LOG_MAX, FILE_LOG_LENGTH, CHECK_LOG_INFO);
	}
}

CFileChecker::~CFileChecker()
{
	if (m_owns) {
		delete m_fileLog;
		m_fileLog = NULL;
		delete m_abort;
		m_abort = NULL;
		delete m_context;
		m_context = NULL;
		delete m_storage;
		m_storage = NULL;
	}
}

uint32_t CFileChecker::check(CFile *file, int unused, int type, int *actualType)
{
	uint32_t ret = 0;

	if (type == FILE_THEME_XML) {
		ret = checkThemeXml(file);
	} else if (type == FILE_THEME_SOUND) {
		ret = checkThemeSound(file);
	} else {
		CStream *stream = PubOpenStream(file, true);

		if (stream != NULL) {
			if (type == FILE_UNKNOWN) {
				if ((uint64_t)stream->m_state.m_size < 4) {
					type = FILE_OTHER;
				} else {
					char magic[4];

					if (stream->open() != 0 || stream->read(magic, 4) != 4 ||
					    stream->close() != 0) {
						if (stream->isOpen())
							stream->close();
						ret = m_log->put(PUB_ERROR_LOGIC, "examine ftype",
								 0, 0);
						delete stream;
						*actualType = type;
						return ret;
					}
					type = FILE_OTHER;
					if (PubMemcmp(magic, "SCE", 4) == 0)
						type = FILE_PROGRAM;
				}
			}
			if (type != FILE_OTHER) {
				m_fileLog->clear();
				CFileCheck::Check(m_fileLog, m_abort, m_context, m_storage, stream,
						  type);
				for (int i = 0; i < (int)m_fileLog->m_items.size(); i++) {
					uint32_t code = GetFileLogCode(m_fileLog->m_items[i].m_level);

					m_log->put(code, m_fileLog->m_items[i].m_text, 0, 0);
					if (PUB_LEVEL(code) > PUB_LEVEL(ret))
						ret = code;
				}
			}
			delete stream;
		} else {
			ret = m_log->put(PUB_ERROR_LOGIC, "checkFile()", 0, 0);
		}
	}
	*actualType = type;
	return ret;
}
