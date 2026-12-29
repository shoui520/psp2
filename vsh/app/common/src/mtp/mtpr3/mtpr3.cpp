/*
 * mtpr3.cpp: SceMtpr3 user module (host account & MTP system-setting XML API).
 * Sony path: vsh/app/common/src/mtp/mtpr3
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>

#include "../../bXCe/bxce_internal.h"
#include "../../mtp_client/mtp_client_lib.h"

#define MTPR3_ERROR_INVALID_ARGUMENT		((int)0x80106001)
#define MTPR3_ERROR_TIMEOUT			((int)0x80106002)
#define MTPR3_ERROR_UNSUPPORTED_HOST		((int)0x80106003)
#define MTPR3_ERROR_BUSY			((int)0x80106004)
#define MTPR3_ERROR_NO_MEMORY			12

#define MTPR3_MTP_ERROR_PROTOCOL_ABORT		((int)0x80540004)
#define MTPR3_MTP_ERROR_AUTH_FAILED		((int)0x80540023)
#define MTPR3_MTP_ERROR_NP_ACCOUNT_ERROR	((int)0x80540033)

#define MTPR3_POLL_TIMEOUT_US			3000000ULL	/* 0x2DC6C0 */
#define MTPR3_POLL_INTERVAL_US			10000u
#define MTPR3_XML_BUFFER_SIZE			0x2000u

#define MTPR3_IF_TYPE_TCPIP			2

#define MTPR3_HOST_KIND_PS3			1
#define MTPR3_HOST_KIND_PC			2

#define MTPR3_ACCOUNT_STATUS_ONLINE		1
#define MTPR3_ACCOUNT_STATUS_OFFLINE		2
#define MTPR3_ACCOUNT_STATUS_NONE		3

#define MTPR3_SAX_PATH_MAX			256

extern "C" {
void *__dso_handle;
}

struct Mtpr3HostAccountXmlInfo {
	SceInt32 status;
	char userName[64];
	char signInId[128];
	SceInt8 accountId[8];
	char countryCode[16];
	char langCode[16];
	SceInt16 birthYear;
	SceInt8 birthMonth;
	SceInt8 birthDay;
};

struct Mtpr3AccountCredential {
	char signInId[65];
	char passwd[31];
};

struct Mtpr3NpAccountResult {
	SceInt8 accountId[8];
	char countryCode[16];
	char langCode[16];
	SceInt16 birthYear;
	SceInt8 birthMonth;
	SceInt8 birthDay;
};

static Mtpr3HostAccountXmlInfo *s_saxTargetAccount = NULL;
static bool *s_saxFoundUserName = NULL;
static bool *s_saxFoundOnlineUser = NULL;
static signed char s_saxPathLength = 0;
static MtpClient s_mtpClient;
static char s_escapedSignInId[385];
static char s_escapedPasswd[181];
static char s_saxPathBuffer[MTPR3_SAX_PATH_MAX + 2];

class Mtpr3AccountSaxHandler : public bXCe::Sax::DocumentHandler {
public:
	__attribute__((noinline))
	Mtpr3AccountSaxHandler(Mtpr3HostAccountXmlInfo *target, bool *foundUser, bool *foundOnline);
	virtual ~Mtpr3AccountSaxHandler() {}

	virtual int startDocument(void *userData);
	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList);
	virtual int characters(void *userData, const char *ch, int length);
	virtual int endElement(void *userData, const char *name, int length);
	virtual int endDocument(void *userData);
	virtual int skippedText(void *userData, int tokenType, const char *text, int length);
	virtual int entityData(void *userData, int entityType, const char *name, int length);
	virtual void fatalError(void *userData, int errCode);
};

int Mtpr3AccountSaxHandler::startDocument(void *userData)
{
	(void)userData;
	SceSize curLen = sce_paf_strlen(s_saxPathBuffer);
	sce_paf_strncat(s_saxPathBuffer, "/", (MTPR3_SAX_PATH_MAX + 1) - curLen);
	s_saxPathLength = 1;
	return 0;
}

