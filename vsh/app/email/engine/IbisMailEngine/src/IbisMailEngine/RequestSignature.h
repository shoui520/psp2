#pragma once

#include "EventRequest.h"

class SqliteDatabase;
class StringBase;

class RequestSignature : public EventRequest {
public:
	explicit RequestSignature(int sequenceId);
	virtual ~RequestSignature();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	StringBase *m_signature;

private:
	int GetSignature(SqliteDatabase *db, StringBase **outSignature);
};
