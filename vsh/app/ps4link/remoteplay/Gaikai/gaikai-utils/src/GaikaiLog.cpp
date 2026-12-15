#include "GaikaiLog.h"

#include <stdio.h>
#include <string.h>
#include <sstream>

static void (*s_logCallback)(const char *, int, const char *, void *) = NULL;
static void *s_logUserData = NULL;

static const char *s_categoryNames[GaikaiLog::CATEGORY_COUNT] = {
	"Stream",
	"RTMP",
	"AMF",
	"Socket",
	"Queue",
	"Http",
	"Connection",
	"FEC",
	"Client",
	"UI",
	"Profiler",
	"H264",
	"SharedObj",
	"Senkusha",
	"Crypto",
	"Event",
	"Util",
	"Pipe"
};

static GaikaiLog s_loggers[GaikaiLog::CATEGORY_COUNT] = {
	GaikaiLog(s_categoryNames[0], 2, false),
	GaikaiLog(s_categoryNames[1], 2, false),
	GaikaiLog(s_categoryNames[2], 2, false),
	GaikaiLog(s_categoryNames[3], 2, false),
	GaikaiLog(s_categoryNames[4], 2, false),
	GaikaiLog(s_categoryNames[5], 2, false),
	GaikaiLog(s_categoryNames[6], 2, false),
	GaikaiLog(s_categoryNames[7], 2, false),
	GaikaiLog(s_categoryNames[8], 2, false),
	GaikaiLog(s_categoryNames[9], 2, false),
	GaikaiLog(s_categoryNames[10], 5, false),
	GaikaiLog(s_categoryNames[11], 2, false),
	GaikaiLog(s_categoryNames[12], 2, false),
	GaikaiLog(s_categoryNames[13], 2, false),
	GaikaiLog(s_categoryNames[14], 2, false),
	GaikaiLog(s_categoryNames[15], 2, false),
	GaikaiLog(s_categoryNames[16], 2, false),
	GaikaiLog(s_categoryNames[17], 2, false)
};

GaikaiLog::GaikaiLog(const char *name, int level, bool toFile)
	: m_level(level)
	, m_name(name)
	, m_stream(NULL)
{
	if (toFile) {
		m_stream = new std::ofstream();
		std::stringstream ss;
		ss << name << ".log";
		m_stream->open(ss.str().c_str());
	}
}

GaikaiLog::~GaikaiLog()
{
	if (m_stream != NULL && m_stream->is_open()) {
		m_stream->close();
		delete m_stream;
		m_stream = NULL;
	}
}

void GaikaiLog::error(const char *fmt, ...)
{
	(void)fmt;
}

void GaikaiLog::warn(const char *fmt, ...)
{
	(void)fmt;
}

void GaikaiLog::info(const char *fmt, ...)
{
	(void)fmt;
}

void GaikaiLog::debug(const char *fmt, ...)
{
	(void)fmt;
}

void GaikaiLog::trace(const char *fmt, ...)
{
	(void)fmt;
}

void GaikaiLog::setLevel(int level)
{
	m_level = level;
}

void GaikaiLog::flush()
{
}

void GaikaiLog::hexDump(const unsigned char *data, unsigned int size)
{
	std::string out;
	if (size <= 1) {
		return;
	}
	char buf[8];
	unsigned int offset = 0;
	unsigned int lastPos = 0;
	do {
		for (unsigned int i = 0; i < 16; ++i) {
			if (i == 8) {
				out += " ";
			}
			if (offset + i >= size) {
				out += "  ";
			} else {
				snprintf(buf, 5, "%02X", data[i]);
				out += buf;
			}
			out += " ";
		}
		out += " ";
		for (unsigned int j = 0; j < 16; ++j) {
			lastPos = offset + j;
			if (j == 8) {
				out += "  ";
			}
			if (offset + j >= size) {
				break;
			}
			unsigned char c = data[j];
			if (c <= 0x20 || c >= 0x7f) {
				out += ".";
			} else {
				snprintf(buf, 5, "%c", c);
				out += buf;
			}
		}
		out += "\n";
		offset += 16;
		data += 16;
	} while (lastPos + 1 < size);
}

void GaikaiLog::hexDumpRange(const unsigned char *start, const unsigned char *end)
{
	if (end < start) {
		hexDump(end, (unsigned int)(start - end + 1));
	} else {
		hexDump(start, (unsigned int)(end - start + 1));
	}
}

void GaikaiLog::setLogCallback(void (*cb)(const char *, int, const char *, void *), void *userData)
{
	s_logCallback = cb;
	s_logUserData = userData;
}

void GaikaiLog::defaultLogCallback(const char *name, int level, const char *msg, std::ofstream *stream)
{
	(void)level;
	if (stream != NULL && stream->is_open()) {
		*stream << "GKLog[" << name << "] - " << msg << std::endl;
	}
	printf("GKLOG[%s] - %s\n", name, msg);
}

int GaikaiLog::getCategoryCount()
{
	return CATEGORY_COUNT;
}

GaikaiLog *GaikaiLog::getLogger(const char *name)
{
	for (unsigned int i = 0; i < CATEGORY_COUNT; ++i) {
		if (strcmp(s_categoryNames[i], name) == 0) {
			return &s_loggers[i];
		}
	}
	return NULL;
}

GaikaiLog *GaikaiLog::getLogger(int category)
{
	if (category >= CATEGORY_COUNT) {
		return NULL;
	}
	return &s_loggers[category];
}

bool GaikaiLog::setLevelByName(const char *name, int level)
{
	GaikaiLog *logger = getLogger(name);
	if (logger == NULL) {
		return false;
	}
	logger->setLevel(level);
	return true;
}

bool GaikaiLog::setLevelByIndex(int category, int level)
{
	if (category >= CATEGORY_COUNT) {
		return false;
	}
	s_loggers[category].setLevel(level);
	return true;
}