int Mtpr3AccountSaxHandler::startElement(void *userData, const char *name, int length,
					 const bXCe::AttributeList *attrList)
{
	(void)userData;
	if (s_saxPathLength + length > MTPR3_SAX_PATH_MAX)
		return 0;

	sce_paf_strncat(s_saxPathBuffer, name, static_cast<SceSize>(length));
	sce_paf_strncat(s_saxPathBuffer, "/", 1);
	s_saxPathLength = static_cast<signed char>(s_saxPathLength + length + 1);

	if (sce_paf_strcmp(s_saxPathBuffer, "/settingInfo/accounts/npAccount/") != 0 ||
	    *s_saxFoundOnlineUser) {
		for (int i = 0; i < attrList->getLength(); ++i)
			(void)attrList->getAttribute(i);
		return 0;
	}

	for (int i = 0; i < attrList->getLength(); ++i) {
		const bXCe::Attr *attr =
			reinterpret_cast<const bXCe::Attr *>(attrList->getAttribute(i));
		const char *attrName = attr->getName();
		const char *attrValue = attr->getValue();

		if (sce_paf_strcmp(attrName, "userName") == 0) {
			sce_paf_strncpy(s_saxTargetAccount->userName, attrValue, 63);
			*s_saxFoundUserName = true;
		} else if (sce_paf_strcmp(attrName, "signInId") == 0) {
			sce_paf_strncpy(s_saxTargetAccount->signInId, attrValue, 127);
		} else if (sce_paf_strcmp(attrName, "accountId") == 0) {
			char hexAccount[20];
			sce_paf_strncpy(hexAccount, attrValue, 17);
			SceUInt64 parsedId =
				static_cast<SceUInt64>(sce_paf_strtoll(hexAccount, NULL, 16));
			for (int k = 0; k < 8; ++k) {
				s_saxTargetAccount->accountId[k] =
					static_cast<SceInt8>(parsedId & 0xFFu);
				parsedId >>= 8;
			}
		} else if (sce_paf_strcmp(attrName, "countryCode") == 0) {
			sce_paf_strncpy(s_saxTargetAccount->countryCode, attrValue, 15);
		} else if (sce_paf_strcmp(attrName, "langCode") == 0) {
			sce_paf_strncpy(s_saxTargetAccount->langCode, attrValue, 15);
		} else if (sce_paf_strcmp(attrName, "birthday") == 0) {
			char birthdayText[16];
			sce_paf_strncpy(birthdayText, attrValue, sizeof(birthdayText));
			SceUInt32 packedDate =
				static_cast<SceUInt32>(sce_paf_atoi(birthdayText));
			s_saxTargetAccount->birthYear =
				static_cast<SceInt16>(packedDate >> 16);
			s_saxTargetAccount->birthMonth =
				static_cast<SceInt8>((packedDate >> 8) & 0xFFu);
			s_saxTargetAccount->birthDay =
				static_cast<SceInt8>(packedDate & 0xFFu);
		} else if (sce_paf_strcmp(attrName, "onlineUser") == 0 &&
			   sce_paf_strcmp("1", attrValue) == 0) {
			*s_saxFoundOnlineUser = true;
		}
	}
	return 0;
}

int Mtpr3AccountSaxHandler::characters(void *userData, const char *ch, int length)
{
	(void)userData;
	(void)ch;
	(void)length;
	return 0;
}

int Mtpr3AccountSaxHandler::endElement(void *userData, const char *name, int length)
{
	(void)userData;
	(void)name;
	int newLen = static_cast<int>(s_saxPathLength) - length - 1;
	s_saxPathBuffer[newLen] = '\0';
	s_saxPathLength = static_cast<signed char>(newLen);
	return 0;
}

int Mtpr3AccountSaxHandler::endDocument(void *userData)
{
	(void)userData;
	return 0;
}

