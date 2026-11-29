/*
 * ScePmlTrace / ScePmlTraceReload: trace logging subsystem with console and
 * file appenders, level/tag/substring filters, and reload lock.
 */
#include "party_member_list_internal.h"

using namespace paf;
using namespace paf::common;
using namespace paf::datetime;
using namespace paf::thread;

static vector<PmlTraceAppender *> s_pmlTraceAppenders;
static PmlTraceLock *s_pmlTraceLock = NULL;
static PmlTraceReloadState *s_pmlTraceReloadState = NULL;
static RWLock s_pmlTraceReloadLock("ScePmlTraceReload", 0);

static inline string PmlExtractBaseName(const char *path)
{
	string full(path);
	size_t pos = full.rfind("\\", string::npos, sce_paf_strlen("\\"));
	if (pos == string::npos)
		pos = full.rfind("/", string::npos, sce_paf_strlen("/"));
	return full.substr(pos + 1, full.size());
}

static inline string PmlExtractFuncName(const char *func)
{
	string full(func);
	size_t pos = full.rfind(":", string::npos, sce_paf_strlen(":"));
	return full.substr(pos + 1, full.size());
}

string PmlTraceFormat(const char *fmt, ...)
{
	va_list args;
	char dummy[4];

	va_start(args, fmt);
	int len = sce_paf_vsnprintf(dummy, 0, fmt, args) + 1;
	char *buf = (char *)::operator new((size_t)len);
	if (buf != NULL) {
		for (size_t i = 0; i < (size_t)len; ++i)
			buf[i] = '\0';
	}
	sce_paf_vsnprintf(buf, (size_t)len, fmt, args);
	va_end(args);

	string result(buf);
	if (buf != NULL)
		::operator delete(buf);
	return result;
}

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

	string baseName = PmlExtractBaseName(record.fileName);
	string funcName = PmlExtractFuncName(record.funcName);

	if (record.formatType == 0 || record.formatType == 1)
		sce_paf_printf_dummy();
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
		int32_t err = 0;
		string fullPath = string("") + m_filePath;
		SharedPtr<File> file = LocalFile::Open(fullPath.c_str(), 0x603, 0, &err);
		if (err == 0)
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

	string baseName = PmlExtractBaseName(record.fileName);
	string funcName = PmlExtractFuncName(record.funcName);
	string formatted;

	if (record.formatType == 0) {
		DateTime dtHour(record.dateTime);
		DateTime dtMin(record.dateTime);
		DateTime dtSec(record.dateTime);
		formatted = PmlTraceFormat("%s %02d:%02d:%02d 0x%x %s %s\n",
					   record.message,
					   dtHour.m_hour, dtMin.m_minute, dtSec.m_second,
					   record.threadId,
					   funcName.c_str(), baseName.c_str());
	} else if (record.formatType == 1) {
		DateTime dtHour(record.dateTime);
		DateTime dtMin(record.dateTime);
		DateTime dtSec(record.dateTime);
		formatted = PmlTraceFormat("%02d:%02d:%02d 0x%x %s(%d): %s() %s",
					   dtHour.m_hour, dtMin.m_minute, dtSec.m_second,
					   record.threadId,
					   baseName.c_str(), record.line,
					   funcName.c_str(), record.message);
	}

	LocalFile localFile;
	int32_t err = 0;
	string fullPath = string("") + m_filePath;
	SharedPtr<File> file = LocalFile::Open(fullPath.c_str(), 0x203, 0, &err);
	if (err == 0) {
		int64_t fileSize = file->GetFileSize();
		file->Seek(fileSize, 0);
		file->Write(formatted.c_str(), formatted.size());
		file->Close();
	}
}

/* ---- PmlTraceReloadState ---- */

__attribute__((noinline)) PmlTraceReloadState::PmlTraceReloadState(SceInt32 flags, const vector<SceInt32> &levels)
	: m_flags(flags), m_levels(levels)
{
}

__attribute__((noinline)) PmlTraceReloadState::~PmlTraceReloadState()
{
}

/* ---- PmlTrace ---- */

void PmlTrace::Init()
{
	{
		vector<string> tags;
		string level1("0");
		string level2("0");
		string pattern("");
		s_pmlTraceAppenders.push_back(
			new PmlTraceConsoleAppender("CON", tags, level1, level2, pattern));
	}
	{
		vector<string> tags;
		string level1("0");
		string level2("0");
		string pattern("");
		string filePath("");
		string openMode("w");
		s_pmlTraceAppenders.push_back(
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
	for (vector<PmlTraceAppender *>::iterator it = s_pmlTraceAppenders.begin();
	     it != s_pmlTraceAppenders.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	s_pmlTraceAppenders.clear();
}

void PmlTrace::BeginReload(SceInt32 flags, const vector<SceInt32> &levels)
{
	s_pmlTraceReloadState = new PmlTraceReloadState(flags, levels);
	s_pmlTraceReloadLock.WriterUnlock();
}

void PmlTrace::EndReload()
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
