/*
 * SceStoreCheckoutPlugin: NSX global country info & legal text XML parser
 * (0x810123F4..0x81013A17).
 */
#include "checkout_store_xml.h"
#include "checkout_psm_metadata.h"
#include "checkout_url.h"
#include "checkout_util.h"
#include <std/stdlib.h>
#include <rtc.h>
#include <datetime/datetime.h>
#include <system/system.h>

extern "C" int SceNpCommon_B88B3F92(int32_t *outFlag);

static int32_t MapLegalTextSpcId(int32_t textType)
{
	switch (textType) {
	case 1: return 402;
	case 2: return 403;
	case 3: return 407;
	case 4: return 404;
	case 5: return 405;
	case 6: return 406;
	default: return 0;
	}
}

CheckoutStoreXmlParser::CheckoutStoreXmlParser()
	: CheckoutXmlBase()
	, m_availabilityFlags(0)
	, m_ratingDisableFlags(0)
	, m_psmContentRatingType(5)
	, m_psmStoreCategoryIdPrefix()
	, m_psmTitleIdPrefix()
	, m_npEnv()
	, m_countryCode()
	, m_documentId()
	, m_npRegionFlag(0)
	, m_legalTextMap()
{
}

CheckoutStoreXmlParser::~CheckoutStoreXmlParser()
{
}

void CheckoutStoreXmlParser::PrepareRequest(const char *npEnv, const char *countryCode, const char *docFormat)
{
	m_npEnv = npEnv;
	m_countryCode = countryCode;
	const char *model = (paf::system::Model::GetType() == 1) ? "DC" : "VT";
	paf::string upperCountry = CheckoutToUpper(paf::string(countryCode));
	m_documentId = CheckoutFormatString(docFormat, model, upperCountry.c_str());
}

int CheckoutStoreXmlParser::FetchGlobal(const char *npEnv, const char *countryCode)
{
	PrepareRequest(npEnv, countryCode, "NSXVID-PN.%s.%s-GLOBAL");
	SceNpCommon_B88B3F92(&m_npRegionFlag);
	int ret = Execute(NULL);
	if (ret == static_cast<int>(0x80102290U)) {
		if (m_httpStatus == 403 || m_httpStatus == 404)
			return 0;
	} else if (ret == static_cast<int>(0x80436007U)) {
		return 0;
	}
	return ret;
}

int CheckoutStoreXmlParser::FetchLegalText(const char *npEnv, const char *countryCode)
{
	PrepareRequest(npEnv, countryCode, "NSXVID-PN.%s.%s-LEGALTEXT");
	SceNpCommon_B88B3F92(&m_npRegionFlag);
	int ret = Execute(NULL);
	if (ret == static_cast<int>(0x80102290U)) {
		if (m_httpStatus == 403 || m_httpStatus == 404)
			return static_cast<int>(0x801022ABU);
	} else if (ret == static_cast<int>(0x80436007U)) {
		return 0;
	}
	return ret;
}

bool CheckoutStoreXmlParser::GetLegalText(int32_t textType, paf::string *outText)
{
	outText->assign(NULL, 0);
	int32_t spcId = MapLegalTextSpcId(textType);
	paf::map<int32_t, paf::string>::iterator it = m_legalTextMap.find(spcId);
	if (it == m_legalTextMap.end())
		return false;
	*outText = it->second;
	return true;
}

bool CheckoutStoreXmlParser::HasLegalText(int32_t textType)
{
	int32_t spcId = MapLegalTextSpcId(textType);
	return m_legalTextMap.find(spcId) != m_legalTextMap.end();
}

int CheckoutStoreXmlParser::BuildUrl(paf::string *outUrl, uint32_t *outParam, uint32_t *outFlags)
{
	paf::string category = "c/";
	paf::string docId = m_documentId;
	size_t dashPos = docId.find('-');
	if (dashPos == paf::string::npos)
		category.append(docId);
	else
		category.append(docId.substr(0, dashPos));

	paf::string baseUrl = CheckoutFormatString(
		"https://nsx.sec.%s.dl.playstation.net/nsx/sec/Xz78TMQ1Uf31VCYr",
		m_npEnv.c_str());
	*outUrl = baseUrl + "/" + category + "/" + docId + ".xml";
	*outParam = 1;
	*outFlags = 1;
	return 0;
}

bool CheckoutStoreXmlParser::IsWithinDateRange(const paf::string &fromStr, const paf::string &untilStr)
{
	paf::datetime::DateTime now(0, 0, 0, 0, 0, 0, 0);
	paf::datetime::DateTime bound(0, 0, 0, 0, 0, 0, 0);
	SceRtcTick tick;

	if (sceRtcGetCurrentAdNetworkTick(&tick) >= 0) {
		uint64_t tickVal = tick.tick;
		now = paf::datetime::DateTime::ConvertRtcTickToDateTime(&tickVal);
	} else {
		now = paf::datetime::DateTime::UTC();
	}

	if (fromStr != "") {
		bound = paf::datetime::DateTime::ParseRFC3339(fromStr.c_str());
		if (now < bound)
			return false;
	}

	if (untilStr != "") {
		bound = paf::datetime::DateTime::ParseRFC3339(untilStr.c_str());
		if (bound < now)
			return false;
	}

	return true;
}