int Mtpr3AccountSaxHandler::skippedText(void *userData, int tokenType, const char *text, int length)
{
	(void)userData;
	(void)tokenType;
	(void)text;
	(void)length;
	return 0;
}

int Mtpr3AccountSaxHandler::entityData(void *userData, int entityType, const char *name, int length)
{
	(void)userData;
	(void)entityType;
	(void)name;
	(void)length;
	return 0;
}

void Mtpr3AccountSaxHandler::fatalError(void *userData, int errCode)
{
	(void)userData;
	(void)errCode;
}

Mtpr3AccountSaxHandler::Mtpr3AccountSaxHandler(Mtpr3HostAccountXmlInfo *target,
					       bool *foundUser, bool *foundOnline)
{
	s_saxTargetAccount = target;
	s_saxFoundUserName = foundUser;
	*foundUser = false;
	*foundOnline = false;
	s_saxFoundOnlineUser = foundOnline;
	s_saxPathBuffer[0] = '\0';
}

struct Mtpr3AccountSaxParser {
	bXCe::Sax::Parser *parser;
	Mtpr3AccountSaxHandler *handler;
	bool foundUserName;
	bool foundOnlineUser;
	Mtpr3HostAccountXmlInfo *target;

	__attribute__((noinline))
	Mtpr3AccountSaxParser(bool skipWhitespace, bool resolveEntity,
			      Mtpr3HostAccountXmlInfo *outAccount, int *outError);

	int parse(const char *xml, int size, bool isFinal)
	{
		if (parser == NULL) {
			sce_paf_printf_dummy();
			for (;;)
				;
		}
		int ret = parser->parse(xml, size, isFinal);
		return (ret < 0) ? ret : 0;
	}

	~Mtpr3AccountSaxParser()
	{
		if (handler != NULL) {
			delete handler;
			handler = NULL;
		}
		if (parser != NULL) {
			parser->terminate();
			delete parser;
			parser = NULL;
		}
		target = NULL;
	}
};

Mtpr3AccountSaxParser::Mtpr3AccountSaxParser(bool skipWhitespace, bool resolveEntity,
					     Mtpr3HostAccountXmlInfo *outAccount, int *outError)
	: parser(NULL),
	  handler(NULL),
	  foundUserName(false),
	  foundOnlineUser(false),
	  target(outAccount)
{
	if (outAccount == NULL || outError == NULL) {
		sce_paf_printf_dummy();
		for (;;)
			;
	}

	int err;
	parser = new bXCe::Sax::Parser();
	if (parser != NULL) {
		err = parser->initialize(NULL);
		if (err == 0) {
			parser->setResolveEntity(resolveEntity);
			parser->setSkipIgnorableWhiteSpace(skipWhitespace);
			handler = new Mtpr3AccountSaxHandler(target, &foundUserName,
							     &foundOnlineUser);
			if (handler != NULL)
				parser->setDocumentHandler(handler);
			else
				err = MTPR3_ERROR_NO_MEMORY;
		}
	} else {
		err = MTPR3_ERROR_NO_MEMORY;
	}
	*outError = err;
}

static inline int checkHostNotBusy(void)
{
	MtpClientStatus status;
	int ret = s_mtpClient.Bgdl_81138432(&status);
	if (ret == 0 && status.flags == 1)
		return MTPR3_ERROR_BUSY;
	return ret;
}

static __attribute__((noinline)) int waitConnected(void)
{
	int ret = 0;
	SceInt64 startUs = sceKernelGetSystemTimeWide();
	for (;;) {
		if (static_cast<SceUInt64>(sceKernelGetSystemTimeWide() - startUs) >
		    MTPR3_POLL_TIMEOUT_US)
			break;
		MtpClientStatus status;
		ret = s_mtpClient.Bgdl_81138432(&status);
		if (ret != 0)
			break;
		if (status.state > 2 && status.state <= 4)
			break;
		sceKernelDelayThread(MTPR3_POLL_INTERVAL_US);
	}
	return ret;
}

