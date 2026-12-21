/*
 * tel_general_logic_netctl.cpp: Product-operator policy subclasses and factory
 * for telephony_plugin (3.650.011-CEX: 0x8125F374..0x8125F4AF, 0x81260038..0x81261067).
 */

#include <string.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include "src/livespace_db/lsdb_keys.h"
#include "tel_general_internal.h"

extern "C" void *_ZnwjPN3paf6memory13HeapAllocatorE(size_t size, void *allocator);

namespace telephony {

namespace {

static const int kTelErrNetCtlNotSupported = (int)0x80AF0004u;
static const int kTelErrNetCtlInvalidArg = (int)0x80AF008Fu;
static const int kTelAttrTargetOperator = 393218;
static const int kTelAttrApnName = 131076;
static const char kDefaultUpdateListUrl[] = "http://upd.bf1.jp/update3/psp2-updatelist.xml";
static const char kCanadaUpdateListUrl[] = "http://upd.bf1.jp/update3/psp2-updatelist-ca.xml";
static const char kDocomoPreApn[] = "pre.dcm.ne.jp";
static const char kDocomoHsPreApn[] = "hs.pre.dcm.ne.jp";

struct PlmnPair {
	SceUInt16 mcc;
	SceUInt16 mnc;
};

/* 0x81515FE4: AT&T SIM/roaming PLMN table (10 entries) */
static const PlmnPair kAttPlmnTable[10] = {
	{ 311, 180 },
	{ 310, 410 },
	{ 310, 150 },
	{ 310, 170 },
	{ 310, 380 },
	{ 310, 560 },
	{ 310, 680 },
	{ 310, 70 },
	{ 310, 980 },
	{ 310, 90 }
};

static bool checkDocomoPrepaidApn(bool *outIsPre)
{
	TelAttributeValue attr(kTelAttrApnName);
	TelephonyResult res = TelAttributeManager::GetInstance()->GetAttribute(&attr);
	paf::string apn;
	if (res.GetCode() == 0)
		apn = attr.stringValue;

	if (apn.c_str()[0] == 'p' && sce_paf_strcmp(apn.c_str(), kDocomoPreApn) == 0) {
		*outIsPre = true;
		return true;
	}
	if (apn.c_str()[0] == 'h' && sce_paf_strcmp(apn.c_str(), kDocomoHsPreApn) == 0) {
		*outIsPre = false;
		return true;
	}
	*outIsPre = false;
	return false;
}

class TelGeneralLogicNetCtlBase : public TelGeneralLogicNetCtl {
public:
	explicit TelGeneralLogicNetCtlBase(TelBbmcAdapterInterface *bbmcAdapter)
		: m_bbmcAdapter(bbmcAdapter),
		  m_activationState(0)
	{
	}

	virtual TelephonyResult SetBbmcAdapter(TelBbmcAdapterInterface *bbmcAdapter)
	{
		m_bbmcAdapter = bbmcAdapter;
		return TelephonyResult();
	}

	virtual TelephonyResult Initialize()
	{
		return TelephonyResult();
	}

	virtual TelephonyResult SetSimActivationState(const int *activationState)
	{
		(void)activationState;
		return TelephonyResult();
	}

	virtual TelephonyResult GetSimActivationState(int *outActivationState)
	{
		*outActivationState = m_activationState;
		return TelephonyResult();
	}

	virtual bool IsSimCardMatchOperator(const TelephonyPlmn &plmn)
	{
		(void)plmn;
		return true;
	}

	virtual TelephonyResult IsApnMatchOperator(const paf::vector<TelephonyPlmn> &plmns,
						   bool *outMatched)
	{
		(void)plmns;
		*outMatched = true;
		return TelephonyResult();
	}

	virtual TelephonyResult IsOperatorRestrictedApn(const paf::vector<TelephonyPlmn> &plmns,
							bool *outRestricted)
	{
		(void)plmns;
		*outRestricted = false;
		return TelephonyResult();
	}

	virtual TelephonyResult UpdateRoamingOverride()
	{
		return TelephonyResult();
	}

	virtual TelephonyResult IsDomesticRoamingAllowed(bool *outAllowed)
	{
		TelephonyResult result;
		*outAllowed = false;
		return result;
	}

	virtual TelephonyResult IsApnEditAllowed(bool *outAllowed)
	{
		*outAllowed = true;
		return TelephonyResult();
	}

