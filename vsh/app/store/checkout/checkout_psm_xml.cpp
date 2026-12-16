/*
 * SceStoreCheckoutPlugin: PSM XML manifest parsers & string utilities
 * (0x81014DBC..0x8101524A, 0x81015A04..0x810164B3).
 */
#include "checkout_psm_xml.h"
#include "checkout_http.h"
#include "checkout_psm.h"

#include <stdarg.h>
#include <std/stdlib.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/encoded_string.h>

extern "C" {
paf::memory::HeapAllocator *GetGlobalHeapAllocator(void);
int sce_paf_tolower(int c);
int sce_paf_toupper(int c);
unsigned long sce_paf_strtoul(const char *nptr, char **endptr, int base);
}

int32_t CheckoutParseRatingType(const paf::string &ratingStr)
{
	int32_t result = 4;
	if (ratingStr == "ESRB") {
		result = 1;
	} else if (ratingStr == "PEGI") {
		result = 2;
	} else if (ratingStr == "PEGIEX") {
		result = 2;
	}
	return result;
}

uint32_t CheckoutParseUint(const paf::string &str)
{
	const char *s = str.c_str();
	const char *p = s;
	int base = 10;
	if (*p == '-' || *p == '+')
		++p;
	if (*p == '0' && (p[1] == 'x' || p[1] == 'X'))
		base = 16;
	return static_cast<uint32_t>(sce_paf_strtoul(s, NULL, base));
}

paf::string CheckoutToLower(const paf::string &str)
{
	paf::string out;
	for (int i = 0; i < static_cast<int>(str.size()); ++i) {
		char c = static_cast<char>(sce_paf_tolower(str.c_str()[i]));
		out.append(1, c);
	}
	return out;
}

paf::string CheckoutToUpper(const paf::string &str)
{
	paf::string out;
	for (int i = 0; i < static_cast<int>(str.size()); ++i) {
		char c = static_cast<char>(sce_paf_toupper(str.c_str()[i]));
		out.append(1, c);
	}
	return out;
}

paf::string CheckoutFormatString(const char *fmt, ...)
{
	if (fmt == NULL)
		return paf::string("");

	va_list ap;
	va_start(ap, fmt);
	char buf[256];
	sce_paf_vsnprintf(buf, sizeof(buf), fmt, ap);
	buf[sizeof(buf) - 1] = '\0';
	va_end(ap);

	paf::string res(buf);
	return res;
}

paf::wstring CheckoutUtf8ToUtf16(const paf::string &str)
{
	paf::common::EncodedString enc;
	ScePafMisc_09BAD2FF(&enc, str, 1);
	paf::wstring out = ScePafMisc_1BE491D4(&enc);
	ScePafMisc_B45A7521(&enc);
	return out;
}

paf::string CheckoutUtf16ToUtf8(const paf::wstring &str)
{
	paf::common::EncodedString enc;
	ScePafMisc_7709D1B2(&enc, str, 2);
	paf::string out = ScePafMisc_F20BB6B1(&enc);
	ScePafMisc_B45A7521(&enc);
	return out;
}

__attribute__((noinline)) CheckoutXmlBase::CheckoutXmlBase()
	: m_heapContext(NULL),
	  m_initialized(false),
	  m_httpClient(NULL),
	  m_buffer(NULL),
	  m_bufferSize(0),
	  m_lastError(0),
	  m_httpStatus(0)
{
}

CheckoutXmlBase::~CheckoutXmlBase()
{
	if (m_initialized) {
		if (m_buffer != NULL) {
			m_heapContext->sce_paf_free(m_buffer);
			m_buffer = NULL;
			m_bufferSize = 0;
		}
		m_reader.Clear();
		m_heapContext = NULL;
		if (m_httpClient != NULL)
			delete m_httpClient;
		m_httpClient = NULL;
		m_initialized = false;
	}
}

int CheckoutXmlBase::Init()
{
	if (m_initialized)
		return 0;

	m_httpClient = new CheckoutHttpClient();
	m_heapContext = CheckoutGetHeapContext();
	if (m_heapContext == NULL) {
		m_heapContext = GetGlobalHeapAllocator();
		if (m_heapContext == NULL)
			return (int)0x80102281;
	}
	m_reader.Init(m_heapContext);
	m_httpStatus = 0;
	m_initialized = true;
	return 0;
}

int CheckoutXmlBase::Term()
{
	if (!m_initialized)
		return 0;

	if (m_buffer != NULL) {
		m_heapContext->sce_paf_free(m_buffer);
		m_buffer = NULL;
		m_bufferSize = 0;
	}
	m_reader.Clear();
	m_heapContext = NULL;
	if (m_httpClient != NULL)
		delete m_httpClient;
	m_httpClient = NULL;
	m_initialized = false;
	return 0;
}

