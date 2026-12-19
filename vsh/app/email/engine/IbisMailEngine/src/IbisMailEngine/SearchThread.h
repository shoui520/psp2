#pragma once

#include "../Utility/Thread.h"

class EmailSearchCondition;
class PartFileStream;

#define SEARCH_STATE_IDLE 0
#define SEARCH_STATE_WAITING 1
#define SEARCH_STATE_SEARCHING 2
#define SEARCH_STATE_ERROR 3
#define SEARCH_STATE_FINISHED 4

typedef int (*SearchThreadCallback)(int messageId, void *arg);

class SearchThread : public IbisThread {
public:
	SearchThread(const char *name, SceSize stackSize, int priority, int cpuAffinityMask, int index);
	virtual ~SearchThread();

	virtual void Run();

	int Initialize(const char *keyword, int length, SearchThreadCallback callback, void *arg);
	int Search(EmailSearchCondition *condition);

	int m_state;

private:
	int SearchParts();

	SceUID m_eventFlag;
	unsigned int m_eventBits;
	SearchThreadCallback m_callback;
	void *m_callbackArg;

public:
	int m_error;

private:
	EmailSearchCondition *m_condition;
	PartFileStream *m_stream;
	int m_index;
	const char *m_name;
	char m_eventFlagName[30];
};
