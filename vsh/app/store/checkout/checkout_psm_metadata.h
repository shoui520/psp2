/*
 * SceStoreCheckoutPlugin: PSM metadata.xml parser and rating type helper
 * (0x81011A18..0x810123F3, 0x81014D58..0x81014DBB).
 */
#ifndef STORE_CHECKOUT_PSM_METADATA_H
#define STORE_CHECKOUT_PSM_METADATA_H

#include <stdint.h>
#include <std/string>
#include <std/vector>
#include "checkout_psm_xml.h"

class CheckoutPsmMetadataParser : public CheckoutXmlBase {
public:
	CheckoutPsmMetadataParser();
	virtual ~CheckoutPsmMetadataParser();
	virtual int BuildUrl(paf::string *outUrl, uint32_t *outParam, uint32_t *outFlags);
	virtual int ParseXml(CheckoutXmlReader *reader);

	int Fetch(const char *npEnv, const char *contentId, const char *appVersion, int32_t ratingType);

	paf::vector<paf::string> m_contentDescriptors;
	paf::string m_ratingLogo;
	paf::string m_npEnv;
	paf::string m_contentId;
	paf::string m_appVersion;
	int32_t m_ratingType;
	int32_t m_defaultRatingType;
};

typedef char CheckoutPsmMetadataParserSizeCheck[sizeof(CheckoutPsmMetadataParser) == 0xC4 ? 1 : -1];

#endif
