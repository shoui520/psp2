/*
 * SceStoreCheckoutPlugin: Omniture analytics manager and background reporter job
 * (0x81039778..0x8103C9BF, vtables 0x810A8BD0 / 0x810A8BEC).
 */
#include "checkout_analytics.h"
#include "checkout_manager.h"
#include "checkout_data.h"
#include "checkout_util.h"
#include "checkout_psm.h"
#include "checkout_psm_xml.h"
#include "checkout_paf_http.h"

#include <std/stdio.h>
#include <std/string.h>
#include <common/string_util.h>
#include <rtc/rtc.h>
#include <system/system.h>
#include <kernel.h>
#include <net.h>
#include <libnetctl.h>

PAF_VECTOR_NOINLINE_CLEAR(paf::common::SharedPtr<paf::job::JobItem>,
	paf::allocator<paf::common::SharedPtr<paf::job::JobItem> >)
PAF_VECTOR_NOINLINE_PUSH_BACK(paf::common::SharedPtr<paf::job::JobItem>,
	paf::allocator<paf::common::SharedPtr<paf::job::JobItem> >)

struct SceKernelOpenPsId {
	uint8_t id[16];
};

extern "C" {
int sceKernelGetOpenPsId(SceKernelOpenPsId *id);
int sceSha1Digest(const uint8_t *plain, uint32_t len, uint8_t *digest);
int SceNetCtl_C33D7374(int code, void *buf);
int SceNpManager_4110B787(int32_t *outReqId);
int SceNpManager_FDE78C74(int32_t reqId, void *outTokenBuf);
int SceNpManager_3907F96A(int32_t reqId);
int sceKernelGetSystemSwVersion(void *param);
int vshSblAimgrGetPscode(void *outPscode);
}

#define CHECKOUT_ANALYTICS_ERROR_INIT	((int32_t)0x80102280)

struct SceCheckoutSwVersion {
	uint32_t size;
	char versionStr[0x1C];
	uint32_t versionVal;
	uint32_t buildFlags;
};

struct SceCheckoutPscode {
	uint16_t companyCode;
	uint16_t productCode;
	uint16_t productSubCode;
	uint16_t factoryCode;
};

static CheckoutAnalyticsManager *s_analyticsManager = NULL;
static paf::string s_analyticsAccountId;
static paf::string s_analyticsRegion;
uint64_t g_checkoutTransactionId = 0;

static const char *const s_euOtherCountries[] = {
	"at", "ch", "cy", "gr", "hr", "ie", "in", "is", "mt", "pt", "si", "tr", NULL
};

static const char *const s_latamCountries[] = {
	"ar", "br", "cl", "co", "cr", "ec", "mx", "pa", "pe", "gt", "sv", "py",
	"hn", "bo", "uy", "ni", NULL
};

static const char *const s_xmlTemplates[34] = {
	"<?xml version=\"1.0\" encoding=\"UTF-8\"?>",
	"<request>",
	"<sc_xml_ver>1.0</sc_xml_ver>",
	"<reportSuiteID>%s</reportSuiteID>",
	"<visitorID>%s</visitorID>",
	"<pageURL></pageURL>",
	"<referrer></referrer>",
	"<ipAddress>%s</ipAddress>",
	"<userAgent>%s</userAgent>",
	"<timestamp>%s</timestamp>",
	"<events>%s</events>",
	"<products>%s</products>",
	"<server>%s</server>",
	"<pageName>%s</pageName><channel>%s</channel><eVar1>%s</eVar1>",
	"<eVar2>%s</eVar2><prop2>%s</prop2>",
	"<eVar3>%s</eVar3><prop3>%s</prop3>",
	"<eVar4>%s</eVar4><prop4>%s</prop4>",
	"<eVar16>%s</eVar16><prop16>%s</prop16>",
	"<eVar17>%s</eVar17><prop17>%s</prop17>",
	"<eVar18>%s</eVar18><prop18>%s</prop18>",
	"<eVar41>%s</eVar41><prop41>%s</prop41>",
	"<eVar68>%s</eVar68><prop68>%s</prop68>",
	"<prop69>%s</prop69>",
	"<eVar71>%s</eVar71><prop71>%s</prop71>",
	"<eVar72>%s</eVar72><prop72>%s</prop72>",
	"<eVar74>%s</eVar74><prop74>%s</prop74>",
	"<eVar75>%s</eVar75><prop75>%s</prop75>",
	"<list1></list1>",
	"<linkName></linkName>",
	"<linkType></linkType>",
	"<purchaseID>%s</purchaseID>",
	"<transactionID>%s</transactionID>",
	"<currencyCode>%s</currencyCode>",
	"</request>"
};

