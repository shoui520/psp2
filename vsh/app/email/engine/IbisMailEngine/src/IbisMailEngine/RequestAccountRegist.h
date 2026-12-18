#pragma once

#include "EventRequest.h"
#include "../Utility/StringBase.h"

class SqliteDatabase;

class RequestAccountRegist : public EventRequest {
public:
	explicit RequestAccountRegist(int sequenceId);
	virtual ~RequestAccountRegist();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	void SetAccountName(const char *value)
	{
		if (m_accountName) {
			delete m_accountName;
			m_accountName = NULL;
		}
		m_accountName = new StringBase(value, -1);
	}

	void SetName(const char *value)
	{
		if (m_name) {
			delete m_name;
			m_name = NULL;
		}
		m_name = new StringBase(value, -1);
	}

	void SetAddress(const char *value)
	{
		if (m_address) {
			delete m_address;
			m_address = NULL;
		}
		m_address = new StringBase(value, -1);
	}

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

	int m_enable;
	int m_type;
	StringBase *m_accountName;
	StringBase *m_name;
	StringBase *m_address;
	StringBase *m_hostName;
	int m_port;
	StringBase *m_userId;
	StringBase *m_password;
	int m_useSSL;
	int m_authType;

private:
	int GetRegisteredAccountId(SqliteDatabase *db, int *outAccountId);
	int InsertAccount(SqliteDatabase *db);
	int ReserveDatabase(SqliteDatabase *db);
};