void CheckoutStoreXmlParser::ParseCountryInfo(const paf::string &encodedData)
{
	paf::string decoded = CheckoutBase64Decode(encodedData);
	CheckoutXmlReader reader;
	reader.Init(m_heapContext);
	reader.SetXml(decoded.c_str(), false);

	while (reader.NextToken()) {
		int tokenType = reader.GetTokenType();
		if (tokenType == CHECKOUT_XML_TOKEN_TEXT)
			continue;

		paf::string tagName = reader.GetTagName();
		if (tagName == "cntryinfo" && tokenType == CHECKOUT_XML_TOKEN_START_TAG) {
			uint32_t avail = m_availabilityFlags;

			paf::string gameFrom = reader.FindAttribute("game_available_from");
			paf::string gameUntil = reader.FindAttribute("game_available_until");
			if (gameFrom != "" || gameUntil != "") {
				if (IsWithinDateRange(gameFrom, gameUntil))
					avail = (avail & ~0x110U) | 0x10U;
				else
					avail = (avail & ~0x110U) | 0x100U;
			}

			paf::string videoFrom = reader.FindAttribute("video_available_from");
			paf::string videoUntil = reader.FindAttribute("video_available_until");
			if (videoFrom != "" || videoUntil != "") {
				if (IsWithinDateRange(videoFrom, videoUntil))
					avail = (avail & ~0x220U) | 0x20U;
				else
					avail = (avail & ~0x220U) | 0x200U;
			}

			paf::string comicFrom = reader.FindAttribute("comic_available_from");
			paf::string comicUntil = reader.FindAttribute("comic_available_until");
			if (comicFrom != "" || comicUntil != "") {
				if (IsWithinDateRange(comicFrom, comicUntil))
					avail = (avail & ~0x440U) | 0x40U;
				else
					avail = (avail & ~0x440U) | 0x400U;
			}

			paf::string psmFrom = reader.FindAttribute("psm_available_from");
			paf::string psmUntil = reader.FindAttribute("psm_available_until");
			if (psmFrom != "" || psmUntil != "") {
				if (IsWithinDateRange(psmFrom, psmUntil))
					avail = (avail & ~0x880U) | 0x80U;
				else
					avail = (avail & ~0x880U) | 0x800U;
			}

			m_availabilityFlags = avail;

			uint32_t ratingDisable = 0;
			paf::string gameRating = reader.FindAttribute("game_rating");
			if (gameRating == "false" || gameRating == "0")
				ratingDisable = 1;

			paf::string videoRating = reader.FindAttribute("video_rating");
			if (videoRating == "false" || videoRating == "0")
				ratingDisable |= 2U;

			paf::string comicRating = reader.FindAttribute("comic_rating");
			if (comicRating == "false" || comicRating == "0")
				ratingDisable |= 4U;

			m_ratingDisableFlags = ratingDisable;

			paf::string psmRatingType = reader.FindAttribute("psm_content_rating_type");
			m_psmContentRatingType = CheckoutParseRatingType(psmRatingType);
			m_psmStoreCategoryIdPrefix = reader.FindAttribute("psm_store_category_id_prefix");
			m_psmTitleIdPrefix = reader.FindAttribute("psm_title_id_prefix");
		}
	}

	reader.ResetBuffer();
}

int CheckoutStoreXmlParser::ParseXml(CheckoutXmlReader *reader)
{
	uint32_t spcId = 0;
	paf::string unusedA;
	paf::string mtrlId;
	paf::string unusedB;
	paf::string dataText;
	paf::string langText;
	bool isValid = true;

	while (reader->NextToken()) {
		int tokenType = reader->GetTokenType();
		if (tokenType == CHECKOUT_XML_TOKEN_TEXT)
			continue;

		paf::string tagName = reader->GetTagName();
		if (tagName == "nsx") {
			continue;
		} else if (tagName == "spc") {
			if (tokenType == CHECKOUT_XML_TOKEN_START_TAG)
				spcId = CheckoutParseUint(reader->FindAttribute("id"));
			else
				spcId = 0;
		} else if (tagName == "mtrl") {
			if (tokenType == CHECKOUT_XML_TOKEN_START_TAG) {
				unusedA = unusedB = dataText = langText = "";
				mtrlId = reader->FindAttribute("id");
				paf::string fromAttr = reader->FindAttribute("from");
				paf::string untilAttr = reader->FindAttribute("until");
				isValid = IsWithinDateRange(fromAttr, untilAttr);
			} else if (isValid) {
				if (spcId == 32769)
					ParseCountryInfo(dataText);
			}
		} else if (tagName == "data") {
			if (tokenType == CHECKOUT_XML_TOKEN_END_TAG)
				dataText = reader->GetText();
		} else if (tagName == "lang") {
			if (isValid && tokenType == CHECKOUT_XML_TOKEN_END_TAG) {
				langText = reader->GetText();
				if (!langText.empty()) {
					switch (spcId) {
					case 402:
					case 403:
					case 404:
					case 405:
					case 406:
					case 407: {
						int langId = sce_paf_atoi(langText.c_str());
						int sysLang = CheckoutGetLanguageIndex();
						bool matched = false;
						if (sysLang == 18 && langId == 1)
							matched = true;
						else if (sysLang == 17 && langId == 7)
							matched = true;
						else if (sysLang == langId)
							matched = true;

						if (matched) {
							paf::string decoded = CheckoutBase64Decode(dataText);
							m_legalTextMap.insert(paf::pair<int32_t, paf::string>(
								static_cast<int32_t>(spcId), decoded));
						}
						break;
					}
					default:
						break;
					}
				}
			}
		}
	}

	return 0;
}
