#pragma once

#include "../Utility/StringBase.h"

class EmailAccount : public IbisObject {
public:
	EmailAccount();
	explicit EmailAccount(const EmailAccount *source);
	virtual ~EmailAccount();

	int accountId;
	int enable;
	int type;
	StringBase *accountName;
	StringBase *name;
	StringBase *address;
	StringBase *hostName;
	int port;
	StringBase *userId;
	StringBase *password;
	int useSSL;
	int authType;
	int viewOrder;
	int unreadCount;
	int primarySmtpId;
	int leaveMessageFlag;
	StringBase *imapPathPrefix;
};