int CheckoutXmlBase::Execute(const char *xmlData)
{
	int ret = Init();
	if (ret != 0)
		return ret;

	if (xmlData != NULL) {
		m_reader.SetXml(xmlData, false);
		ret = ParseXml(&m_reader);
		Term();
		return ret;
	}

	paf::string url;
	uint32_t httpFlags = 0;
	uint32_t urlFlags = 0;
	ret = BuildUrl(&url, &httpFlags, &urlFlags);
	if (ret == 0) {
		if ((urlFlags & 1) != 0)
			url.append(CheckoutFormatString("?country=%s", g_checkoutCountryCode));

		if (m_buffer != NULL) {
			m_heapContext->sce_paf_free(m_buffer);
			m_buffer = NULL;
			m_bufferSize = 0;
		}

		void *buf = NULL;
		uint32_t bufSize = 0;
		bool useProxy = ((httpFlags & 1) == 0);
		int httpRet = m_httpClient->Get(url.c_str(), &buf, &bufSize, 0, useProxy);
		m_lastError = httpRet;
		if (httpRet == 0) {
			m_buffer = buf;
			m_bufferSize = bufSize;
		} else if (httpRet == (int)0x80102290) {
			m_httpStatus = m_httpClient->m_statusCode;
		}

		if (httpRet != 0) {
			ret = httpRet;
		} else if (m_bufferSize != 0) {
			m_reader.SetXml(static_cast<const char *>(m_buffer), false);
			ret = ParseXml(&m_reader);
		} else {
			ret = (int)0x8010228D;
		}
	}

	Term();
	return ret;
}

CheckoutPsmAppInfoParser::CheckoutPsmAppInfoParser()
{
}

CheckoutPsmAppInfoParser::~CheckoutPsmAppInfoParser()
{
}

int CheckoutPsmAppInfoParser::Parse(const char *xmlData)
{
	return Execute(xmlData);
}

int CheckoutPsmAppInfoParser::BuildUrl(paf::string *outUrl, uint32_t *outParam, uint32_t *outFlags)
{
	(void)outUrl;
	(void)outParam;
	(void)outFlags;
	return 0;
}

int CheckoutPsmAppInfoParser::ParseXml(CheckoutXmlReader *reader)
{
	while (reader->NextToken()) {
		if (reader->GetTokenType() == CHECKOUT_XML_TOKEN_TEXT)
			continue;
		paf::string tag = reader->GetTagName();
		if (tag == "psm") {
			while (reader->NextAttribute()) {
				paf::string attr = reader->GetAttributeName();
				if (attr == "appVersion") {
					m_appVersion = reader->GetAttributeValue();
				} else if (attr == "developerName") {
					m_developerName = reader->GetAttributeValue();
				} else if (attr == "priceTier") {
					m_priceTier = reader->GetAttributeValue();
				} else if (attr == "packageSize") {
					m_packageSize = reader->GetAttributeValue();
				}
			}
		}
	}
	return 0;
}

CheckoutPsmVersionParser::CheckoutPsmVersionParser()
{
}

CheckoutPsmVersionParser::~CheckoutPsmVersionParser()
{
}

int CheckoutPsmVersionParser::Fetch(const char *npEnv, const char *titleId)
{
	m_npEnv.assign(npEnv, npEnv != NULL ? sce_paf_strlen(npEnv) : 0);
	m_titleId.assign(titleId, titleId != NULL ? sce_paf_strlen(titleId) : 0);
	return Execute(NULL);
}

int CheckoutPsmVersionParser::BuildUrl(paf::string *outUrl, uint32_t *outParam, uint32_t *outFlags)
{
	paf::string base = CheckoutFormatString("https://psm.sec.%s.dl.playstation.net/psm/%s/",
		m_npEnv.c_str(), m_npEnv.c_str());
	*outUrl = base + CheckoutPsmGetTitlePrefix(m_titleId.c_str()) + "/"
		+ CheckoutPsmHashTitleId(m_titleId.c_str()) + "/" + "version.xml";
	*outParam = 1;
	*outFlags = 1;
	return 0;
}

int CheckoutPsmVersionParser::ParseXml(CheckoutXmlReader *reader)
{
	bool inVersion = false;
	while (reader->NextToken()) {
		int tokenType = reader->GetTokenType();
		if (tokenType == CHECKOUT_XML_TOKEN_TEXT)
			continue;
		paf::string tag = reader->GetTagName();
		if (tag == "version") {
			if (tokenType == CHECKOUT_XML_TOKEN_START_TAG)
				inVersion = true;
			if (tokenType == CHECKOUT_XML_TOKEN_END_TAG)
				inVersion = false;
		} else if (tag == "contentId") {
			if (tokenType == CHECKOUT_XML_TOKEN_END_TAG && inVersion)
				m_contentId = reader->GetText();
		} else if (tag == "appVersion") {
			if (tokenType == CHECKOUT_XML_TOKEN_END_TAG && inVersion)
				m_appVersion = reader->GetText();
		} else if (tag == "runtimeVersion") {
			if (tokenType == CHECKOUT_XML_TOKEN_END_TAG && inVersion)
				m_runtimeVersion = reader->GetText();
		} else if (tag == "packageSize") {
			if (tokenType == CHECKOUT_XML_TOKEN_END_TAG && inVersion)
				m_packageSize = reader->GetText();
		}
	}
	return 0;
}