	virtual TelephonyResult IsManualOperatorSelectionAllowed(bool *outAllowed)
	{
		*outAllowed = true;
		return TelephonyResult();
	}

	virtual TelephonyResult CheckContentDownloadAllowed(int serviceType)
	{
		switch (serviceType) {
		case 1:
		case 2:
		case 3:
		case 4:
		case 5:
			return TelephonyResult();
		default:
			return TelephonyResult(kTelErrNetCtlInvalidArg);
		}
	}

	virtual TelephonyResult GetDownloadSizeLimit(unsigned int serviceType,
						     SceInt64 *outLimitBytes);

	virtual TelephonyResult CheckRoamingDownloadAllowed(unsigned int serviceType)
	{
		TelephonyResult result;
		switch (serviceType) {
		case 2:
		case 3:
		case 4:
		case 5:
			result.SetCode(kTelErrNetCtlNotSupported);
			return result;
		default:
			result.SetCode(kTelErrNetCtlInvalidArg);
			return result;
		}
	}

	virtual TelephonyResult GetUpdateListUrl(paf::string *outUrl)
	{
		outUrl->assign(kDefaultUpdateListUrl, sce_paf_strlen(kDefaultUpdateListUrl));
		return TelephonyResult();
	}

protected:
	TelBbmcAdapterInterface *m_bbmcAdapter;
	int m_activationState;
};

TelephonyResult TelGeneralLogicNetCtlBase::GetDownloadSizeLimit(unsigned int serviceType,
								SceInt64 *outLimitBytes)
{
	TelephonyResult result;
	switch (serviceType) {
	case 2:
	case 3:
	case 4:
	case 5:
		*outLimitBytes = 0x7FFFFFFFFFFFFFFFLL;
		return result;
	default:
		result.SetCode(kTelErrNetCtlInvalidArg);
		return result;
	}
}

/* Case 4: Vodafone (0x81260678, vtable 0x815396E8) */
class TelGeneralLogicNetCtlVodafone : public TelGeneralLogicNetCtlBase {
public:
	explicit __attribute__((noinline)) TelGeneralLogicNetCtlVodafone(TelBbmcAdapterInterface *bbmcAdapter)
		: TelGeneralLogicNetCtlBase(bbmcAdapter)
	{
	}

	virtual TelephonyResult GetOperatorAppTitleId(const char **outTitleId)
	{
		*outTitleId = "NPXS10040";
		return TelephonyResult();
	}

	virtual TelephonyResult GetUpdateListUrl(paf::string *outUrl)
	{
		outUrl->assign(kDefaultUpdateListUrl, sce_paf_strlen(kDefaultUpdateListUrl));
		return TelephonyResult();
	}
};

/* Case 5: Canada (0x8126076C, vtable 0x81539744) */
class TelGeneralLogicNetCtlCanada : public TelGeneralLogicNetCtlBase {
public:
	explicit __attribute__((noinline)) TelGeneralLogicNetCtlCanada(TelBbmcAdapterInterface *bbmcAdapter)
		: TelGeneralLogicNetCtlBase(bbmcAdapter)
	{
	}

	virtual TelephonyResult IsApnEditAllowed(bool *outAllowed)
	{
		TelephonyResult result;
		*outAllowed = false;
		return result;
	}

	virtual TelephonyResult IsManualOperatorSelectionAllowed(bool *outAllowed)
	{
		TelephonyResult result;
		*outAllowed = false;
		return result;
	}

	virtual TelephonyResult GetOperatorAppTitleId(const char **outTitleId)
	{
		*outTitleId = "NPXS10044";
		return TelephonyResult();
	}

	virtual TelephonyResult GetUpdateListUrl(paf::string *outUrl)
	{
		outUrl->assign(kCanadaUpdateListUrl, sce_paf_strlen(kCanadaUpdateListUrl));
		return TelephonyResult();
	}
};

/* Default (0x812607F8, vtable 0x815397A0) */
class TelGeneralLogicNetCtlDefault : public TelGeneralLogicNetCtlBase {
public:
	explicit __attribute__((noinline)) TelGeneralLogicNetCtlDefault(TelBbmcAdapterInterface *bbmcAdapter)
		: TelGeneralLogicNetCtlBase(bbmcAdapter)
	{
	}

