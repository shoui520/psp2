#pragma once

#include "EventRequest.h"

class EmailSmtpInfo;
class SqliteDatabase;

class RequestSmtpInfo : public EventRequest {
public:
	explicit RequestSmtpInfo(int sequenceId);
	virtual ~RequestSmtpInfo();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_smtpId;

private:
	int GetSmtpInfo(SqliteDatabase *db, EmailSmtpInfo *smtpInfo);
};
