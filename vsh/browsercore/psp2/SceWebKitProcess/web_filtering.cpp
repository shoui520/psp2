#include <string>
#include <stdlib.h>
#include <string.h>
#include <kernel.h>
#include <kernel/openpsid.h>
/* the C headers' checks, which C++03 has not */
#define _Static_assert(condition, message)
#include <kernel/regmgr.h>
#undef _Static_assert
#include <manx/X509.h>
#include "web_filtering.h"

/* SceWebFiltering's (vsh/lowlayer/src/web_filtering/prx) */
extern "C" int32_t SceWebFiltering_45C62364(int32_t serviceMode);
extern "C" int32_t SceWebFiltering_BFFD2DB1(void);

/* the filtering's settings: the service, its state bits and whether pages are filtered */
#define REG_ID_TM_SERVICE	0x0081649F
#define REG_ID_TM_SUB_STATUS	0x00872621
#define REG_ID_FILTER_ENABLE	0x00612B3E

/* what the functions return in place of a value */
#define TM_ERROR_ARGUMENT	(-1)
#define TM_ERROR_GET_SERVICE	(-3)
#define TM_ERROR_SET		(-4)

enum {
	TM_GET_DEVICE_ID = 1,
	TM_GET_SERVICE = 2,
	TM_SET_SERVICE = 3,
	TM_GET_SUB_STATUS = 4,
	TM_SET_SUB_STATUS = 5,
	TM_GET_FIRST_ACCESS_URL = 6
};

struct WebFilteringFunction {
	int m_id;
	const char *m_name;
};

#define FUNCTION_COUNT	6

static WebFilteringFunction s_functions[FUNCTION_COUNT] = {
	{ TM_GET_DEVICE_ID, "getDeviceID" },
	{ TM_GET_SERVICE, "getTMService" },
	{ TM_SET_SERVICE, "setTMService" },
	{ TM_GET_SUB_STATUS, "getTMSubStatus" },
	{ TM_SET_SUB_STATUS, "setTMSubStatus" },
	{ TM_GET_FIRST_ACCESS_URL, "getTMFirstAccessURL" }
};

/* the console's ID as hexadecimal digits */
#define DEVICE_ID_BYTES	16
#define DEVICE_ID_SIZE	(DEVICE_ID_BYTES * 2 + 1)

#define FIRST_ACCESS_URL_SIZE	0xC00

/* nothing here sets it */
static char s_firstAccessUrl[FIRST_ACCESS_URL_SIZE];

/* given only to a page whose certificate is Trend Micro's */
class WebFilteringObject : public WebViewJavaScriptObject {
public:
	WebFilteringObject() : WebViewJavaScriptObject("WebFiltering", OBJECT_TYPE_OBJECT)
	{
	}

	virtual ~WebFilteringObject()
	{
	}

	virtual bool auth(void *cert, const char *host);
};

WebViewJavaScriptObject *CreateWebFilteringObject()
{
	WebViewJavaScriptObject *window = new WebViewJavaScriptObject("window", OBJECT_TYPE_OBJECT);
	WebViewJavaScriptObject *external = new WebViewJavaScriptObject("external",
		OBJECT_TYPE_OBJECT);

	window->addChildObject(external);

	WebFilteringObject *filtering = new WebFilteringObject();

	external->addChildObject(filtering);
	for (int i = 0; i < FUNCTION_COUNT; i++) {
		WebViewJavaScriptObject *function = new WebViewJavaScriptObject(s_functions[i].m_name,
			OBJECT_TYPE_FUNCTION);

		filtering->addChildObject(function);
	}
	return window;
}

/* the state read, zero when the registry has none; the registry's error */
static inline int GetSubStatus(int *status)
{
	int error = sceRegMgrSystemParamGetInt(REG_ID_TM_SUB_STATUS, status);

	if (error < 0)
		*status = 0;
	return error < 0 ? error : 0;
}

/* setTMSubStatus(clear, set): the state's bits changed; the new state */
static int SetSubStatus(WebViewJavaScriptObjectDelegate *delegate)
{
	int clear;
	int set;
	int status;
	int result = 0;

	if (delegate->argCount < 2)
		return 0;
	status = 0;
	clear = 0;
	if (delegate->args[0].type == JSTYPE_NUMBER)
		clear = (int)delegate->args[0].argDouble;
	else if (delegate->args[0].type == JSTYPE_STRING)
		clear = strtoul(delegate->args[0].argString, NULL, 10);
	set = 0;
	if (delegate->args[1].type == JSTYPE_NUMBER)
		set = (int)delegate->args[1].argDouble;
	else if (delegate->args[1].type == JSTYPE_STRING)
		set = strtoul(delegate->args[1].argString, NULL, 10);
	if (GetSubStatus(&status) == 0) {
		status = (status & ~clear) | set;
		if (sceRegMgrSystemParamSetInt(REG_ID_TM_SUB_STATUS, status) != 0)
			result = TM_ERROR_SET;
		else
			result = status;
	}
	return result;
}

/* the console's ID in hexadecimal digits */
static SceKernelOpenPsId s_noPsId = { { 0 } };

