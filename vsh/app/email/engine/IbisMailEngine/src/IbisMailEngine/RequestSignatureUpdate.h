#pragma once

#include "EventRequest.h"
#include "../Utility/StringBase.h"

class SqliteDatabase;

class RequestSignatureUpdate : public EventRequest {
public:
	explicit RequestSignatureUpdate(int sequenceId);
	virtual ~RequestSignatureUpdate();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	void SetSignature(const char *signature)
	{
		if (m_signature) {
			delete m_signature;
			m_signature = NULL;
		}
		m_signature = new StringBase(signature, -1);
	}

	StringBase *m_signature;

private:
	int UpdateSignature(SqliteDatabase *db);
};