	virtual TelephonyResult GetOperatorAppTitleId(const char **outTitleId)
	{
		*outTitleId = "NPXS10043";
		return TelephonyResult();
	}

	virtual TelephonyResult CheckContentDownloadAllowed(int serviceType)
	{
		switch (serviceType) {
		case 1:
		case 3:
		case 4:
		case 5:
			return TelephonyResult();
		case 2:
			return TelephonyResult(kTelErrNetCtlNotSupported);
		default:
			return TelephonyResult(kTelErrNetCtlInvalidArg);
		}
	}

	virtual TelephonyResult GetDownloadSizeLimit(unsigned int serviceType,
						     SceInt64 *outLimitBytes)
	{
		if (serviceType == 2) {
			*outLimitBytes = 0;
			return TelephonyResult(kTelErrNetCtlNotSupported);
		}
		if (serviceType >= 3 && serviceType <= 5) {
			*outLimitBytes = 20971520LL;
			return TelephonyResult();
		}
		return TelephonyResult(kTelErrNetCtlInvalidArg);
	}

	virtual TelephonyResult GetUpdateListUrl(paf::string *outUrl)
	{
		outUrl->assign(kDefaultUpdateListUrl, sce_paf_strlen(kDefaultUpdateListUrl));
		return TelephonyResult();
	}
};

/* Case 2: Docomo (0x81260884, vtable 0x815397FC) */
class TelGeneralLogicNetCtlDocomo : public TelGeneralLogicNetCtlBase {
public:
	explicit __attribute__((noinline)) TelGeneralLogicNetCtlDocomo(TelBbmcAdapterInterface *bbmcAdapter)
		: TelGeneralLogicNetCtlBase(bbmcAdapter)
	{
	}

	virtual TelephonyResult IsApnEditAllowed(bool *outAllowed)
	{
		TelephonyResult result;
		*outAllowed = false;
		return result;
	}

	virtual TelephonyResult IsManualOperatorSelectionAllowed(bool *outAllowed)
	{
		TelephonyResult result;
		*outAllowed = false;
		return result;
	}

	virtual TelephonyResult GetOperatorAppTitleId(const char **outTitleId)
	{
		*outTitleId = NULL;
		return TelephonyResult(kTelErrNetCtlNotSupported);
	}

	virtual TelephonyResult CheckContentDownloadAllowed(int serviceType)
	{
		bool isPre = false;
		checkDocomoPrepaidApn(&isPre);
		switch (serviceType) {
		case 1:
			return TelephonyResult(kTelErrNetCtlNotSupported);
		case 2:
			if (isPre)
				return TelephonyResult(kTelErrNetCtlNotSupported);
			return TelephonyResult();
		case 3:
		case 4:
		case 5:
			return TelephonyResult();
		default:
			return TelephonyResult(kTelErrNetCtlInvalidArg);
		}
	}

	virtual TelephonyResult GetDownloadSizeLimit(unsigned int serviceType,
						     SceInt64 *outLimitBytes)
	{
		bool isPre = false;
		checkDocomoPrepaidApn(&isPre);
		if (serviceType == 2) {
			if (isPre) {
				*outLimitBytes = 0;
				return TelephonyResult(kTelErrNetCtlNotSupported);
			}
			*outLimitBytes = 0x7FFFFFFFFFFFFFFFLL;
			return TelephonyResult();
		}
		if (serviceType >= 3 && serviceType <= 5) {
			*outLimitBytes = isPre ? 52428800LL : 0x7FFFFFFFFFFFFFFFLL;
			return TelephonyResult();
		}
		return TelephonyResult(kTelErrNetCtlInvalidArg);
	}

	virtual TelephonyResult CheckRoamingDownloadAllowed(unsigned int serviceType)
	{
		bool isPre = false;
		bool matched = checkDocomoPrepaidApn(&isPre);
		if (serviceType >= 2 && serviceType <= 5) {
			if (matched)
				return TelephonyResult(kTelErrNetCtlNotSupported);
			return TelephonyResult();
		}
		return TelephonyResult(kTelErrNetCtlInvalidArg);
	}