static void GetDeviceId(char *deviceId)
{
	char text[DEVICE_ID_SIZE];

	memset(text, 0, sizeof(text));

	SceKernelOpenPsId id;

	memcpy(&id, &s_noPsId, sizeof(id));

	if (sceKernelGetOpenPsId(&id) == SCE_OK) {
		for (unsigned int i = 0; i < DEVICE_ID_BYTES; i++) {
			signed char byte = id.id[i];

			for (int j = 0; j < 2; j++) {
				int digit = (byte >> (4 - j * 4)) & 0xF;

				text[i * 2 + j] = digit > 9 ? digit - 10 + 'a' : digit + '0';
			}
		}
	} else {
		memset(text, 0, sizeof(text));
	}
	strncpy(deviceId, text, sizeof(text));
}

/* setTMService(service): the registry's service and filter set; the service, or an error */
static inline int SetService(WebViewJavaScriptObjectDelegate *delegate)
{
	int service;

	if (delegate->args[0].type == JSTYPE_NUMBER)
		service = (int)delegate->args[0].argDouble;
	else if (delegate->args[0].type == JSTYPE_STRING)
		service = strtoul(delegate->args[0].argString, NULL, 10);
	else
		return TM_ERROR_ARGUMENT;
	if (sceRegMgrSystemParamSetInt(REG_ID_TM_SERVICE, service) != 0)
		return TM_ERROR_SET;
	SceWebFiltering_BFFD2DB1();
	sceRegMgrSystemParamSetInt(REG_ID_FILTER_ENABLE, service);
	SceWebFiltering_45C62364(service);
	return service;
}

void CallWebFiltering(WebViewJavaScriptObjectDelegate *delegate, JavaScriptArg *result)
{
	int id = 0;
	int value = 0;

	for (int i = 0; i < FUNCTION_COUNT; i++) {
		if (strcmp(delegate->funcName, s_functions[i].m_name) == 0) {
			id = s_functions[i].m_id;
			break;
		}
	}
	switch (id) {
	case TM_GET_DEVICE_ID:
		result->type = JSTYPE_STRING;
		result->argString = new char[DEVICE_ID_SIZE];
		memset(result->argString, 0, DEVICE_ID_SIZE);
		GetDeviceId(result->argString);
		break;
	case TM_GET_SERVICE: {
		int service = 0;

		result->type = JSTYPE_NUMBER;
		if (sceRegMgrSystemParamGetInt(REG_ID_TM_SERVICE, &service) < 0)
			result->argDouble = TM_ERROR_GET_SERVICE;
		else
			result->argDouble = service;
		break;
	}
	case TM_SET_SERVICE:
		result->type = JSTYPE_NUMBER;
		if (delegate->argCount > 0)
			value = SetService(delegate);
		result->argDouble = value;
		break;
	case TM_GET_SUB_STATUS: {
		int status;

		result->type = JSTYPE_NUMBER;
		if (sceRegMgrSystemParamGetInt(REG_ID_TM_SUB_STATUS, &status) < 0)
			result->argDouble = TM_ERROR_ARGUMENT;
		else
			result->argDouble = status;
		break;
	}
	case TM_SET_SUB_STATUS:
		result->type = JSTYPE_NUMBER;
		result->argDouble = SetSubStatus(delegate);
		break;
	case TM_GET_FIRST_ACCESS_URL:
		result->type = JSTYPE_STRING;
		result->argString = new char[FIRST_ACCESS_URL_SIZE];
		memset(result->argString, 0, FIRST_ACCESS_URL_SIZE);
		strncpy(result->argString, s_firstAccessUrl, FIRST_ACCESS_URL_SIZE);
		break;
	}
}

bool WebFilteringObject::auth(void *cert, const char *host)
{
	Manx::X509chain *chain = (Manx::X509chain *)cert;

	if (chain == NULL)
		return false;

	Manx::X509cinf *last = chain->getAt(chain->numOfChain() - 1);

	if (last == NULL)
		return false;

	Manx::X509name *subject = last->subject();

	if (subject == NULL)
		return false;

	unsigned int hostSize = strlen(host) + 1;
	char *name = new char[hostSize];

	subject->getItem(Manx::X509name::CommonName, 0, name, hostSize);

	bool nameMatches = strncmp(name, host, hostSize) == 0;
	char *organization = new char[sizeof("Trend Micro Inc.")];

	subject->getItem(Manx::X509name::OrganizationName, 0, organization,
		sizeof("Trend Micro Inc."));

	bool organizationMatches = strncmp(organization, "Trend Micro Inc.",
		sizeof("Trend Micro Inc.")) == 0;
	char *unit = new char[sizeof("US BU")];

	subject->getItem(Manx::X509name::OrganizationalUnitName, 0, unit, sizeof("US BU"));

	bool unitMatches = strncmp(unit, "US BU", sizeof("US BU")) == 0;
	char *locality = new char[sizeof("Cupertino")];

	subject->getItem(Manx::X509name::LocalityName, 0, locality, sizeof("Cupertino"));

	bool localityMatches = strncmp(locality, "Cupertino", sizeof("Cupertino")) == 0;

	delete[] name;
	delete[] organization;
	delete[] unit;
	delete[] locality;
	return unitMatches && localityMatches && nameMatches && organizationMatches;
}
