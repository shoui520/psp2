/*
 * SceStoreCheckoutPlugin: PSM XML manifest parsers & string utilities
 * (0x81014DBC..0x8101524A, 0x81015A04..0x810164B3).
 */
#ifndef STORE_CHECKOUT_PSM_XML_H
#define STORE_CHECKOUT_PSM_XML_H

#include <stddef.h>
#include <stdint.h>
#include <std/string>
#include "checkout_xml.h"

class CheckoutHttpClient;

extern char g_checkoutCountryCode[3];

uint32_t CheckoutParseUint(const paf::string &str);
int32_t CheckoutParseRatingType(const paf::string &ratingStr);
paf::string CheckoutToLower(const paf::string &str);
paf::string CheckoutToUpper(const paf::string &str);
paf::string CheckoutFormatString(const char *fmt, ...);
paf::wstring CheckoutUtf8ToUtf16(const paf::string &str);
paf::string CheckoutUtf16ToUtf8(const paf::wstring &str);

class CheckoutXmlBase {
public:
	CheckoutXmlBase();
	virtual ~CheckoutXmlBase();
	virtual int BuildUrl(paf::string *outUrl, uint32_t *outParam, uint32_t *outFlags) = 0;
	virtual int ParseXml(CheckoutXmlReader *reader) = 0;
	virtual int Init();
	virtual int Term();

	int Execute(const char *xmlData);

	CheckoutXmlReader m_reader;
	paf::memory::HeapAllocator *m_heapContext;
	bool m_initialized;
	CheckoutHttpClient *m_httpClient;
	void *m_buffer;
	uint32_t m_bufferSize;
	int32_t m_lastError;
	int32_t m_httpStatus;
};

typedef char CheckoutXmlBaseSizeCheck[sizeof(CheckoutXmlBase) == 0x7C ? 1 : -1];

class CheckoutPsmAppInfoParser : public CheckoutXmlBase {
public:
	CheckoutPsmAppInfoParser();
	virtual ~CheckoutPsmAppInfoParser();
	virtual int BuildUrl(paf::string *outUrl, uint32_t *outParam, uint32_t *outFlags);
	virtual int ParseXml(CheckoutXmlReader *reader);

	int Parse(const char *xmlData);

	paf::string m_appVersion;
	paf::string m_developerName;
	paf::string m_priceTier;
	paf::string m_packageSize;
};

typedef char CheckoutPsmAppInfoParserSizeCheck[sizeof(CheckoutPsmAppInfoParser) == 0xAC ? 1 : -1];

class CheckoutPsmVersionParser : public CheckoutXmlBase {
public:
	CheckoutPsmVersionParser();
	virtual ~CheckoutPsmVersionParser();
	virtual int BuildUrl(paf::string *outUrl, uint32_t *outParam, uint32_t *outFlags);
	virtual int ParseXml(CheckoutXmlReader *reader);

	int Fetch(const char *npEnv, const char *titleId);

	paf::string m_contentId;
	paf::string m_appVersion;
	paf::string m_runtimeVersion;
	paf::string m_packageSize;
	paf::string m_npEnv;
	paf::string m_titleId;
};

typedef char CheckoutPsmVersionParserSizeCheck[sizeof(CheckoutPsmVersionParser) == 0xC4 ? 1 : -1];

#endif