static __attribute__((noinline)) void escapeXml(char *dst, const char *src, SceSize dstSize)
{
	char *out = dst;
	*out = '\0';
	while (*src != '\0') {
		int ch = *src;

		switch ((char)ch) {
		default:
			*out++ = ch;
			*out = '\0';
			break;
		case '"':
		case '&':
		case '\'':
		case '<':
		case '>':
			switch (ch) {
			case '"':
				sce_paf_strncat(out, "&quot;", dstSize - sce_paf_strlen(dst) - 1);
				break;
			case '&':
				sce_paf_strncat(out, "&amp;", dstSize - sce_paf_strlen(dst) - 1);
				break;
			case '\'':
				sce_paf_strncat(out, "&apos;", dstSize - sce_paf_strlen(dst) - 1);
				break;
			case '<':
				sce_paf_strncat(out, "&lt;", dstSize - sce_paf_strlen(dst) - 1);
				break;
			case '>':
				sce_paf_strncat(out, "&gt;", dstSize - sce_paf_strlen(dst) - 1);
				break;
			default:
				break;
			}
			out = dst + sce_paf_strlen(dst);
			break;
		}
		++src;
	}
	*out = '\0';
}

static __attribute__((noinline)) int beginSetSystemSettingChecked(int settingType, SceSize size,
								  int *outHandle, int *outStep)
{
	*outStep = 1;
	int ret = checkHostNotBusy();
	if (ret == 0) {
		*outStep = 2;
		ret = s_mtpClient.BeginSetSystemSetting(settingType, size, outHandle);
		if (ret == 0) {
			*outStep = 3;
			ret = checkHostNotBusy();
		}
	}
	return ret;
}

static __attribute__((noinline)) int sendDataChecked(int handle, const void *buf, SceSize size,
						     SceSize *sent, SceUInt64 *remaining)
{
	int ret = checkHostNotBusy();
	if (ret == 0) {
		ret = s_mtpClient.SendData(handle, buf, size, sent, remaining);
		if (ret == 0)
			ret = checkHostNotBusy();
	}
	return ret;
}

/* parse the host's npAccount reply into the caller's result; *err receives the outcome */
static void parseNpAccountInfo(const char *xml, int xmlSize, Mtpr3NpAccountResult *outResult,
			       int *err)
{
	Mtpr3HostAccountXmlInfo parsed;
	Mtpr3AccountSaxParser saxParser(true, true, &parsed, err);
	if (*err != 0)
		return;

	*err = saxParser.parse(xml, xmlSize, true);
	if (*err != 0)
		return;

	if (saxParser.foundOnlineUser) {
		saxParser.target->status = MTPR3_ACCOUNT_STATUS_ONLINE;
	} else {
		sce_paf_memset(saxParser.target, 0, sizeof(*saxParser.target));
		if (saxParser.foundUserName)
			saxParser.target->status = MTPR3_ACCOUNT_STATUS_OFFLINE;
		else
			saxParser.target->status = MTPR3_ACCOUNT_STATUS_NONE;
	}
	for (int i = 0; i < 8; ++i)
		outResult->accountId[i] = parsed.accountId[7 - i];
	outResult->countryCode[0] = '\0';
	sce_paf_strncat(outResult->countryCode, parsed.countryCode, 15);
	outResult->langCode[0] = '\0';
	sce_paf_strncat(outResult->langCode, parsed.langCode, 15);
	sce_paf_memcpy(&outResult->birthYear, &parsed.birthYear, 4);
}

extern "C" {

#ifndef MTPR3_NO_MODULE_ENTRY
int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	return 0;
}

int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	return 0;
}
#endif

