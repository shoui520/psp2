/*
 * ScePmlTrace: tag filter and console appender.
 */
#include "party_member_list_internal.h"

using namespace paf;

/* ---- PmlTraceTagFilter ---- */

__attribute__((noinline)) PmlTraceTagFilter::PmlTraceTagFilter(SceInt32 type, const vector<string> &tags)
	: m_type(type), m_tags(tags)
{
}

PmlTraceTagFilter::~PmlTraceTagFilter()
{
}

bool PmlTraceTagFilter::Match(SceInt32 type, const char *tag, SceInt32 level, const char *msg)
{
	(void)level;
	(void)msg;
	if (type != m_type)
		return true;
	if (m_tags.empty())
		return true;
	if (tag == "")
		return true;

	string target(tag);
	for (vector<string>::iterator it = m_tags.begin(); it != m_tags.end(); ++it) {
		if (*it == tag)
			return true;
	}
	return false;
}

/* ---- PmlTraceConsoleAppender ---- */

PmlTraceConsoleAppender::PmlTraceConsoleAppender(const string &name,
						 const vector<string> &tags,
						 const string &level1,
						 const string &level2,
						 const string &pattern)
{
	(void)name;
	m_filters.push_back(new PmlTraceLevelFilter(1, level1));
	m_filters.push_back(new PmlTraceTagFilter(1, tags));
	m_filters.push_back(new PmlTraceStringFilter(1, pattern));
	m_filters.push_back(new PmlTraceLevelFilter(0, level2));
	m_filters.push_back(new PmlTraceTagFilter(0, tags));
}

PmlTraceConsoleAppender::~PmlTraceConsoleAppender()
{
	for (vector<PmlTraceFilter *>::iterator it = m_filters.begin();
	     it != m_filters.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
}

void PmlTraceConsoleAppender::Write(const PmlTraceRecord &record)
{
	for (vector<PmlTraceFilter *>::iterator it = m_filters.begin();
	     it != m_filters.end(); ++it) {
		if (!(*it)->Match(record.formatType, record.tag, record.level, record.message))
			return;
	}

	string baseName;
	string filePath(record.fileName);
	size_t pos = filePath.rfind("\\", string::npos, sce_paf_strlen("\\"));
	if (pos == string::npos)
		pos = filePath.rfind("/", string::npos, sce_paf_strlen("/"));
	baseName = filePath.substr(pos + 1, filePath.size());

	string funcName;
	string funcPath(record.funcName);
	pos = funcPath.rfind(":", string::npos, sce_paf_strlen(":"));
	funcName = funcPath.substr(pos + 1, funcPath.size());

	switch (record.formatType) {
	case 0:
		sce_paf_printf_dummy();
		break;
	case 1:
		sce_paf_printf_dummy();
		break;
	}
}
