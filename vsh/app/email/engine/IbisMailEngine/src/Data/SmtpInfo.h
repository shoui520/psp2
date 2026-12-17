#pragma once

#include "../Utility/StringBase.h"

class EmailSmtpInfo : public IbisObject {
public:
	EmailSmtpInfo();
	virtual ~EmailSmtpInfo();

	int smtpId;
	StringBase *hostName;
	int port;
	StringBase *userId;
	StringBase *password;
	int useSSL;
	int authType;
};