/* 0x81000008: get connection state */
int MTPR3GetConnectionInfo(int *outConnected)
{
	if (outConnected == NULL)
		return MTPR3_ERROR_INVALID_ARGUMENT;

	*outConnected = 0;
	int ret = s_mtpClient.Bgdl_81137CF0();
	if (ret != 0)
		return ret;

	SceInt64 startUs = sceKernelGetSystemTimeWide();
	for (;;) {
		if (static_cast<SceUInt64>(sceKernelGetSystemTimeWide() - startUs) >
		    MTPR3_POLL_TIMEOUT_US) {
			ret = MTPR3_ERROR_TIMEOUT;
			break;
		}

		MtpClientStatus status;
		ret = s_mtpClient.Bgdl_81138432(&status);
		if (ret != 0)
			break;

		int interfaceType = 0;
		ret = s_mtpClient.Bgdl_81138498(&interfaceType);
		if (ret != 0)
			break;

		if (interfaceType == MTPR3_IF_TYPE_TCPIP) {
			if (status.reason == 3 || status.reason == 8 || status.reason == 0)
				ret = MTPR3_ERROR_TIMEOUT;
			else
				*outConnected = 1;
			break;
		}

		if (status.state > 2 && status.state <= 4) {
			*outConnected = 1;
			break;
		}

		sceKernelDelayThread(MTPR3_POLL_INTERVAL_US);
	}

	int finRet = s_mtpClient.Bgdl_81137ADE();
	if (finRet != 0 && ret == 0)
		ret = finRet;
	return ret;
}

/* 0x810000f6: get current MTP interface */
int MTPR3GetCurrentInterface(int *outInterface)
{
	if (outInterface == NULL)
		return MTPR3_ERROR_INVALID_ARGUMENT;

	*outInterface = 0;
	int ret = s_mtpClient.Bgdl_81137CF0();
	if (ret != 0)
		return ret;

	int currentIf;
	ret = s_mtpClient.Bgdl_81138498(&currentIf);
	if (ret == 0)
		*outInterface = currentIf;

	int finRet = s_mtpClient.Bgdl_81137ADE();
	if (finRet != 0 && ret == 0)
		ret = finRet;
	return ret;
}

/* 0x8100016a: get host kind (PS3 / PC) */
int MTPR3GetHostInfo(int *outHostKind)
{
	if (outHostKind == NULL)
		return MTPR3_ERROR_INVALID_ARGUMENT;

	int ret = s_mtpClient.Bgdl_81137CF0();
	if (ret == 0) {
		int interfaceType;
		MtpClientStatus status;
		MtpClientNetHost netHost;
		SceInt64 startUs = sceKernelGetSystemTimeWide();
		for (;;) {
			if (static_cast<SceUInt64>(sceKernelGetSystemTimeWide() - startUs) >
			    MTPR3_POLL_TIMEOUT_US) {
				ret = MTPR3_ERROR_TIMEOUT;
				break;
			}

			ret = s_mtpClient.Bgdl_81138432(&status);
			if (ret != 0)
				break;

			interfaceType = 0;
			ret = s_mtpClient.Bgdl_81138498(&interfaceType);
			if (ret != 0)
				break;

			if (interfaceType == MTPR3_IF_TYPE_TCPIP) {
				ret = s_mtpClient.GetNetHost(&netHost);
				if (ret != 0)
					break;
				switch (netHost.hostType) {
				case 1:
				case 2:
				case 3:
					*outHostKind = MTPR3_HOST_KIND_PC;
					break;
				case 4:
					*outHostKind = MTPR3_HOST_KIND_PS3;
					break;
				default:
					ret = MTPR3_ERROR_UNSUPPORTED_HOST;
					break;
				}
				break;
			}

			if (status.state > 2 && status.state <= 4) {
				switch (status.kind) {
				case 1:
					*outHostKind = MTPR3_HOST_KIND_PC;
					break;
				case 2:
					*outHostKind = MTPR3_HOST_KIND_PS3;
					break;
				default:
					ret = MTPR3_ERROR_UNSUPPORTED_HOST;
					break;
				}
				break;
			}

			sceKernelDelayThread(MTPR3_POLL_INTERVAL_US);
		}
	}

	int finRet = s_mtpClient.Bgdl_81137ADE();
	if (finRet != 0 && ret == 0)
		ret = finRet;
	return ret;
}

