/*
 * SceStoreCheckoutPlugin: NSX global country info & legal text XML parser
 * (0x810123F4..0x81013A17).
 */
#ifndef STORE_CHECKOUT_STORE_XML_H
#define STORE_CHECKOUT_STORE_XML_H

#include <stdint.h>
#include <std/string>
#include <std/map>
#include "checkout_psm_xml.h"

class CheckoutStoreXmlParser : public CheckoutXmlBase {
public:
	CheckoutStoreXmlParser();
	virtual ~CheckoutStoreXmlParser();
	virtual int BuildUrl(paf::string *outUrl, uint32_t *outParam, uint32_t *outFlags);
	virtual int ParseXml(CheckoutXmlReader *reader);

	void PrepareRequest(const char *npEnv, const char *countryCode, const char *docFormat);
	int FetchGlobal(const char *npEnv, const char *countryCode);
	int FetchLegalText(const char *npEnv, const char *countryCode);
	bool GetLegalText(int32_t textType, paf::string *outText);
	bool HasLegalText(int32_t textType);

private:
	bool IsWithinDateRange(const paf::string &fromStr, const paf::string &untilStr);
	void ParseCountryInfo(const paf::string &encodedData);

public:
	uint32_t m_availabilityFlags;
	uint32_t m_ratingDisableFlags;
	int32_t m_psmContentRatingType;
	paf::string m_psmStoreCategoryIdPrefix;
	paf::string m_psmTitleIdPrefix;
	paf::string m_npEnv;
	paf::string m_countryCode;
	paf::string m_documentId;
	int32_t m_npRegionFlag;
	paf::map<int32_t, paf::string> m_legalTextMap;
};

typedef char CheckoutStoreXmlParserSizeCheck[sizeof(CheckoutStoreXmlParser) == 0xD4 ? 1 : -1];

#endif
