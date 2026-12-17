#pragma once

#include "../Utility/Object.h"
#include <scetypes.h>

class UpdateDateResult : public IbisObject {
public:
	explicit UpdateDateResult(SceDateTime *date);
	virtual ~UpdateDateResult();
	SceDateTime *GetDate() const;

private:
	SceDateTime *m_date;
};

class MessageBufferIDList : public IbisObject {
public:
	MessageBufferIDList(int *ids, int count);
	virtual ~MessageBufferIDList();
	int *GetIDs() const;
	int GetCount() const;

private:
	int *m_ids;
	int m_count;
};

class MessageListInitResult : public IbisObject {
public:
	MessageListInitResult();
	virtual ~MessageListInitResult();
	int GetCount() const;
	void SetCount(int count);
	int GetListID() const;
	void SetListID(int id);

private:
	int m_count;
	int m_listId;
};
