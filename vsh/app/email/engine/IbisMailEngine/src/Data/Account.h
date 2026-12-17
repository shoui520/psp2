#pragma once

#include "../Utility/Object.h"

class EmailAccount : public IbisObject {
public:
	EmailAccount();
	virtual ~EmailAccount();

	int accountId;
	int enable;
	int type;
	IbisObject *accountName;
	IbisObject *name;
	IbisObject *address;
	IbisObject *hostName;
	int port;
	IbisObject *userId;
	IbisObject *password;
	int useSSL;
	int authType;
	int viewOrder;
	int unreadCount;
	int primarySmtpId;
	int leaveMessageFlag;
	IbisObject *imapPathPrefix;
};