	virtual TelephonyResult GetUpdateListUrl(paf::string *outUrl)
	{
		outUrl->assign(kDefaultUpdateListUrl, sce_paf_strlen(kDefaultUpdateListUrl));
		return TelephonyResult();
	}
};

/* Case 6: RegionAlt (0x81260C38, vtable 0x81539858) */
class TelGeneralLogicNetCtlRegionAlt : public TelGeneralLogicNetCtlBase {
public:
	explicit __attribute__((noinline)) TelGeneralLogicNetCtlRegionAlt(TelBbmcAdapterInterface *bbmcAdapter)
		: TelGeneralLogicNetCtlBase(bbmcAdapter)
	{
	}

	virtual TelephonyResult GetOperatorAppTitleId(const char **outTitleId)
	{
		*outTitleId = "NPXS10045";
		return TelephonyResult();
	}

	virtual TelephonyResult GetUpdateListUrl(paf::string *outUrl)
	{
		outUrl->assign(kDefaultUpdateListUrl, sce_paf_strlen(kDefaultUpdateListUrl));
		return TelephonyResult();
	}
};

/* Case 1: AT&T (0x81260CC4, vtable 0x815398B4) */
class TelGeneralLogicNetCtlAtt : public TelGeneralLogicNetCtlBase {
public:
	explicit __attribute__((noinline)) TelGeneralLogicNetCtlAtt(TelBbmcAdapterInterface *bbmcAdapter)
		: TelGeneralLogicNetCtlBase(bbmcAdapter),
		  m_domesticRoaming(false)
	{
		m_activationState = 1;
	}

	virtual TelephonyResult SetSimActivationState(const int *activationState)
	{
		m_activationState = *activationState;
		return TelephonyResult();
	}

	virtual bool IsSimCardMatchOperator(const TelephonyPlmn &plmn)
	{
		int op = TEL_OPERATOR_ATT;
		return telIsPlmnSupportedByOperator(op, plmn);
	}

	virtual TelephonyResult IsApnMatchOperator(const paf::vector<TelephonyPlmn> &plmns,
						   bool *outMatched)
	{
		*outMatched = false;
		TelAttributeValue attr(kTelAttrApnName);
		TelephonyResult res = TelAttributeManager::GetInstance()->GetAttribute(&attr);
		if (res.GetCode() != 0)
			return res;
		if (telIsApnInOperatorPlmnList(attr.stringValue, plmns))
			*outMatched = true;
		return TelephonyResult();
	}

	virtual TelephonyResult UpdateRoamingOverride()
	{
		m_domesticRoaming = false;
		TelephonyPlmn plmn;
		TelephonyResult res = m_bbmcAdapter->GetHomePlmn(&plmn);
		if (res.GetCode() == 0) {
			bool matched = false;
			for (size_t i = 0; i < 10; ++i) {
				if (kAttPlmnTable[i].mcc == plmn.GetMcc() &&
				    kAttPlmnTable[i].mnc == plmn.GetMnc()) {
					matched = true;
					break;
				}
			}
			m_domesticRoaming = matched;
		}
		return res;
	}

	virtual TelephonyResult IsDomesticRoamingAllowed(bool *outAllowed)
	{
		*outAllowed = m_domesticRoaming;
		return TelephonyResult();
	}

	virtual TelephonyResult IsApnEditAllowed(bool *outAllowed)
	{
		TelephonyResult result;
		*outAllowed = false;
		return result;
	}

	virtual TelephonyResult IsManualOperatorSelectionAllowed(bool *outAllowed)
	{
		TelephonyResult result;
		*outAllowed = false;
		return result;
	}

	virtual TelephonyResult GetOperatorAppTitleId(const char **outTitleId)
	{
		*outTitleId = "NPXS10041";
		return TelephonyResult();
	}

	virtual TelephonyResult CheckContentDownloadAllowed(int serviceType)
	{
		switch (serviceType) {
		case 1:
		case 3:
		case 4:
		case 5:
			return TelephonyResult();
		case 2:
			return TelephonyResult(kTelErrNetCtlNotSupported);
		default:
			return TelephonyResult(kTelErrNetCtlInvalidArg);
		}
	}

