#include "SmtpInfo.h"
#include <stddef.h>

EmailSmtpInfo::EmailSmtpInfo()
	: hostName(NULL)
	, port(0)
	, userId(NULL)
	, password(NULL)
	, useSSL(0)
	, authType(5)
{
}

EmailSmtpInfo::~EmailSmtpInfo()
{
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
}