CheckoutAnalyticsManager *CheckoutAnalyticsManager::GetInstance()
{
	if (s_analyticsManager == NULL) {
		CheckoutAnalyticsManager *inst = new CheckoutAnalyticsManager();
		if (inst != NULL) {
			inst->m_manager = NULL;
			inst->m_busy = false;
		}
		s_analyticsManager = inst;
	}
	return s_analyticsManager;
}

void CheckoutAnalyticsManager::DestroyInstance()
{
	if (s_analyticsManager != NULL) {
		s_analyticsManager->m_queue.clear();
		delete s_analyticsManager;
		s_analyticsManager = NULL;
	}
}

void CheckoutAnalyticsManager::SetManager(CheckoutManager *manager)
{
	m_manager = manager;
}

void CheckoutAnalyticsManager::ClearQueue()
{
	m_queue.clear();
}

void CheckoutAnalyticsManager::Dispatch(paf::common::SharedPtr<paf::job::JobItem> job)
{
	m_busy = true;
	m_manager->EnqueueJob(job);
}

void CheckoutAnalyticsManager::PostJob(const paf::common::SharedPtr<paf::job::JobItem> &job)
{
	if (m_manager == NULL)
		return;
	if (m_busy)
		m_queue.push_back(job);
	else
		Dispatch(job);
}

void CheckoutAnalyticsManager::ProcessNext()
{
	paf::vector<paf::common::SharedPtr<paf::job::JobItem> >::iterator it = m_queue.begin();
	if (it != m_queue.end()) {
		Dispatch(*it);
		m_queue.erase(it);
	}
}

void CheckoutAnalyticsManager::OnJobFinished()
{
	m_busy = false;
	ProcessNext();
}

void CheckoutAnalyticsJobBase::Finish(int result)
{
	(void)result;
	CheckoutAnalyticsManager::GetInstance()->OnJobFinished();
}

void CheckoutAnalyticsJob::FormatDecimalPrice(paf::string &outPrice, uint32_t price,
	uint32_t decimals, const paf::string &decimalSep)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", static_cast<int64_t>(price));
	outPrice = buf;

	if (decimals == 0)
		return;

	while (outPrice.size() <= decimals) {
		paf::string zero("0");
		outPrice = zero + outPrice;
	}

	paf::string intPart = outPrice.substr(0, outPrice.size() - decimals);
	paf::string fracPart = outPrice.substr(outPrice.size() - decimals, paf::string::npos);
	outPrice = intPart;
	outPrice.append(decimalSep);
	outPrice.append(fracPart);
}

void CheckoutAnalyticsJob::BuildProductsString(paf::string &outProducts)
{
	outProducts.assign(NULL, 0);

	CheckoutCartData *cartData = CheckoutGetCartData();
	paf::vector<CheckoutCartItem *> items(cartData->m_items);
	uint32_t decimals = g_checkoutCurrencyDecimals;
	CheckoutSecureWString decSepCopy(g_checkoutDecimalLetter);
	paf::wstring decSepW(decSepCopy.c_str());
	paf::string decSep = CheckoutWstringToUtf8(decSepW);

	for (paf::vector<CheckoutCartItem *>::iterator it = items.begin();
	     it != items.end(); ++it) {
		if (!outProducts.empty())
			outProducts.append(",");

		CheckoutCartItem *item = *it;
		paf::string prodName(item->productNameRaw.c_str());
		paf::string prodNameOrig(prodName);

		static const paf::wstring bannedChars(
			L",\\&:;=\"'[]{}<>()~`*+-/.|!?@^$%#\x00AE\x2122\x00AB\x00BB");

		paf::wstring prodNameW = CheckoutUtf8ToUtf16(prodName);
		size_t pos = prodNameW.find_first_of(bannedChars.c_str(), 0, bannedChars.size());
		while (pos != paf::wstring::npos) {
			prodNameW.erase(pos, 1);
			pos = prodNameW.find_first_of(bannedChars.c_str(), 0, bannedChars.size());
		}
		if (!prodNameW.empty())
			prodName = CheckoutUtf16ToUtf8(prodNameW);
		else
			prodName.assign(NULL, 0);

		prodName = CheckoutToLower(prodName);
		prodName.append(":");
		prodName.append(item->skuId.c_str());

		paf::string entry;
		entry.append(";");
		entry.append(prodName);

		char qtyBuf[64];
		sce_paf_snprintf(qtyBuf, sizeof(qtyBuf), "%lld",
			static_cast<int64_t>(item->quantity));
		paf::string qtyStr(qtyBuf);
		entry.append(";");
		entry.append(qtyStr);

		paf::string priceStr;
		FormatDecimalPrice(priceStr, item->skuPrice, decimals, decSep);
		entry.append(";");
		entry.append(priceStr);
		entry.append(";");

		paf::string typeStr;
		paf::string psmList(g_checkoutPsmTitleId);
		if (CheckoutPsmIsInTitleList(item->skuId.c_str(), psmList.c_str())) {
			typeStr = "psm";
		} else if (item->skuType == 1) {
			typeStr = "game";
		} else if (item->skuType == 2) {
			typeStr = "movie";
		} else {
			typeStr = "etc";
		}
		entry.append(";evar8=");
		entry.append(typeStr);

		outProducts.append(entry);
	}
}

