#include "EmailConsoleInfo.h"
#include <std/new>

extern "C" int SceEmailEngine_C98F6B4A(void *stats)
{
	return static_cast<EmailConsoleInfo *>(stats)->kind;
}

extern "C" int *SceEmailEngine_4E62EF1C(void *stats)
{
	return static_cast<EmailConsoleInfo *>(stats)->values;
}

EmailConsoleInfo::EmailConsoleInfo() : pending(false), kind(None), values(NULL)
{
}

EmailConsoleInfo::~EmailConsoleInfo()
{
	if (values) {
		::operator delete(values);
		values = NULL;
	}
}

void EmailConsoleInfo::AddCounter(int count)
{
	if (!values) {
		values = new int(count);
		kind = SingleCounter;
	} else {
		*values += count;
	}
}

void EmailConsoleInfo::AddMessageCounters(int first, int second, int third)
{
	if (!values) {
		int *counts = static_cast<int *>(::operator new(3 * sizeof(int)));
		if (counts) {
			counts[0] = first;
			counts[1] = second;
			counts[2] = third;
		}
		values = counts;
		kind = MessageCounters;
	} else {
		values[0] += first;
		values[1] += second;
		values[2] += third;
	}
}

void EmailConsoleInfo::AddAccountCounts(int protocolOne, int protocolZero, int gmail, int yahoo)
{
	if (!values) {
		int *counts = static_cast<int *>(::operator new(4 * sizeof(int)));
		if (counts) {
			counts[0] = protocolOne;
			counts[1] = protocolZero;
			counts[2] = gmail;
			counts[3] = yahoo;
		}
		values = counts;
		kind = AccountCounts;
	} else {
		values[0] += protocolOne;
		values[1] += protocolZero;
		values[2] += gmail;
		values[3] += yahoo;
	}
}

void EmailConsoleInfo::SetAutoFetch(int setting)
{
	static const int minutes[] = { 0, 15, 30, 60 };

	if (setting < 0 || setting > 3)
		return;
	int interval = minutes[setting];
	if (!values) {
		values = new int(interval);
		kind = AutoFetch;
	} else {
		*values = interval;
	}
}
