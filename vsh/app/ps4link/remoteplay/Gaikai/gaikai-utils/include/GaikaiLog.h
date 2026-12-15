#ifndef GAIKAI_UTILS_GAIKAI_LOG_H
#define GAIKAI_UTILS_GAIKAI_LOG_H

#include <stddef.h>
#include <fstream>
#include <string>

class GaikaiLog {
public:
	enum Category {
		CATEGORY_STREAM = 0,
		CATEGORY_RTMP = 1,
		CATEGORY_AMF = 2,
		CATEGORY_SOCKET = 3,
		CATEGORY_QUEUE = 4,
		CATEGORY_HTTP = 5,
		CATEGORY_CONNECTION = 6,
		CATEGORY_FEC = 7,
		CATEGORY_CLIENT = 8,
		CATEGORY_UI = 9,
		CATEGORY_PROFILER = 10,
		CATEGORY_H264 = 11,
		CATEGORY_SHAREDOBJ = 12,
		CATEGORY_SENKUSHA = 13,
		CATEGORY_CRYPTO = 14,
		CATEGORY_EVENT = 15,
		CATEGORY_UTIL = 16,
		CATEGORY_PIPE = 17,
		CATEGORY_COUNT = 18
	};

	GaikaiLog(const char *name, int level, bool toFile);
	~GaikaiLog();

	void error(const char *fmt, ...);
	void warn(const char *fmt, ...);
	void info(const char *fmt, ...);
	void debug(const char *fmt, ...);
	void trace(const char *fmt, ...);

	void setLevel(int level);
	void flush();
	void hexDump(const unsigned char *data, unsigned int size);
	void hexDumpRange(const unsigned char *start, const unsigned char *end);

	static void setLogCallback(void (*cb)(const char *, int, const char *, void *), void *userData);
	static void defaultLogCallback(const char *name, int level, const char *msg, std::ofstream *stream);
	static int getCategoryCount();
	static GaikaiLog *getLogger(const char *name);
	static GaikaiLog *getLogger(int category);
	static bool setLevelByName(const char *name, int level);
	static bool setLevelByIndex(int category, int level);

	int m_level;
	std::string m_name;
	std::ofstream *m_stream;
};

#endif
