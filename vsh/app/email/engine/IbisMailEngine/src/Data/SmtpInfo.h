#pragma once

#include "../Utility/StringBase.h"
#include <stddef.h>

class EmailSmtpInfo : public IbisObject {
public:
	EmailSmtpInfo();
	virtual ~EmailSmtpInfo();

	void SetHostName(const char *value)
	{
		if (hostName) {
			delete hostName;
			hostName = NULL;
		}
		hostName = new StringBase(value, -1);
	}
	void SetUserId(const char *value)
	{
		if (userId) {
			delete userId;
			userId = NULL;
		}
		userId = new StringBase(value, -1);
	}
	void SetPassword(const char *value)
	{
		if (password) {
			delete password;
			password = NULL;
		}
		password = new StringBase(value, -1);
	}

	int smtpId;
	StringBase *hostName;
	int port;
	StringBase *userId;
	StringBase *password;
	int useSSL;
	int authType;
};