CheckoutAnalyticsJob::CheckoutAnalyticsJob(int32_t pageType, int32_t eventType)
	: CheckoutAnalyticsJobBase("AnalyticsJob"),
	  m_npAuthReqId(0),
	  m_pageName(),
	  m_eventType(eventType),
	  m_pageType(pageType),
	  m_transactionId(0),
	  m_currencyCode(""),
	  m_products(""),
	  m_errorCode(0)
{
	paf::string modelPrefix;
	const char *modelName = (paf::system::Model::GetType() == 0) ? "vita" : "pstv";
	modelPrefix = modelName;
	modelPrefix.append(":");

	paf::string storePrefix("store:");
	paf::string ingamePrefix;
	if (g_checkoutMode == 3)
		ingamePrefix = "ingame:";

	paf::string pageSuffix;
	switch (m_pageType) {
	case 0:
		pageSuffix = "home";
		break;
	case 1:
		pageSuffix = "search";
		break;
	case 2:
		pageSuffix = "searc_results";
		break;
	case 3:
		pageSuffix = "buy_now";
		break;
	case 4:
		pageSuffix = "purchase_confirmation";
		break;
	case 5:
		pageSuffix = "purchase_thank_you";
		BuildProductsString(m_products);
		m_currencyCode = g_checkoutCurrencyCode;
		m_transactionId = g_checkoutTransactionId;
		break;
	case 6:
		pageSuffix = "download";
		break;
	case 7:
		pageSuffix = "error";
		break;
	case 8:
		pageSuffix = "wallet:add_funds";
		break;
	case 9:
		pageSuffix = "wallet:redeem_code";
		break;
	case 10:
		pageSuffix = "wallet:code_value_confirm";
		break;
	case 11:
		pageSuffix = "wallet:select_amount";
		break;
	case 12:
		pageSuffix = "wallet:amount_funds_confirm";
		break;
	case 13:
		pageSuffix = "wallet:funds_added";
		break;
	case 14:
		pageSuffix = "wallet:credit_card:billing_information";
		break;
	case 15:
		pageSuffix = "wallet:credit_card:added";
		break;
	case 16:
		pageSuffix = "wallet:credit_card:removed";
		break;
	default:
		break;
	}

	m_pageName = modelPrefix + storePrefix + ingamePrefix + pageSuffix;
}

CheckoutAnalyticsJob::CheckoutAnalyticsJob(int32_t errorCode)
	: CheckoutAnalyticsJobBase("AnalyticsJob"),
	  m_npAuthReqId(0),
	  m_pageName(),
	  m_eventType(0),
	  m_pageType(7),
	  m_transactionId(0),
	  m_currencyCode(""),
	  m_products(""),
	  m_errorCode(errorCode)
{
	paf::string modelPrefix;
	const char *modelName = (paf::system::Model::GetType() == 0) ? "vita" : "pstv";
	modelPrefix = modelName;
	modelPrefix.append(":");

	paf::string storePrefix("store:");
	paf::string errorSuffix("error");
	m_pageName = modelPrefix + storePrefix + errorSuffix;
}

void CheckoutAnalyticsJob::Cancel()
{
}

