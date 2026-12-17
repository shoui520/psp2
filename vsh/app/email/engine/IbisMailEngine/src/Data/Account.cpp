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

EmailAccount::EmailAccount(const EmailAccount *source)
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
	accountId = source->accountId;
	const StringBase *srcAccountName = source->accountName;
	accountName = new StringBase(srcAccountName);
	const StringBase *srcAddress = source->address;
	if (address) {
		delete address;
		address = NULL;
	}
	address = new StringBase(srcAddress);
	switch (source->authType) {
	case 1:
	case 2:
	case 3:
	case 4:
	case 5:
	case 6:
		authType = source->authType;
		break;
	default:
		authType = -1;
		break;
	}
	const StringBase *srcHostName = source->hostName;
	if (hostName) {
		delete hostName;
		hostName = NULL;
	}
	hostName = new StringBase(srcHostName);
	const StringBase *srcPrefix = source->imapPathPrefix;
	if (imapPathPrefix) {
		delete imapPathPrefix;
		imapPathPrefix = NULL;
	}
	imapPathPrefix = new StringBase(srcPrefix);
	leaveMessageFlag = source->leaveMessageFlag;
	const StringBase *srcName = source->name;
	if (name) {
		delete name;
		name = NULL;
	}
	name = new StringBase(srcName);
	const StringBase *srcPassword = source->password;
	if (password) {
		delete password;
		password = NULL;
	}
	password = new StringBase(srcPassword);
	port = source->port;
	primarySmtpId = source->primarySmtpId;
	switch (source->type) {
	case 0:
	case 1:
		type = source->type;
		break;
	default:
		type = -1;
		break;
	}
	unreadCount = source->unreadCount;
	const StringBase *srcUserId = source->userId;
	if (userId) {
		delete userId;
		userId = NULL;
	}
	userId = new StringBase(srcUserId);
	viewOrder = source->viewOrder;
	leaveMessageFlag = source->leaveMessageFlag;
	const StringBase *srcPrefix2 = source->imapPathPrefix;
	if (imapPathPrefix) {
		delete imapPathPrefix;
		imapPathPrefix = NULL;
	}
	imapPathPrefix = new StringBase(srcPrefix2);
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
