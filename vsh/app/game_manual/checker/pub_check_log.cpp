#include <std/stdio.h>
#include "pub_check_log.h"

CCheckLog::CCheckLog(int maxNum, int maxLength, int minLevel)
	: m_maxNum(maxNum), m_maxLength(maxLength), m_minLevel(minLevel)
{
}

void CCheckLog::clear()
{
	for (int i = 0; i < (int)m_items.size(); i++) {
		delete[] m_items[i].m_text;
		m_items[i].m_text = NULL;
	}
	m_items.clear();
}

CCheckLog::~CCheckLog()
{
	for (int i = 0; i < (int)m_items.size(); i++) {
		delete[] m_items[i].m_text;
		m_items[i].m_text = NULL;
	}
}

/* the last text makes way for one that is more severe than all */
inline void CCheckLog::replaceLast(int level, char *text)
{
	int highest = 0;

	for (int i = 0; i < m_maxNum - 1; i++) {
		if (highest < m_items[i].m_level)
			highest = m_items[i].m_level;
	}
	if (highest < level) {
		delete[] m_items[m_maxNum - 2].m_text;
		m_items[m_maxNum - 2] = Item(level, text);
	}
}

inline void CCheckLog::add(int level, char *text)
{
	int num = m_items.size();

	if (level < m_minLevel) {
		delete[] text;
		return;
	}
	if (m_maxNum < 0 || num <= m_maxNum - 2) {
		m_items.push_back(Item(level, text));
	} else if (num == m_maxNum - 1) {
		replaceLast(level, text);

		char *last = new char[m_maxLength + 1];
		sce_paf_snprintf(last, m_maxLength, "Reached the maximum number of logs.");
		last[m_maxLength] = 0;
		m_items.push_back(Item(CHECK_LOG_WARNING, last));
	} else if (num == m_maxNum) {
		replaceLast(level, text);
	}
}

void CCheckLog::put(int level, const char *format, int first, int second)
{
	char *text = new char[m_maxLength + 1];

	sce_paf_snprintf(text, m_maxLength, format, first, second, 0);
	text[m_maxLength] = 0;
	add(level, text);
}

void CCheckLog::put(int level, const char *format, int first, const char *second)
{
	char *text = new char[m_maxLength + 1];

	sce_paf_snprintf(text, m_maxLength, format, first, second, 0);
	text[m_maxLength] = 0;
	add(level, text);
}

void CCheckLog::put(int level, const char *format, uint32_t first, int second)
{
	char *text = new char[m_maxLength + 1];

	sce_paf_snprintf(text, m_maxLength, format, first, second, 0);
	text[m_maxLength] = 0;
	add(level, text);
}

void CCheckLog::put(int level, const char *format, uint32_t first, const char *second)
{
	char *text = new char[m_maxLength + 1];

	sce_paf_snprintf(text, m_maxLength, format, first, second, 0);
	text[m_maxLength] = 0;
	add(level, text);
}

void CCheckLog::put(int level, const char *format, const char *first, int second, int third)
{
	char *text = new char[m_maxLength + 1];

	sce_paf_snprintf(text, m_maxLength, format, first, second, third);
	text[m_maxLength] = 0;
	add(level, text);
}

void CCheckLog::put(int level, const char *format, const char *first, int second, const char *third)
{
	char *text = new char[m_maxLength + 1];

	sce_paf_snprintf(text, m_maxLength, format, first, second, third);
	text[m_maxLength] = 0;
	add(level, text);
}

void CCheckLog::put(int level, const char *format, const char *first, uint32_t second, int third)
{
	char *text = new char[m_maxLength + 1];

	sce_paf_snprintf(text, m_maxLength, format, first, second, third);
	text[m_maxLength] = 0;
	add(level, text);
}

void CCheckLog::put(int level, const char *format, const char *first, uint32_t second,
		    uint32_t third)
{
	char *text = new char[m_maxLength + 1];

	sce_paf_snprintf(text, m_maxLength, format, first, second, third);
	text[m_maxLength] = 0;
	add(level, text);
}

void CCheckLog::put(int level, const char *format, const char *first, uint32_t second,
		    const char *third)
{
	char *text = new char[m_maxLength + 1];

	sce_paf_snprintf(text, m_maxLength, format, first, second, third);
	text[m_maxLength] = 0;
	add(level, text);
}

void CCheckLog::put(int level, const char *format, const char *first, const char *second, int third)
{
	char *text = new char[m_maxLength + 1];

	sce_paf_snprintf(text, m_maxLength, format, first, second, third);
	text[m_maxLength] = 0;
	add(level, text);
}

void CCheckLog::put(int level, const char *format, const char *first, const char *second,
		    uint32_t third)
{
	char *text = new char[m_maxLength + 1];

	sce_paf_snprintf(text, m_maxLength, format, first, second, third);
	text[m_maxLength] = 0;
	add(level, text);
}

void CCheckLog::put(int level, const char *format, const char *first, const char *second,
		    const char *third)
{
	char *text = new char[m_maxLength + 1];

	sce_paf_snprintf(text, m_maxLength, format, first, second, third);
	text[m_maxLength] = 0;
	add(level, text);
}