void CheckoutAnalyticsJob::BuildRegionString(paf::string &outRegion)
{
	const char *africa[] = { "za", NULL };
	const char *anz[] = { "au", "nz", NULL };
	const char *benelux[] = { "be", "lu", "nl", NULL };
	const char *china[] = { "cn", NULL };
	const char *eastEurope[] = { "bg", "cz", "hu", "pl", "ro", "ru", "sk", "ua", NULL };
	const char *efigs[] = { "de", "es", "fr", "gb", "it", NULL };
	const char *euOther[13];
	const char *latam[17];
	sce_paf_memcpy(euOther, s_euOtherCountries, sizeof(euOther));
	sce_paf_memcpy(latam, s_latamCountries, sizeof(latam));
	const char *middleEast[] = { "ae", "bh", "il", "kw", "lb", "om", "qa", "sa", NULL };
	const char *nordics[] = { "dk", "fi", "no", "se", NULL };
	const char *sceh[] = { "hk", "id", "my", "sg", "th", "tw", NULL };
	const char *scej[] = { "jp", NULL };
	const char *scek[] = { "kr", NULL };
	const char *usca[] = { "ca", "us", NULL };

	struct RegionEntry {
		const char *name;
		const char **countries;
	};
	RegionEntry table[] = {
		{ "africa", africa },
		{ "anz", anz },
		{ "benelux", benelux },
		{ "china", china },
		{ "eastern europe", eastEurope },
		{ "efigs", efigs },
		{ "europe other", euOther },
		{ "latam", latam },
		{ "middle east", middleEast },
		{ "nordics", nordics },
		{ "sceh", sceh },
		{ "scej", scej },
		{ "scek", scek },
		{ "usca", usca },
		{ NULL, NULL }
	};

	paf::string country(g_checkoutSessionCountry);
	paf::string regionName;
	for (int i = 0; table[i].name != NULL && regionName.empty(); ++i) {
		for (int j = 0; table[i].countries[j] != NULL; ++j) {
			if (country == table[i].countries[j])
				regionName = table[i].name;
		}
	}

	if (!regionName.empty()) {
		outRegion = regionName;
		outRegion.append("-");
	} else {
		outRegion.assign(NULL, 0);
	}
	outRegion.append(g_checkoutSessionCountry);
	outRegion.append("-");
	outRegion.append(g_checkoutSessionLanguage);
}

void CheckoutAnalyticsJob::ExtractChannel(const paf::string &pageName, paf::string &outChannel)
{
	size_t pos = 0;
	for (int i = 0; i < 3; ++i) {
		if (pos >= pageName.size())
			break;
		pos = pageName.find(":", pos);
		outChannel = pageName.substr(0, pos);
		++pos;
	}
}

void CheckoutAnalyticsJob::BuildEventsString(paf::string &outEvents)
{
	if (m_eventType >= 0 && m_eventType < 6) {
		const char *names[6] = {
			"event1", "event2", "event5", "event6", "event17", "event18"
		};
		outEvents = names[m_eventType];
	}
	if (m_pageType == 5 && m_eventType == 0)
		outEvents.append(",purchase");
}

void CheckoutAnalyticsJob::BuildReportSuiteId(paf::string &outSuiteId)
{
	paf::string model;
	const char *modelName = (paf::system::Model::GetType() == 0) ? "vita" : "pstv";
	model = modelName;

	paf::string base = CheckoutFormatString("sne%sstore", model.c_str());
	paf::string npEnv(g_checkoutNpEnv);
	bool isProd = (npEnv == "np");
	paf::string country(g_checkoutSessionCountry);
	paf::string jpSuffix;

	if (isProd) {
		outSuiteId = base + country;
		outSuiteId.append(",snevitastoreglobal-uat");
		jpSuffix = ",snestorescej-uat";
	} else {
		outSuiteId = base + paf::string("-dev");
		jpSuffix = ",sneglobal-e1";
	}

	if (country == "jp")
		outSuiteId.append(jpSuffix);
}

void CheckoutAnalyticsJob::BuildVisitorId(paf::string &outVisitorId)
{
	outVisitorId.assign(NULL, 0);

	SceKernelOpenPsId openPsId;
	sce_paf_memset(&openPsId, 0, sizeof(openPsId));
	if (sceKernelGetOpenPsId(&openPsId) == 0) {
		uint8_t digest[20];
		sce_paf_memset(digest, 0, sizeof(digest));
		if (sceSha1Digest(reinterpret_cast<const uint8_t *>(&openPsId),
				  sizeof(openPsId), digest) == 0) {
			static const char hexChars[16] = {
				'0', '1', '2', '3', '4', '5', '6', '7',
				'8', '9', 'A', 'B', 'C', 'D', 'E', 'F'
			};
			for (int i = 0; i < 20; ++i) {
				outVisitorId.append(1, hexChars[digest[i] >> 4]);
				outVisitorId.append(1, hexChars[digest[i] & 0x0F]);
			}
		}
	}
}