	virtual TelephonyResult GetDownloadSizeLimit(unsigned int serviceType,
						     SceInt64 *outLimitBytes)
	{
		if (serviceType == 2) {
			*outLimitBytes = 0;
			return TelephonyResult(kTelErrNetCtlNotSupported);
		}
		if (serviceType >= 3 && serviceType <= 5) {
			*outLimitBytes = 20971520LL;
			return TelephonyResult();
		}
		return TelephonyResult(kTelErrNetCtlInvalidArg);
	}

private:
	bool m_domesticRoaming;
};

} /* namespace */

/* 0x81260038 */
TelephonyResult telGetProductTargetOperator(int *outOperator)
{
	TelAttributeValue attr(kTelAttrTargetOperator);
	TelephonyResult res = TelAttributeManager::GetInstance()->GetAttribute(&attr);
	if (res.GetCode() == 0)
		*outOperator = attr.intValue;
	return res;
}

/* 0x812600EC */
TelephonyResult telLoadSupportedOperatorPlmns(paf::vector<TelephonyPlmn> *outPlmns)
{
	outPlmns->clear();
	int operatorId = 0;
	TelephonyResult res = telGetProductTargetOperator(&operatorId);
	if (res.GetCode() != 0)
		return res;

	TelephonyPlmn emptyPlmn;
	TelOperatorProfileFactory factory(operatorId, emptyPlmn, 1);
	paf::vector<TelOperatorProfile> profiles;
	res = factory.LoadProfiles(&profiles);
	if (res.GetCode() != 0)
		return TelephonyResult();

	res = factory.LoadSupportedPlmns(outPlmns);
	if (res.GetCode() != 0 || outPlmns->size() == 0)
		return TelephonyResult();
	return res;
}

/* 0x81260350 */
bool telIsPlmnSupportedByOperator(int operatorId, const TelephonyPlmn &plmn)
{
	paf::vector<TelOperatorProfile> profiles;
	TelOperatorProfileFactory factory(operatorId, plmn, 0);
	TelephonyResult res = factory.LoadProfiles(&profiles);
	if (res.GetCode() != 0)
		return false;
	return profiles.size() != 0;
}

/* 0x81260420 */
bool telIsApnInOperatorPlmnList(const paf::string &apnName,
				const paf::vector<TelephonyPlmn> &plmns)
{
	TelApnInfoListUtil util;
	for (size_t i = 0; i < plmns.size(); ++i) {
		TelApnInfoList list;
		TelephonyResult res = util.LoadForPlmn(plmns[i], &list);
		if (res.GetCode() != 0)
			continue;
		if (list.ContainsApnName(apnName))
			return true;
	}
	return false;
}

/* 0x8125F374 */
TelephonyResult TelGeneralLogicNetCtlFactory::Create(TelBbmcAdapterInterface *bbmcAdapter,
						     TelGeneralLogicNetCtl **outNetCtl)
{
	int operatorId = 0;
	TelephonyResult res = telGetProductTargetOperator(&operatorId);
	if (res.GetCode() != 0)
		operatorId = 0;

	void *mem = _ZnwjPN3paf6memory13HeapAllocatorE(72, telGetAllocator());
	TelGeneralLogicNetCtl *netCtl = NULL;
	switch (operatorId) {
	case TEL_OPERATOR_ATT:
		if (mem != NULL)
			netCtl = new (mem) TelGeneralLogicNetCtlAtt(bbmcAdapter);
		break;
	case TEL_OPERATOR_DOCOMO:
		if (mem != NULL)
			netCtl = new (mem) TelGeneralLogicNetCtlDocomo(bbmcAdapter);
		break;
	case TEL_OPERATOR_VODAFONE:
		if (mem != NULL)
			netCtl = new (mem) TelGeneralLogicNetCtlVodafone(bbmcAdapter);
		break;
	case TEL_OPERATOR_CANADA:
		if (mem != NULL)
			netCtl = new (mem) TelGeneralLogicNetCtlCanada(bbmcAdapter);
		break;
	case TEL_OPERATOR_REGION_ALT:
		if (mem != NULL)
			netCtl = new (mem) TelGeneralLogicNetCtlRegionAlt(bbmcAdapter);
		break;
	default:
		if (mem != NULL)
			netCtl = new (mem) TelGeneralLogicNetCtlDefault(bbmcAdapter);
		break;
	}
	*outNetCtl = netCtl;
	return res;
}

/* 0x8125F494 */
TelephonyResult TelGeneralLogicNetCtlFactory::Destroy(TelGeneralLogicNetCtl *netCtl)
{
	if (netCtl != NULL)
		delete netCtl;
	return TelephonyResult();
}

} /* namespace telephony */
