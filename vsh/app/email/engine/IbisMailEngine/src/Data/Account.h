#pragma once

#include "../Utility/StringBase.h"
#include <stddef.h>

class EmailAccount : public IbisObject {
public:
	EmailAccount();
	explicit EmailAccount(const EmailAccount *source);
	virtual ~EmailAccount();

	void SetAccountName(const char *value)
	{
		if (accountName) {
			delete accountName;
			accountName = NULL;
		}
		accountName = new StringBase(value, -1);
	}
	void SetName(const char *value)
	{
		if (name) {
			delete name;
			name = NULL;
		}
		name = new StringBase(value, -1);
	}
	void SetAddress(const char *value)
	{
		if (address) {
			delete address;
			address = NULL;
		}
		address = new StringBase(value, -1);
	}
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
	void SetImapPathPrefix(const char *value)
	{
		if (imapPathPrefix) {
			delete imapPathPrefix;
			imapPathPrefix = NULL;
		}
		imapPathPrefix = new StringBase(value, -1);
	}

	void SetAccountName(const StringBase *value)
	{
		if (accountName) {
			delete accountName;
			accountName = NULL;
		}
		accountName = new StringBase(value);
	}
	void SetName(const StringBase *value)
	{
		if (name) {
			delete name;
			name = NULL;
		}
		name = new StringBase(value);
	}
	void SetAddress(const StringBase *value)
	{
		if (address) {
			delete address;
			address = NULL;
		}
		address = new StringBase(value);
	}
	void SetHostName(const StringBase *value)
	{
		if (hostName) {
			delete hostName;
			hostName = NULL;
		}
		hostName = new StringBase(value);
	}
	void SetUserId(const StringBase *value)
	{
		if (userId) {
			delete userId;
			userId = NULL;
		}
		userId = new StringBase(value);
	}
	void SetPassword(const StringBase *value)
	{
		if (password) {
			delete password;
			password = NULL;
		}
		password = new StringBase(value);
	}
	void SetImapPathPrefix(const StringBase *value)
	{
		if (imapPathPrefix) {
			delete imapPathPrefix;
			imapPathPrefix = NULL;
		}
		imapPathPrefix = new StringBase(value);
	}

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
