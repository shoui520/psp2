#pragma once

#include "EventRequest.h"
#include "../Utility/StringBase.h"

class SqliteDatabase;

class RequestSmtpRegist : public EventRequest {
public:
	explicit RequestSmtpRegist(int sequenceId);
	virtual ~RequestSmtpRegist();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	void SetHostName(const char *value)
	{
		if (m_hostName) {
			delete m_hostName;
			m_hostName = NULL;
		}
		m_hostName = new StringBase(value, -1);
	}

	void SetUserId(const char *value)
	{
		if (m_userId) {
			delete m_userId;
			m_userId = NULL;
		}
		m_userId = new StringBase(value, -1);
	}

	void SetPassword(const char *value)
	{
		if (m_password) {
			delete m_password;
			m_password = NULL;
		}
		m_password = new StringBase(value, -1);
	}

	StringBase *m_hostName;
	int m_port;
	StringBase *m_userId;
	StringBase *m_password;
	int m_useSSL;
	int m_authType;
	int m_accountId;

private:
	int UpdatePrimarySmtp(SqliteDatabase *db, int smtpId);
	int InsertSmtp(SqliteDatabase *db, int *outSmtpId);
};