/* 0x810003aa: get NP account XML info from host */
int MTPR3GetNpAccountInfo(Mtpr3HostAccountXmlInfo *outAccount)
{
	int err = 0;
	if (outAccount == NULL)
		return MTPR3_ERROR_INVALID_ARGUMENT;

	sce_paf_memset(outAccount, 0, sizeof(*outAccount));

	Mtpr3AccountSaxParser saxParser(true, true, outAccount, &err);
	if (err != 0)
		return err;

	char *xmlChunk = static_cast<char *>(sce_paf_malloc(MTPR3_XML_BUFFER_SIZE));
	if (xmlChunk == NULL) {
		err = MTPR3_ERROR_NO_MEMORY;
	} else {
		err = s_mtpClient.Bgdl_81137CF0();
		if (err == 0) {
			err = waitConnected();
			if (err == 0) {
				int handle;
				err = s_mtpClient.BeginGetSystemSetting(1, &handle);
				if (err == 0) {
					bool isFinal = false;
					for (;;) {
						SceSize received;
						SceUInt64 remaining;
						err = s_mtpClient.RecvData(handle, xmlChunk,
									   MTPR3_XML_BUFFER_SIZE,
									   &received, &remaining);
						if (err != 0)
							break;

						if (remaining == 0) {
							--received;
							isFinal = true;
						}

						err = saxParser.parse(xmlChunk,
								      static_cast<int>(received),
								      isFinal);
						if (err != 0)
							break;

						if (remaining == 0) {
							if (!saxParser.foundOnlineUser) {
								sce_paf_memset(saxParser.target, 0,
									       sizeof(*saxParser.target));
								if (saxParser.foundUserName)
									saxParser.target->status =
										MTPR3_ACCOUNT_STATUS_OFFLINE;
								else
									saxParser.target->status =
										MTPR3_ACCOUNT_STATUS_NONE;
							} else {
								saxParser.target->status =
									MTPR3_ACCOUNT_STATUS_ONLINE;
							}
							break;
						}
					}

					int endRet = s_mtpClient.EndGetSystemSetting(handle);
					if (endRet != 0)
						err = (endRet == MTPR3_MTP_ERROR_PROTOCOL_ABORT ||
						       err == 0) ? endRet : err;
				}
			}

			int finRet = s_mtpClient.Bgdl_81137ADE();
			if (finRet != 0)
				err = (err == 0) ? finRet : err;
		}
	}

	if (xmlChunk != NULL)
		sce_paf_free(xmlChunk);
	return err;
}

