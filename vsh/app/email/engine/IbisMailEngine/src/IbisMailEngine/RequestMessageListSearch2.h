#pragma once

#include "EventRequest.h"

class EmailMessage;
class EmailMessageStatus;
class EmailSearchCondition;
class SearchThread;
class SqliteDatabase;
class WorkerThread;

#define SEARCH_THREAD_COUNT 3
#define SEARCH_KEYWORD_SIZE 769

class RequestMessageListSearch2 : public EventRequest {
public:
	explicit RequestMessageListSearch2(int sequenceId);
	virtual ~RequestMessageListSearch2();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_accountId;
	int m_folderId;
	int m_searchFlags;

protected:
	RequestMessageListSearch2(int sequenceId, int startEventId, int eventId);

	void Init();
	void NotifyCancel();
	void NotifyError(int error);
	int ProcessMessage(int messageId);
	int SearchBodies();
	int LoadBodyParts();
	int ProcessMatched();
	int SearchHeaders();

	int m_matchCount;

public:
	char m_keyword[SEARCH_KEYWORD_SIZE];
	WorkerThread *m_worker;

protected:
	struct SearchThreadSlot {
		char name[30];
		SearchThread *thread;
	};

	EventListener *m_listener;
	int m_maxCount;
	SqliteDatabase *m_db;
	int m_progressEventId;
	int m_complete;
	SearchThreadSlot m_threads[SEARCH_THREAD_COUNT];

private:
	static int SearchCallback(int messageId, void *arg);

	int GetMessage(int messageId, EmailMessageStatus *status, EmailMessage *message);
	int CreateSearchThreads();
	int StartSearch(EmailSearchCondition *condition, bool *busy);
	void WaitSearchThreads();
	void DeleteSearchThreads();
};
