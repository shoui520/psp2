/*
 * ScePmlTrace / ScePmlTraceReload: trace logging subsystem with console and
 * file appenders, level/tag/substring filters, and reload lock.
 */
#include "party_member_list_internal.h"

using namespace paf;
using namespace paf::common;
using namespace paf::datetime;
using namespace paf::thread;

static PmlTraceLock *s_pmlTraceLock = NULL;
static PmlTraceReloadState *s_pmlTraceReloadState = NULL;
static RWLock s_pmlTraceReloadLock("ScePmlTraceReload", 0);

/* ---- PmlTraceLevelFilter ---- */

__attribute__((noinline)) PmlTraceLevelFilter::PmlTraceLevelFilter(SceInt32 type, const string &levelStr)
	: m_type(type), m_maxLevel(sce_paf_atoi(levelStr.c_str()))
{
}

PmlTraceLevelFilter::~PmlTraceLevelFilter()
{
}

bool PmlTraceLevelFilter::Match(SceInt32 type, const char *tag, SceInt32 level, const char *msg)
{
	(void)tag;
	(void)msg;
	if (type != m_type)
		return true;
	return m_maxLevel == 0 || level <= m_maxLevel;
}

/* ---- PmlTraceStringFilter ---- */

__attribute__((noinline)) PmlTraceStringFilter::PmlTraceStringFilter(SceInt32 type, const string &pattern)
	: m_type(type), m_pattern(pattern)
{
}

PmlTraceStringFilter::~PmlTraceStringFilter()
{
}

bool PmlTraceStringFilter::Match(SceInt32 type, const char *tag, SceInt32 level, const char *msg)
{
	(void)tag;
	(void)level;
	if (type != m_type)
		return true;
	if (m_pattern.empty())
		return true;

	string text(msg);
	if (text.find(m_pattern) != string::npos)
		return true;
	return false;
}

/* ---- PmlTraceFileAppender ---- */

PmlTraceFileAppender::PmlTraceFileAppender(const string &name,
					   const vector<string> &tags,
					   const string &level1,
					   const string &level2,
					   const string &pattern,
					   const string &filePath,
					   const string &openMode)
	: m_filePath(filePath)
{
	(void)name;
	if (m_filePath.empty())
		return;

	m_filters.push_back(new PmlTraceLevelFilter(1, level1));
	m_filters.push_back(new PmlTraceTagFilter(1, tags));
	m_filters.push_back(new PmlTraceStringFilter(1, pattern));
	m_filters.push_back(new PmlTraceLevelFilter(0, level2));
	m_filters.push_back(new PmlTraceTagFilter(0, tags));

	LocalFile localFile;
	if (openMode != "a") {
		int32_t err;
		SharedPtr<File> file;
		string fullPath;
		fullPath.append(m_filePath);
		file = LocalFile::Open(fullPath.c_str(), 0x603, 0, &err);
		if (err != 0)
			return;
		file->Close();
	}
}

PmlTraceFileAppender::~PmlTraceFileAppender()
{
	for (vector<PmlTraceFilter *>::iterator it = m_filters.begin();
	     it != m_filters.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	m_filters.clear();
}

void PmlTraceFileAppender::Write(const PmlTraceRecord &record)
{
	if (m_filePath.empty())
		return;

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

	string formatted;

	switch (record.formatType) {
	case 1: {
		DateTime dtHour(record.dateTime);
		DateTime dtMin(record.dateTime);
		DateTime dtSec(record.dateTime);
		formatted = PmlTraceFormat("%02d:%02d:%02d 0x%x %s(%d): %s() %s",
					   dtHour.m_hour, dtMin.m_minute, dtSec.m_second,
					   record.threadId,
					   baseName.c_str(), record.line,
					   funcName.c_str(), record.message);
		break;
	}
	case 0: {
		DateTime dtHour(record.dateTime);
		DateTime dtMin(record.dateTime);
		DateTime dtSec(record.dateTime);
		formatted = PmlTraceFormat("%s %02d:%02d:%02d 0x%x %s %s\n",
					   record.message,
					   dtHour.m_hour, dtMin.m_minute, dtSec.m_second,
					   record.threadId,
					   funcName.c_str(), baseName.c_str());
		break;
	}
	}

	LocalFile localFile;
	SharedPtr<File> file;
	int32_t err = 0;
	string fullPath = "" + m_filePath;
	file = LocalFile::Open(fullPath.c_str(), 0x203, 0, &err);
	if (err == 0) {
		int64_t fileSize = file->GetFileSize();
		file->Seek(fileSize, 0);
		file->Write(formatted.c_str(), formatted.size());
		file->Close();
	}
}

/* ---- PmlTrace ---- */

void PmlTrace::Init()
{
	{
		vector<string> tags;
		string level1("0");
		string level2("0");
		string pattern("");
		g_pmlTraceAppenders.push_back(
			new PmlTraceConsoleAppender("CON", tags, level1, level2, pattern));
	}
	{
		vector<string> tags;
		string level1("0");
		string level2("0");
		string pattern("");
		string filePath("");
		string openMode("w");
		g_pmlTraceAppenders.push_back(
			new PmlTraceFileAppender("FILE", tags, level1, level2, pattern,
						 filePath, openMode));
	}
	s_pmlTraceLock = new PmlTraceMutex();
	vector<SceInt32> emptyLevels;
	BeginReload(0, emptyLevels);
}

void PmlTrace::Term()
{
	EndReload();
	if (s_pmlTraceLock != NULL) {
		delete s_pmlTraceLock;
		s_pmlTraceLock = NULL;
	}
	for (vector<PmlTraceAppender *>::iterator it = g_pmlTraceAppenders.begin();
	     it != g_pmlTraceAppenders.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	g_pmlTraceAppenders.clear();
}

void PmlTrace::BeginReload(SceInt32 flags, const vector<SceInt32> &levels)
{
	s_pmlTraceReloadState = new PmlTraceReloadState(flags, levels);
	s_pmlTraceReloadLock.WriterUnlock();
}

__attribute__((noinline)) void PmlTrace::EndReload()
{
	s_pmlTraceReloadLock.WriterLock();
	if (s_pmlTraceReloadState != NULL) {
		delete s_pmlTraceReloadState;
		s_pmlTraceReloadState = NULL;
	}
}

PmlTrace::PmlTrace()
{
	Init();
}

PmlTrace::~PmlTrace()
{
	Term();
}