/* 0x810007f4: verify NP signInId + password against host */
int MTPR3CheckPassword(const Mtpr3AccountCredential *cred, bool *outVerified)
{
	if (cred == NULL || outVerified == NULL)
		return MTPR3_ERROR_INVALID_ARGUMENT;

	*outVerified = false;
	int step = 0;
	if (sce_paf_strlen(cred->passwd) > 30)
		return MTPR3_ERROR_INVALID_ARGUMENT;
	if (sce_paf_strlen(cred->signInId) > 64)
		return MTPR3_ERROR_INVALID_ARGUMENT;

	char *xmlBuf = static_cast<char *>(sce_paf_malloc(MTPR3_XML_BUFFER_SIZE));
	int ret;
	if (xmlBuf == NULL) {
		ret = MTPR3_ERROR_NO_MEMORY;
	} else {
		ret = s_mtpClient.Bgdl_81137CF0();
		if (ret == 0) {
			waitConnected();
			escapeXml(s_escapedPasswd, cred->passwd, sizeof(s_escapedPasswd));
			escapeXml(s_escapedSignInId, cred->signInId, sizeof(s_escapedSignInId));
			sce_paf_snprintf(
				xmlBuf, MTPR3_XML_BUFFER_SIZE,
				"<settingInfo><accounts><npAccount userName=\"mtpr3InvalidUserName\" "
				"signInId=\"%s\" accountId=\"01234568789abcdef\" countryCode=\"xx\" "
				"langCode=\"xx\" birthday=\"129106177\" onlineUser=\"0\" "
				"passwd=\"%s\"/></accounts></settingInfo>",
				s_escapedSignInId, s_escapedPasswd);

			SceSize sendLen = sce_paf_strlen(xmlBuf) + 1;
			int handle;
			bool begun = false;
			ret = beginSetSystemSettingChecked(2, sendLen, &handle, &step);
			if (ret == 0) {
				SceSize sent;
				SceUInt64 remaining;
				ret = sendDataChecked(handle, xmlBuf, sendLen, &sent, &remaining);
				if (ret == 0 && remaining != 0)
					ret = MTPR3_ERROR_UNSUPPORTED_HOST;
				begun = true;
			} else {
				/* how far beginSetSystemSettingChecked got */
				switch (step) {
				case 1:
				case 2:
					break;
				case 3:
					begun = true;
					break;
				}
			}

			if (begun) {
				int endRet = checkHostNotBusy();
				if (endRet == 0) {
					endRet = s_mtpClient.EndSetSystemSetting(handle);
					if (endRet == 0)
						endRet = checkHostNotBusy();
				}
				if (endRet != 0)
					ret = (ret != 0) ? ret : endRet;

				if (ret == 0) {
					*outVerified = true;
				} else if (ret == MTPR3_MTP_ERROR_AUTH_FAILED) {
					ret = 0;
					*outVerified = false;
				}
			}

			int finRet = s_mtpClient.Bgdl_81137ADE();
			if (finRet != 0)
				ret = (ret != 0) ? ret : finRet;
		}
	}

	if (xmlBuf != NULL)
		sce_paf_free(xmlBuf);
	return ret;
}

/* 0x810009de: set accountId on host */
int MTPR3SetAccountId(const SceInt8 accountId[8])
{
	if (accountId == NULL)
		return MTPR3_ERROR_INVALID_ARGUMENT;

	int handle;
	SceSize sent;
	int step = 0;
	char *xmlBuf = static_cast<char *>(sce_paf_malloc(MTPR3_XML_BUFFER_SIZE));
	int ret;
	if (xmlBuf == NULL) {
		ret = MTPR3_ERROR_NO_MEMORY;
	} else {
		ret = s_mtpClient.Bgdl_81137CF0();
		if (ret == 0) {
			waitConnected();
			SceUInt64 bigEndianId = 0;
			for (int i = 0; i < 8; ++i)
				bigEndianId = (bigEndianId << 8) | (static_cast<SceUInt64>(accountId[i]) & 0xff);

			sce_paf_snprintf(
				xmlBuf, MTPR3_XML_BUFFER_SIZE,
				"<settingInfo><accounts><npAccount userName=\"mtpr3InvalidUserName\" "
				"signInId=\"InvalidSignInId\" accountId=\"%016llx\" countryCode=\"xx\" "
				"langCode=\"xx\" birthday=\"129238552\" onlineUser=\"0\" "
				"passwd=\"InvalidPassword\"/></accounts></settingInfo>",
				static_cast<unsigned long long>(bigEndianId));

			SceSize remainingToSend = sce_paf_strlen(xmlBuf) + 1;
			bool begun = false;
			ret = beginSetSystemSettingChecked(3, remainingToSend, &handle, &step);
			if (ret == 0) {
				const char *cursor = xmlBuf;
				for (;;) {
					SceUInt64 remaining;
					ret = sendDataChecked(handle, cursor, remainingToSend,
							      &sent, &remaining);
					if (ret != 0)
						break;
					remainingToSend -= sent;
					cursor += sent;
					if (remaining == 0)
						break;
				}
				begun = true;
			} else {
				/* how far beginSetSystemSettingChecked got */
				switch (step) {
				case 1:
				case 2:
					break;
				case 3:
					begun = true;
					break;
				}
			}

			if (begun) {
				int endRet = s_mtpClient.EndSetSystemSetting(handle);
				if (endRet != 0)
					ret = (endRet == MTPR3_MTP_ERROR_PROTOCOL_ABORT || ret == 0)
						? endRet : ret;
			}

			int finRet = s_mtpClient.Bgdl_81137ADE();
			if (finRet != 0)
				ret = (ret == 0) ? finRet : ret;
		}
	}

	if (xmlBuf != NULL)
		sce_paf_free(xmlBuf);
	return ret;
}

