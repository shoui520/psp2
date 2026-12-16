/*
 * SceStoreCheckoutPlugin: PSM metadata.xml parser and rating type helper
 * (0x81011A18..0x810123F3, 0x81014D58..0x81014DBB).
 */
#include "checkout_psm_metadata.h"
#include "checkout_psm.h"

CheckoutPsmMetadataParser::CheckoutPsmMetadataParser()
	: CheckoutXmlBase()
	, m_contentDescriptors()
	, m_ratingLogo()
	, m_npEnv()
	, m_contentId()
	, m_appVersion()
	, m_ratingType(5)
	, m_defaultRatingType(5)
{
}

CheckoutPsmMetadataParser::~CheckoutPsmMetadataParser()
{
}

int CheckoutPsmMetadataParser::Fetch(const char *npEnv, const char *contentId,
	const char *appVersion, int32_t ratingType)
{
	m_npEnv = npEnv;
	m_contentId = contentId;
	m_appVersion = appVersion;
	m_ratingType = ratingType;
	m_contentDescriptors.clear();
	m_ratingLogo = "";
	return Execute(NULL);
}

int CheckoutPsmMetadataParser::BuildUrl(paf::string *outUrl, uint32_t *outParam, uint32_t *outFlags)
{
	paf::string baseUrl = CheckoutFormatString(
		"https://psm.sec.%s.dl.playstation.net/psm/%s/",
		m_npEnv.c_str(), m_npEnv.c_str());
	paf::string prefix = CheckoutPsmGetTitlePrefix(m_contentId.c_str());
	*outUrl = baseUrl + prefix + "/" + CheckoutPsmHashTitleId(m_contentId.c_str()) +
		"/" + m_appVersion + "/metadata.xml";
	*outParam = 1;
	*outFlags = 1;
	return 0;
}

int CheckoutPsmMetadataParser::ParseXml(CheckoutXmlReader *reader)
{
	bool inRatingList = false;
	bool inMatchingRating = false;

	while (reader->NextToken()) {
		int tokenType = reader->GetTokenType();
		if (tokenType == CHECKOUT_XML_TOKEN_TEXT)
			continue;

		paf::string tagName = reader->GetTagName();
		if (tagName == "ratingList") {
			if (tokenType == CHECKOUT_XML_TOKEN_START_TAG) {
				int32_t defRating = CheckoutParseRatingType(
					reader->FindAttribute("default"));
				inRatingList = true;
				if (m_ratingType == 5)
					m_ratingType = defRating;
			}
			if (tokenType == CHECKOUT_XML_TOKEN_END_TAG)
				inRatingList = false;
		} else if (tagName == "rating") {
			if (tokenType == CHECKOUT_XML_TOKEN_START_TAG && inRatingList) {
				int32_t rating = CheckoutParseRatingType(
					reader->FindAttribute("type"));
				if (rating == m_ratingType)
					inMatchingRating = true;
			}
			if (tokenType == CHECKOUT_XML_TOKEN_END_TAG && inRatingList)
				inMatchingRating = false;
		} else if (tagName == "contentDescriptor") {
			if (tokenType == CHECKOUT_XML_TOKEN_END_TAG && inMatchingRating)
				m_contentDescriptors.push_back(reader->GetText());
		} else if (tagName == "ratingLogo") {
			if (tokenType == CHECKOUT_XML_TOKEN_END_TAG && inMatchingRating)
				m_ratingLogo = reader->GetText();
		}
	}

	return 0;
}
