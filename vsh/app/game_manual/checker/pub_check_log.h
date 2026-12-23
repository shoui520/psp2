/* The messages of one file's check: a limited number of texts of a limited length. */
#ifndef CHECKER_PUB_CHECK_LOG_H
#define CHECKER_PUB_CHECK_LOG_H

#include <stdint.h>
#include <std/vector>

enum {
	CHECK_LOG_INFO = 0,
	CHECK_LOG_NOTICE = 1,
	CHECK_LOG_WARNING = 3,
	CHECK_LOG_ERROR = 4
};

class CCheckLog {
public:
	struct Item {
		Item(int level, char *text) : m_level(level), m_text(text)
		{
		}

		int m_level;
		char *m_text;
	};

	/* no limit of the number when it is negative; levels below the lowest are left out */
	CCheckLog(int maxNum, int maxLength, int minLevel);
	virtual ~CCheckLog();

	void clear();

	void put(int level, const char *format, int first = 0, int second = 0);
	void put(int level, const char *format, int first, const char *second);
	void put(int level, const char *format, uint32_t first, int second = 0);
	void put(int level, const char *format, uint32_t first, const char *second);
	void put(int level, const char *format, const char *first, int second = 0, int third = 0);
	void put(int level, const char *format, const char *first, int second, const char *third);
	void put(int level, const char *format, const char *first, uint32_t second, int third = 0);
	void put(int level, const char *format, const char *first, uint32_t second, uint32_t third);
	void put(int level, const char *format, const char *first, uint32_t second,
		 const char *third);
	void put(int level, const char *format, const char *first, const char *second,
		 int third = 0);
	void put(int level, const char *format, const char *first, const char *second,
		 uint32_t third);
	void put(int level, const char *format, const char *first, const char *second,
		 const char *third);

	int m_maxNum;
	int m_maxLength;
	int m_minLevel;
	paf::vector<Item> m_items;

private:
	void add(int level, char *text);
	void replaceLast(int level, char *text);
};

#endif
