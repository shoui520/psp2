/* The messages of a check: a list of them, which may be written to a file as well. */
#ifndef CHECKER_PUB_LOG_H
#define CHECKER_PUB_LOG_H

#include <stdint.h>
#include "pub_fs.h"

/* a message's level is the top byte of its code */
#define PUB_LEVEL(code)		((uint32_t)(code) >> 24)

enum {
	PUB_LEVEL_DEBUG = 0x00,
	PUB_LEVEL_INFO = 0x20,
	PUB_LEVEL_WARNING = 0x40,
	PUB_LEVEL_ERROR = 0x80,
	PUB_LEVEL_FATAL = 0xff
};

/* the messages of the tables in pub_messages.cpp that the code names */
enum {
	/* the tools' own */
	PUB_ERROR_INTERNAL = 0x80000802,
	/* a file that cannot be read, is of another format or has a wrong value */
	PUB_ERROR_FILE_READ = 0x80000810,
	PUB_ERROR_FILE_WRITE = 0x80000811,
	PUB_ERROR_FILE_FORMAT = 0x80000812,
	PUB_ERROR_FILE_CONTENT = 0x80000813,
	PUB_MSG_TITLE = 0x00000802,
	PUB_MSG_TEXT = 0x00000803,
	/* the checks' */
	PUB_ERROR_INITIALIZE = 0x80001001,
	PUB_ERROR_NOT_IMPLEMENTED = 0x80001002,
	PUB_ERROR_LOGIC = 0x80001003,
	PUB_ERROR_TOO_DEEP = 0x80001010,
	PUB_ERROR_PATH_TOO_LONG = 0x80001011,
	PUB_ERROR_NAME_TOO_LONG = 0x80001012,
	PUB_ERROR_CAPACITY = 0x80001013,
	PUB_ERROR_DIRECTORY_NAME = 0x80001014,
	PUB_ERROR_FILE_NAME = 0x80001015,
	PUB_ERROR_FILE_TOO_LARGE = 0x80001016,
	PUB_ERROR_NO_FILE = 0x80001020,
	PUB_ERROR_NO_DIRECTORY = 0x80001021,
	PUB_ERROR_MUST_NOT_EXIST = 0x80001022,
	PUB_ERROR_NAME_IS_FILE = 0x80001023,
	PUB_ERROR_NAME_IS_DIRECTORY = 0x80001024,
	PUB_ERROR_NO_TROPHY = 0x80001040,
	PUB_ERROR_TROPHY_DIRECTORY = 0x80001041,
	PUB_WARNING_FILE_NOT_CHECKED = 0x40001001,
	PUB_WARNING_DIRECTORY_NOT_CHECKED = 0x40001002,
	PUB_WARNING_TWO_TROPHIES = 0x40001003,
	PUB_WARNING_TOO_MANY_ENTRIES = 0x40001010,
	PUB_WARNING_CAPACITY = 0x40001011,
	PUB_MSG_CHECK = 0x00001001,
	PUB_MSG_CHECK_START = 0x00001002,
	PUB_MSG_CHECK_END = 0x00001003,
	PUB_MSG_SYSTEM_START = 0x00001004,
	PUB_MSG_SYSTEM_END = 0x00001005,
	PUB_MSG_TARGET_START = 0x00001006,
	PUB_MSG_TARGET_END = 0x00001007,
	PUB_MSG_LOGS_START = 0x00001008,
	PUB_MSG_LOGS_END = 0x00001009,
	PUB_MSG_RESULT_START = 0x0000100a,
	PUB_MSG_RESULT_END = 0x0000100b,
	PUB_MSG_CAPACITY_START = 0x0000100c,
	PUB_MSG_CAPACITY_END = 0x0000100d,
	PUB_MSG_LOG_START = 0x0000100e,
	PUB_MSG_LOG_END = 0x0000100f,
	PUB_MSG_LOG_ITEM = 0x00001010,
	PUB_ERROR_PARAM = 0x80001100,
	PUB_WARNING_PARAM = 0x40001100,
	PUB_INFO_PARAM = 0x20001100,
	PUB_MSG_PARAM = 0x00001100,
	PUB_ERROR_CONTENT = 0x80001101,
	PUB_WARNING_CONTENT = 0x40001101,
	PUB_INFO_CONTENT = 0x20001101,
	PUB_MSG_CONTENT = 0x00001101,
	/* the tasks' */
	PUB_WARNING_ABORTED = 0x40008002
};

struct PubMessage {
	uint32_t code;
	const char *format;
	const char *cause;
	const char *remedy;
};

/* a code's message; NULL when it has none */
const PubMessage *PubFindMessage(uint32_t code);

class CLogMessage {
public:
	/* how a message is written: as it is, for a log file or a console, or in XML */
	enum Style {
		STYLE_PLAIN = 0,
		STYLE_FILE_CRLF = 1,
		STYLE_CONSOLE_CRLF = 2,
		STYLE_FILE = 3,
		STYLE_CONSOLE = 4,
		STYLE_XML = 5
	};

	enum ArgumentType {
		ARGUMENT_NONE = 0,
		ARGUMENT_NUMBER = 1,
		ARGUMENT_STRING = 2
	};

	struct Argument {
		Argument() : type(ARGUMENT_NONE), number(0)
		{
		}

		int type;
		union {
			int number;
			char *string;
		};
	};

	CLogMessage(uint32_t code, int first, int second);
	CLogMessage(uint32_t code, int first, const char *second);
	CLogMessage(uint32_t code, const char *first, int second, int third);
	CLogMessage(uint32_t code, const char *first, const char *second, int third);
	CLogMessage(uint32_t code, const char *first, const char *second, const char *third);
	virtual ~CLogMessage();

	int format(char *text, int size);
	/* the length of the text or -1 */
	int write(int style, char *text, int size);

	uint32_t m_code;
	Argument m_arguments[3];
};

class CLog {
public:
	CLog();
	virtual ~CLog();

	/* takes the message; the most severe code that came of it */
	virtual uint32_t put(CLogMessage *message);

	uint32_t put(uint32_t code, int first, int second);
	uint32_t put(uint32_t code, int first, const char *second);
	uint32_t put(uint32_t code, const char *first, int second, int third);
	uint32_t put(uint32_t code, const char *first, const char *second, int third);
	uint32_t put(uint32_t code, const char *first, const char *second, const char *third);

	CLogMessage *pop()
	{
		CLogMessage *message = NULL;
		Node *node = m_messages;

		if (node != NULL) {
			message = node->m_message;
			m_messages = node->m_next;
			delete node;
		}
		return message;
	}

	struct Node {
		Node *m_next;
		CLogMessage *m_message;
	};

	Node *m_messages;
	bool m_hasError;
	bool m_hasWarning;
	bool m_aborted;
};

class CFileLog : public CLog {
public:
	CFileLog();
	virtual ~CFileLog();

	using CLog::put;
	virtual uint32_t put(CLogMessage *message);

	int flush();
	/* the file to write to, which can be given once */
	void setPath(const char *path);
	int write(const char *text, int size);

	char *m_buffer;
	int m_used;
	char *m_line;
	char *m_path;
	CFile *m_file;
	bool m_failed;
};

#endif