/* 0x81000b3c: authenticate and fetch NP account details from host */
int MTPR3RequestSignIn(const Mtpr3AccountCredential *cred, int *outServerError,
		      Mtpr3NpAccountResult *outResult)
{
	if (cred == NULL || outResult == NULL || outServerError == NULL)
		return MTPR3_ERROR_INVALID_ARGUMENT;

	*outServerError = -1;
	char *xmlBuf = static_cast<char *>(sce_paf_malloc(MTPR3_XML_BUFFER_SIZE));
	int err;
	if (xmlBuf == NULL) {
		err = MTPR3_ERROR_NO_MEMORY;
	} else {
		err = s_mtpClient.Bgdl_81137CF0();
		if (err == 0) {
			waitConnected();
			escapeXml(s_escapedPasswd, cred->passwd, sizeof(s_escapedPasswd));
			escapeXml(s_escapedSignInId, cred->signInId, sizeof(s_escapedSignInId));
			sce_paf_snprintf(
				xmlBuf, MTPR3_XML_BUFFER_SIZE,
				"<settingInfo><accounts><npAccount signInId=\"%s\" "
				"passwd=\"%s\"/></accounts></settingInfo>",
				s_escapedSignInId, s_escapedPasswd);

			SceSize sendLen = sce_paf_strlen(xmlBuf) + 1;
			int handle;
			int step = 1;
			err = checkHostNotBusy();
			if (err == 0) {
				step = 2;
				err = s_mtpClient.BeginGetNpAccountInfo(sendLen, &handle);
				if (err == 0) {
					step = 3;
					int busy = checkHostNotBusy();
					if (busy != 0)
						err = busy;
				}
			}

			SceSize recvSize;
			bool begun = false;
			if (err == 0) {
				SceSize sent;
				SceUInt64 remaining;
				err = sendDataChecked(handle, xmlBuf, sendLen, &sent, &remaining);
				if (err == 0) {
					if (remaining != 0) {
						err = MTPR3_ERROR_UNSUPPORTED_HOST;
					} else {
						err = checkHostNotBusy();
						if (err == 0) {
							err = s_mtpClient.RecvData(
								handle, xmlBuf,
								MTPR3_XML_BUFFER_SIZE,
								&recvSize, &remaining);
							if (err == 0)
								err = checkHostNotBusy();
						}
						if (err == 0 && remaining != 0)
							err = MTPR3_ERROR_UNSUPPORTED_HOST;
					}
				}
				begun = true;
			} else {
				/* how far the begin got */
				switch (step) {
				case 1:
				case 2:
					break;
				case 3:
					begun = true;
					break;
				}
			}

			if (begun) {
				int endRet = checkHostNotBusy();
				if (endRet == 0) {
					endRet = s_mtpClient.EndGetNpAccountInfo(
						handle, outServerError);
					if (endRet == 0)
						endRet = checkHostNotBusy();
				}
				if (endRet != 0)
					err = endRet;

				if (err == MTPR3_MTP_ERROR_NP_ACCOUNT_ERROR)
					*outServerError |= 0x80106400;

				if (err == 0)
					parseNpAccountInfo(xmlBuf, static_cast<int>(recvSize - 1),
							   outResult, &err);
			}

			s_mtpClient.Bgdl_81137ADE();
		}
	}

	if (xmlBuf != NULL)
		sce_paf_free(xmlBuf);
	return err;
}

} /* extern "C" */