bool CheckoutAnalyticsJob::BuildRequestXml(paf::string &outXml)
{
	const char *templates[34];
	sce_paf_memcpy(templates, s_xmlTemplates, sizeof(templates));

	outXml.assign(NULL, 0);

	paf::string line;
	paf::string visitorId;
	BuildVisitorId(visitorId);

	paf::string model;
	const char *modelName = (paf::system::Model::GetType() == 0) ? "vita" : "pstv";
	model = modelName;

	paf::string timestamp;
	timestamp.assign(NULL, 0);

	paf::rtc::Tick tick;
	if (paf::rtc::GetCurrentNetworkTick(&tick) != 0)
		paf::rtc::GetCurrentTick(&tick);

	char rfcBuf[64];
	sce_paf_memset(rfcBuf, 0, sizeof(rfcBuf));
	if (paf::rtc::FormatRFC3339(rfcBuf, &tick, 0) != 0)
		return false;

	timestamp = rfcBuf;

	for (int i = 0; i < 34; ++i) {
		line.assign(NULL, 0);
		switch (i) {
		case 3: {
			paf::string suiteId;
			BuildReportSuiteId(suiteId);
			line = CheckoutFormatString(templates[i], suiteId.c_str());
			break;
		}
		case 4: {
			paf::string vid = s_analyticsAccountId;
			if (vid.empty())
				vid = visitorId;
			if (vid.empty())
				continue;
			line = CheckoutFormatString(templates[i], vid.c_str());
			break;
		}
		case 5:
		case 6:
		case 18:
		case 19:
		case 20:
		case 21:
		case 27:
		case 28:
		case 29:
			continue;
		case 7: {
			SceNetCtlNatInfo natInfo;
			sce_paf_memset(&natInfo, 0, sizeof(natInfo));
			natInfo.size = sizeof(natInfo);
			char ipBuf[16];
			if (sceNetCtlGetNatInfo(&natInfo) < 0 ||
			    sceNetInetNtop(SCE_NET_AF_INET, &natInfo.mapped_addr,
					   ipBuf, sizeof(ipBuf)) == NULL) {
				continue;
			}
			line = CheckoutFormatString(templates[i], ipBuf);
			break;
		}
		case 8:
		case 23:
			if (visitorId.empty())
				continue;
			line = CheckoutFormatString(templates[i], visitorId.c_str());
			break;
		case 9: {
			char dot = '.';
			size_t dotPos = timestamp.find_last_of(&dot, paf::string::npos, 1);
			paf::string ts = timestamp.substr(0, dotPos);
			ts.append("Z");
			line = CheckoutFormatString(templates[i], ts.c_str());
			break;
		}
		case 10: {
			paf::string events;
			BuildEventsString(events);
			line = CheckoutFormatString(templates[i], events.c_str());
			break;
		}
		case 11: {
			if (m_products.empty())
				continue;
			paf::common::String formatted;
			formatted.SetFormattedString(templates[i], m_products.c_str());
			line = formatted.GetString();
			break;
		}
		case 12:
			line = CheckoutFormatString(templates[i], model.c_str());
			break;
		case 13: {
			if (m_pageName.empty())
				continue;
			paf::string page = m_pageName;
			paf::string channel;
			paf::string pageVar;
			if (m_eventType == 0) {
				ExtractChannel(page, channel);
				pageVar = page;
			}
			paf::common::String formatted;
			formatted.SetFormattedString(templates[i],
				page.c_str(), channel.c_str(), pageVar.c_str());
			line = formatted.GetString();
			break;
		}
		case 14:
			if (s_analyticsRegion.empty())
				BuildRegionString(s_analyticsRegion);
			line = CheckoutFormatString(templates[i], s_analyticsRegion.c_str());
			break;
		case 15: {
			paf::string state("signed_in");
			line = CheckoutFormatString(templates[i], state.c_str());
			break;
		}
		case 16: {
			if (!CheckoutIsAccountSuspended())
				continue;
			paf::string plus("plususer");
			line = CheckoutFormatString(templates[i], plus.c_str());
			break;
		}
		case 17: {
			if (m_errorCode == 0)
				continue;
			paf::string errHex = CheckoutFormatString("%x", m_errorCode);
			line = CheckoutFormatString(templates[i], errHex.c_str());
			break;
		}
		case 22:
			line = CheckoutFormatString(templates[i], timestamp.c_str());
			break;
		case 24: {
			paf::string storeTag = model;
			storeTag.append(":store");
			line = CheckoutFormatString(templates[i], storeTag.c_str());
			break;
		}
		case 25: {
			SceCheckoutSwVersion swVer;
			sce_paf_memset(&swVer, 0, sizeof(swVer));
			swVer.size = sizeof(swVer);
			sceKernelGetSystemSwVersion(&swVer);
			SceCheckoutPscode pscode;
			vshSblAimgrGetPscode(&pscode);
			paf::string verStr = CheckoutFormatString("%s:%d:%d",
				swVer.versionStr, pscode.productCode, pscode.productSubCode);
			line = CheckoutFormatString(templates[i], verStr.c_str());
			break;
		}
		case 26:
			if (s_analyticsAccountId.empty())
				continue;
			line = CheckoutFormatString(templates[i], s_analyticsAccountId.c_str());
			break;
		case 30: {
			if (m_pageType != 5)
				continue;
			char idBuf[64];
			sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld",
				static_cast<int64_t>(m_transactionId));
			paf::string idStr(idBuf);
			line = CheckoutFormatString(templates[i], idStr.c_str());
			break;
		}
		case 31: {
			if (m_pageType != 5)
				continue;
			paf::string txId("pur:");
			char idBuf[64];
			sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld",
				static_cast<int64_t>(m_transactionId));
			txId.append(idBuf);
			line = CheckoutFormatString(templates[i], txId.c_str());
			break;
		}
		case 32:
			if (m_currencyCode.empty())
				continue;
			line = CheckoutFormatString(templates[i], m_currencyCode.c_str());
			break;
		default:
			line = templates[i];
			break;
		}
		outXml.append(line);
	}

	return !outXml.empty();
}

