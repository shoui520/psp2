/*
 * tel_settings_network_info.cpp: TelNetScanInfo, TelRoamingInfo, and
 * TelNetworkInfo helpers compiled for NPXS10015 alongside TEL_RESULT_OUT_OF_LINE.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <tel_common.h>

namespace telephony {

namespace {

static const int kNetworkTypeMap[7] = { 0, 5, 6, 6, 6, 6, 5 };
static const int kRoamingStateMap[5] = { 0, 1, 2, 2, 2 };

} /* namespace */

/* TelRoamingInfo */
TelRoamingInfo::TelRoamingInfo()
	: m_state(0)
{
}

TelRoamingInfo::~TelRoamingInfo()
{
}

TelephonyResult TelRoamingInfo::SetState(int state)
{
	TelephonyResult ret;
	if (state < 5)
		m_state = state;
	else
		ret.SetCode(TEL_ERR_INVALID_ARG);
	return ret;
}

/* TelNetScanInfo */
TelNetScanInfo::TelNetScanInfo()
	: m_operatorName(L""), m_status(0), m_accessTech(0),
	  m_signalQuality(0), m_radioCapability(0)
{
}

TelNetScanInfo::TelNetScanInfo(const TelNetScanInfo &src)
	: m_operatorName(L""), m_status(0), m_accessTech(0),
	  m_signalQuality(0), m_radioCapability(0)
{
	*this = src;
}

TelNetScanInfo &TelNetScanInfo::operator=(const TelNetScanInfo &src)
{
	if (this != &src) {
		m_plmn.SetMccMnc(src.m_plmn.GetMcc(), src.m_plmn.GetMnc());
		m_plmn.SetName(src.m_plmn.GetName());
		m_operatorName = src.m_operatorName;
		m_status = src.m_status;
		m_accessTech = src.m_accessTech;
		m_roamingInfo.SetState(src.m_roamingInfo.GetState());
		m_signalQuality = src.m_signalQuality;
		m_radioCapability = src.m_radioCapability;
	}
	return *this;
}

TelNetScanInfo::~TelNetScanInfo()
{
}

TelephonyResult TelNetScanInfo::SetPlmnCodes(SceUInt16 mcc, SceUInt16 mnc)
{
	TelephonyResult ret;
	m_plmn.SetMccMnc(mcc, mnc);
	return ret;
}

TelephonyResult TelNetScanInfo::GetPlmn(TelephonyPlmn *outPlmn) const
{
	TelephonyResult ret;
	outPlmn->SetMccMnc(m_plmn.GetMcc(), m_plmn.GetMnc());
	outPlmn->SetName(m_plmn.GetName());
	return ret;
}

TelephonyResult TelNetScanInfo::SetOperatorNameUtf8(const paf::string &nameUtf8)
{
	TelephonyResult ret;
	paf::common::Utf8ToUtf16(nameUtf8, &m_operatorName);
	return ret;
}

TelephonyResult TelNetScanInfo::SetOperatorName(const paf::wstring &name)
{
	TelephonyResult ret;
	m_operatorName = name;
	return ret;
}

__attribute__((noinline)) TelephonyResult TelNetScanInfo::GetOperatorName(paf::wstring *outName) const
{
	TelephonyResult ret;
	*outName = m_operatorName;
	return ret;
}

TelephonyResult TelNetScanInfo::SetStatus(int status)
{
	TelephonyResult ret;
	m_status = status;
	return ret;
}

TelephonyResult TelNetScanInfo::SetAccessTech(int accessTech)
{
	TelephonyResult ret;
	m_accessTech = accessTech;
	return ret;
}

TelephonyResult TelNetScanInfo::SetRoamingState(int roamingState)
{
	TelephonyResult ret;
	m_roamingInfo.SetState(roamingState);
	return ret;
}

TelephonyResult telNetScanInfoGetRoamingInfo(const TelNetScanInfo &info, TelRoamingInfo *outRoaming)
{
	TelephonyResult ret;
	TelNetScanRawRecord raw;
	info.PackToRaw(&raw);
	outRoaming->SetState(raw.roamingState);
	return ret;
}

TelephonyResult TelNetScanInfo::SetSignalQuality(int quality)
{
	TelephonyResult ret;
	m_signalQuality = quality;
	return ret;
}

TelephonyResult TelNetScanInfo::SetRadioCapability(int capability)
{
	TelephonyResult ret;
	m_radioCapability = capability;
	return ret;
}

__attribute__((noinline)) int TelNetScanInfo::GetRadioCapability() const
{
	return m_radioCapability;
}

void TelNetScanInfo::PackToRaw(TelNetScanRawRecord *outRaw) const
{
	sce_paf_memset(outRaw, 0, sizeof(*outRaw));
	outRaw->mcc = m_plmn.GetMcc();
	outRaw->mnc = m_plmn.GetMnc();
	outRaw->status = m_status;
	outRaw->accessTech = m_accessTech;
	outRaw->roamingState = m_roamingInfo.GetState();
	outRaw->signalQuality = m_signalQuality;
	outRaw->radioCapability = m_radioCapability;
	sce_paf_wcsncpy(outRaw->operatorName, m_operatorName.c_str(), 127);
}

void TelNetScanInfo::UnpackFromRaw(const TelNetScanRawRecord *raw)
{
	m_plmn.SetMcc((SceUInt16)raw->mcc, 3);
	m_plmn.SetMnc((SceUInt16)raw->mnc, 3);
	m_status = raw->status;
	m_accessTech = raw->accessTech;
	m_roamingInfo.SetState(raw->roamingState);
	m_signalQuality = raw->signalQuality;
	m_radioCapability = raw->radioCapability;
	m_operatorName = raw->operatorName;
}

/* TelNetworkInfo extras */
TelephonyResult TelNetworkInfo::GetMappedNetworkType(int *outType) const
{
	TelephonyResult ret;
	*outType = kNetworkTypeMap[m_networkType];
	return ret;
}

__attribute__((noinline))
TelephonyResult TelNetworkInfo::GetPlmn(TelephonyPlmn *outPlmn) const
{
	TelephonyResult ret;
	outPlmn->SetMccMnc(m_mcc, m_mnc);
	outPlmn->SetName(m_operatorName);
	return ret;
}

TelephonyResult TelNetworkInfo::GetMappedRoamingState(int *outState) const
{
	TelephonyResult ret;
	*outState = kRoamingStateMap[m_roamingState];
	return ret;
}

} /* namespace telephony */
