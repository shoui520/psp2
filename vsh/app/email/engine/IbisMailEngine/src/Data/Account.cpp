#include "Account.h"
#include <stddef.h>

EmailAccount::EmailAccount()
	: accountId(0)
	, enable(1)
	, type(0)
	, accountName(NULL)
	, name(NULL)
	, address(NULL)
	, hostName(NULL)
	, port(0)
	, userId(NULL)
	, password(NULL)
	, useSSL(0)
	, authType(5)
	, viewOrder(0)
	, unreadCount(0)
	, primarySmtpId(0)
	, leaveMessageFlag(0)
	, imapPathPrefix(NULL)
{
}

EmailAccount::~EmailAccount()
{
	if (accountName) {
		delete accountName;
		accountName = NULL;
	}
	if (name) {
		delete name;
		name = NULL;
	}
	if (address) {
		delete address;
		address = NULL;
	}
	if (hostName) {
		delete hostName;
		hostName = NULL;
	}
	if (userId) {
		delete userId;
		userId = NULL;
	}
	if (password) {
		delete password;
		password = NULL;
	}
	if (imapPathPrefix) {
		delete imapPathPrefix;
		imapPathPrefix = NULL;
	}
}