int32_t CheckoutAnalyticsJob::FetchAccountId()
{
	int32_t reqId = 0;
	int32_t ret = SceNpManager_4110B787(&reqId);
	if (ret >= 0) {
		m_npAuthReqId = reqId;
		ret = SceNpManager_FDE78C74(reqId, m_accessToken);
		m_npAuthReqId = 0;
		SceNpManager_3907F96A(reqId);
	}
	if (ret < 0)
		return ret;

	CheckoutPafHttpClient client;
	if (!client.Reset())
		return CHECKOUT_ANALYTICS_ERROR_INIT;

	paf::string token(m_accessToken);
	paf::string authVal = paf::string("Bearer ") + token;
	client.m_headers[paf::string("Authorization")] = authVal;

	paf::string url = CheckoutFormatString(
		"https://commerce.api.%s.km.playstation.net/commerce/api/v1/users/me/account/id",
		g_checkoutNpEnv);
	ret = client.Get(url, 0, 0x40000000, 0x25);
	if (ret == 0) {
		s_analyticsAccountId = static_cast<const char *>(client.m_buf);
		size_t colonPos = s_analyticsAccountId.find(":");
		if (colonPos != paf::string::npos)
			s_analyticsAccountId = s_analyticsAccountId.substr(colonPos + 2, paf::string::npos);
		size_t quotePos = s_analyticsAccountId.find('"');
		if (quotePos != paf::string::npos)
			s_analyticsAccountId = s_analyticsAccountId.substr(0, quotePos);
	}
	client.Clear();
	return ret;
}

int CheckoutAnalyticsJob::Run()
{
	paf::string url;
	uint32_t netInfo[64];
	sce_paf_memset(netInfo, 0, sizeof(netInfo));
	SceNetCtl_C33D7374(2, netInfo);
	if (netInfo[0] == 2)
		return 0;

	if (s_analyticsAccountId.empty())
		FetchAccountId();

	CheckoutPafHttpClient client;
	if (!client.Reset())
		return CHECKOUT_ANALYTICS_ERROR_INIT;

	client.m_headers[paf::string("Content-Type")] = paf::string("text/xml");
	url = "https://sonynetworkentertainment.d1.sc.omtrdc.net/b/ss//6";

	paf::string xmlBody;
	if (!BuildRequestXml(xmlBody))
		return CHECKOUT_ANALYTICS_ERROR_INIT;

	int32_t ret = client.Post(url, xmlBody.c_str(), xmlBody.size(),
		0, 0x40000000, 0x25);
	client.Clear();
	return ret;
}
