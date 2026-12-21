/*
 * Shared BBMC runtime data, state history ring, event flag mirror, and
 * binary diagnostic log buffer/manager for telephony_plugin
 * (3.650.011-CEX: 0x813D982C..0x813DBD13).
 */

#include <kernel/threadmgr.h>
#include <scetypes.h>
#include <string.h>

#include <rtc/rtc.h>
#include <std/stdio.h>

#include "tel_bbmc_adapter.h"

extern "C" void *_ZnajPN3paf6memory13HeapAllocatorE(SceSize size, void *allocator);

namespace telephony {

namespace {

static const int kTelErrNoMemory = (int)0x80102801u;
static const int kTelErrNotInitialized = (int)0x80102805u;
static const int kTelErrBufferTooSmall = (int)0x80102807u;
static const int kTelErrAlreadyInit = (int)0x8010280Cu;
static const int kTelErrLogFrozen = (int)0x80102821u;
static const int kTelErrNotAvailable = (int)0x80102822u;
static const int kTelErrNoSim = (int)0x80102827u;
static const int kTelErrSimLocked = (int)0x80102828u;
static const int kTelErrHighTemp = (int)0x8010282Bu;
static const int kTelErrRoamRestricted = (int)0x8010283Au;

TelBbmcSharedData *g_telBbmcSharedData = NULL;
TelBbmcLogManager *g_telBbmcLogManager = NULL;

static const char *kUnknownStr = "UNKNOWN";
static const char kLogChannelChars[] = "-GSPM...";

/* 0x81549404..0x8154946C: BBMC state / radio tech / roaming name tables (init via __sti__ 0x813DAC1E) */
static const char *s_bbmcStateNames[] = {
	kUnknownStr, "INITIAL", "COM_BOOT", "STANDBY", "AUTHORIZED",
	"UNAUTHORIZED", "ACTIVATED", "LOWPOWERMODE", "CONNECTED",
	"TESTMODE", "FTM", ""
};
static const char *s_radioTechNames[] = {
	"NONE", "CDMA2000_1X", "CDMA2000_EVDO", "AMPS", "GSM", "UMTS",
	kUnknownStr, kUnknownStr, "LTE", ""
};
static const char *s_roamingStateNames[] = {
	kUnknownStr, "HOME", "ROAMING", "PARTNER", kUnknownStr
};

static __attribute__((noinline)) int countBits32(SceUInt32 value)
{
	value = value - ((value >> 1) & 0x55555555u);
	value = (value & 0x33333333u) + ((value >> 2) & 0x33333333u);
	value = (value + (value >> 4)) & 0x0F0F0F0Fu;
	value = value + (value >> 8);
	return (int)((value & 0xFFFFu) + (value >> 16));
}

static const int kCtzTable[8] = { 7, 0, 5, 1, 6, 4, 3, 2 };

static int findFirstSetBit(SceUInt32 value)
{
	int shift = 0;
	while (value != 0) {
		SceUInt32 low = value & 0xFFu;
		if (low != 0)
			return kCtzTable[(SceUInt8)(58u * low) >> 5] + shift;
		value >>= 8;
		shift += 8;
	}
	return -1;
}

static SceUInt8 encodeChannelNibble(int channelId)
{
	return (SceUInt8)((channelId & 7) << 4);
}

} /* anonymous namespace */

/* -------------------------------------------------------------------------
 * TelBbmcStateHistory (0x813D982C..0x813D998D)
 * ------------------------------------------------------------------------- */

TelBbmcStateHistory::TelBbmcStateHistory()
	: m_maxEntries(16)
{
}

TelBbmcStateHistory::~TelBbmcStateHistory()
{
}

void TelBbmcStateHistory::PushState(SceUInt8 state)
{
	while (m_states.size() >= m_maxEntries) {
		m_states.pop_front();
	}
	m_states.push_back(state);
}

paf::string TelBbmcStateHistory::FormatHex() const
{
	paf::string out;
	paf::list<SceUInt8> &states = const_cast<paf::list<SceUInt8> &>(m_states);
	for (paf::list<SceUInt8>::iterator it = states.begin();
	     it != states.end(); ++it) {
		paf::string digit = telFormatString("%x", (*it) & 0xFu);
		out.append(digit.c_str(), digit.size());
	}
	return out;
}

/* -------------------------------------------------------------------------
 * TelBbmcSharedData (0x813D998E..0x813DAC1D)
 * ------------------------------------------------------------------------- */

TelBbmcSharedData::TelBbmcSharedData()
	: m_mutex("SceTelBbmcSharedData", 0),
	  m_evfBits(0),
	  m_sysInfoEvf(-1)
{
	m_sysInfoEvf = sceKernelCreateEventFlag("SceTelBbmcSysInfoEvf", 0x1080, 0, NULL);

	SetInt(524296, 0xFFFFFFFFu);
	SetInt(524298, 2u);
	SetInt(524299, 0u);
	SetInt(524300, 0u);
	SetInt(524301, 0u);
	SetInt(524302, 0u);
	SetInt(524304, 2u);
	SetInt(524305, 1u);
	SetInt(524306, 0u);
}

TelBbmcSharedData::~TelBbmcSharedData()
{
	if (m_sysInfoEvf >= 0) {
		sceKernelDeleteEventFlag(m_sysInfoEvf);
		m_sysInfoEvf = -1;
	}
}

TelephonyResult TelBbmcSharedData::Initialize()
{
	TelephonyResult res;
	if (g_telBbmcSharedData != NULL) {
		res.SetCode(kTelErrAlreadyInit);
		return res;
	}

	g_telBbmcSharedData = new (telGetAllocator()) TelBbmcSharedData();
	if (g_telBbmcSharedData == NULL) {
		res.SetCode(kTelErrNoMemory);
		return res;
	}

	res = TelBbmcLogManager::Initialize();
	(void)res.GetCode();
	return res;
}

TelephonyResult TelBbmcSharedData::Terminate()
{
	TelephonyResult res;
	TelephonyResult logRes = TelBbmcLogManager::Terminate();
	(void)logRes.GetCode();
	if (g_telBbmcSharedData != NULL) {
		delete g_telBbmcSharedData;
		g_telBbmcSharedData = NULL;
	}
	return res;
}

TelBbmcSharedData *TelBbmcSharedData::GetInstance()
{
	return g_telBbmcSharedData;
}

void TelBbmcSharedData::SetStaticInt(int attrId, SceUInt32 value)
{
	TelBbmcSharedData *inst = g_telBbmcSharedData;
	if (inst != NULL) {
		telGetBbmcAttributeStore()->SetInt(attrId, (int)value);
		inst->UpdateSysInfoEventFlag(attrId, value);
	}
}

void TelBbmcSharedData::UpdateSysInfoEventFlag(int attrId, SceUInt32 value)
{
	if (value == 0xFFFFFFFFu)
		value = 0;

	int width = 0;
	int shift = 0;

	switch (attrId) {
	case 524296:
		width = 3;
		shift = 4;
		break;
	case 524297:
		width = 3;
		shift = 7;
		break;
	case 524300:
		width = 1;
		shift = 10;
		value = (value == 1) ? 1u : 0u;
		break;
	case 524301:
		width = 2;
		shift = 14;
		if (value == 0 || value == 4)
			value = 0;
		else if (value == 1)
			value = 1;
		else
			value = 3;
		break;
	case 524302:
		width = 1;
		shift = 16;
		value = (value == 2) ? 1u : 0u;
		break;
	case 524304:
		width = 1;
		shift = 17;
		value = (value == 1) ? 1u : 0u;
		break;
	case 524305:
		width = 1;
		shift = 18;
		value = (value == 0) ? 1u : 0u;
		break;
	case 524310:
		width = 3;
		shift = 11;
		break;
	case 524311:
		width = 2;
		shift = 0;
		break;
	case 524312:
		width = 2;
		shift = 2;
		break;
	case 524328:
		width = 7;
		shift = 19;
		break;
	case 524329:
		width = 2;
		shift = 26;
		break;
	case 524330:
		width = 2;
		shift = 28;
		break;
	case 524331:
		width = 2;
		shift = 30;
		break;
	default:
		return;
	}

	SceUInt32 fieldMask = ~((~0u) << width);
	SceUInt32 maxVal = (1u << width) - 1u;
	SceUInt32 clamped = (value < maxVal) ? value : maxVal;
	SceUInt32 shiftedMask = fieldMask << shift;

	m_mutex.Lock();
	SceUInt32 oldBits = m_evfBits;
	SceUInt32 newBits = (oldBits & ~shiftedMask) | ((clamped & fieldMask) << shift);
	if (newBits != oldBits) {
		m_evfBits = newBits;
		if (m_sysInfoEvf >= 0) {
			sceKernelClearEventFlag(m_sysInfoEvf, shiftedMask);
			sceKernelSetEventFlag(m_sysInfoEvf, m_evfBits);
		}
	}
	m_mutex.Unlock();
}

void TelBbmcSharedData::SetInt(int attrId, SceUInt32 value)
{
	telGetBbmcAttributeStore()->SetInt(attrId, (int)value);
	UpdateSysInfoEventFlag(attrId, value);
}

int TelBbmcSharedData::GetInt(int attrId)
{
	int value = 0;
	telGetBbmcAttributeStore()->GetInt(attrId, &value);
	return value;
}

void TelBbmcSharedData::AddInt(int attrId, int delta)
{
	telGetBbmcAttributeStore()->AddInt(attrId, delta);
	int value = 0;
	telGetBbmcAttributeStore()->GetInt(attrId, &value);
	UpdateSysInfoEventFlag(attrId, (SceUInt32)value);
}

void TelBbmcSharedData::SetBool(int attrId, bool value)
{
	telGetBbmcAttributeStore()->SetBool(attrId, value);
	UpdateSysInfoEventFlag(attrId, value ? 1u : 0u);
}

bool TelBbmcSharedData::GetBool(int attrId)
{
	bool value = false;
	telGetBbmcAttributeStore()->GetBool(attrId, &value);
	return value;
}

void TelBbmcSharedData::SetString(int attrId, const paf::string &value)
{
	telGetBbmcAttributeStore()->SetString(attrId, value);
}

void TelBbmcSharedData::SetStringIfEmpty(int attrId, const paf::string &value)
{
	paf::string cur;
	telGetBbmcAttributeStore()->GetString(attrId, &cur);
	if (cur.c_str()[0] == '\0' && sce_paf_strcmp(cur.c_str(), "") == 0) {
		telGetBbmcAttributeStore()->SetString(attrId, value);
	}
}

paf::string TelBbmcSharedData::GetString(int attrId)
{
	paf::string value;
	telGetBbmcAttributeStore()->GetString(attrId, &value);
	return value;
}

paf::string TelBbmcSharedData::GetHomeDescription()
{
	return GetString(524316);
}

void TelBbmcSharedData::GetHomePlmn(SceUInt16 *outMcc, SceUInt16 *outMnc)
{
	*outMcc = (SceUInt16)GetInt(524314);
	*outMnc = (SceUInt16)GetInt(524315);
}

TelephonyResult TelBbmcSharedData::CheckSimCondition()
{
	TelephonyResult res;
	if (GetInt(524310) != 0) {
		if (GetInt(524300) == 1)
			res.SetCode(kTelErrHighTemp);
		else if (GetBool(524292) && GetInt(524310) == 1)
			res.SetCode(kTelErrSimLocked);
		else
			res.SetCode(kTelErrNoSim);
		return res;
	}
	if (GetInt(524309) != 0) {
		if (GetBool(524294))
			res.SetCode(kTelErrRoamRestricted);
		return res;
	}
	res.SetCode(kTelErrNotAvailable);
	return res;
}

bool TelBbmcSharedData::IsRadioReady()
{
	TelephonyResult res = CheckSimCondition();
	if (res.GetCode() != 0)
		return false;
	if (GetInt(524307) != 0)
		return false;
	if (GetInt(524296) < 6)
		return false;
	if (!GetBool(524295))
		return false;
	if (GetInt(524304) != 0)
		return false;
	if (GetInt(524305) == 0)
		return false;
	if (GetInt(524306) == 1)
		return false;
	return true;
}

void TelBbmcSharedData::RecordDriverState(SceUInt8 state)
{
	m_mutex.Lock();
	m_stateHistory.PushState(state);
	m_mutex.Unlock();
}

paf::string TelBbmcSharedData::FormatStateHistory()
{
	m_mutex.Lock();
	paf::string out = m_stateHistory.FormatHex();
	m_mutex.Unlock();
	return out;
}

void TelBbmcSharedData::ResetPinAttributes()
{
	SetBool(524290, false);
	SetInt(524298, 2u);
	SetInt(524299, 0u);
	SetInt(524308, 0u);
}

void TelBbmcSharedData::SetControlKeyAttributes(SceUInt32 ckState, SceUInt32 blockType)
{
	SetInt(524301, ckState);
	SetInt(524302, blockType);
}

bool TelBbmcSharedData::HasControlKeyStatus()
{
	int state = GetInt(524301);
	if (state <= 2) {
		if (state > 0)
			return true;
	} else if (state <= 3) {
		return true;
	}
	return GetBool(524291) ? true : false;
}

void TelBbmcSharedData::SetSimStateAttributes(SceUInt32 simState, bool simInvalid)
{
	SetInt(524300, simState);
	SetBool(524294, simInvalid);
}

void TelBbmcSharedData::ResetDeviceInfoAttributes()
{
	SetBool(524295, false);
	SetString(524317, paf::string(""));
	SetString(524318, paf::string(""));
	SetString(524320, paf::string(""));
	SetString(524319, paf::string(""));
	SetString(524323, paf::string(""));
	SetString(524324, paf::string(""));
	SetInt(524325, 0u);
	SetInt(524326, 0u);
	SetInt(524314, 0u);
	SetInt(524315, 0u);
	SetString(524316, paf::string(""));
}

/* -------------------------------------------------------------------------
 * TelBbmcLogBuffer (0x813DAC4C..0x813DAD03)
 * ------------------------------------------------------------------------- */

TelBbmcLogBuffer::TelBbmcLogBuffer()
	: m_frozen(false),
	  m_committedSize(0),
	  m_writePos(0),
	  m_savedWritePos(0),
	  m_readPos(0),
	  m_savedReadPos(0),
	  m_buffer(NULL),
	  m_capacity(0)
{
}

TelBbmcLogBuffer::~TelBbmcLogBuffer()
{
	if (m_buffer != NULL) {
		delete[] m_buffer;
		m_buffer = NULL;
	}
}

TelephonyResult TelBbmcLogBuffer::Allocate(SceSize capacity)
{
	m_capacity = capacity;
	m_buffer = static_cast<SceUInt8 *>(_ZnajPN3paf6memory13HeapAllocatorE(capacity, telGetAllocator()));
	if (m_buffer == NULL)
		return TelephonyResult(kTelErrNoMemory);
	return TelephonyResult();
}

void TelBbmcLogBuffer::Reset()
{
	m_frozen = false;
	m_committedSize = 0;
	m_writePos = 0;
	m_readPos = 0;
}

void TelBbmcLogBuffer::RewindRead()
{
	m_readPos = 0;
}

TelephonyResult TelBbmcLogBuffer::WriteBytes(const void *src, SceSize size)
{
	if (m_frozen)
		return TelephonyResult(kTelErrLogFrozen);
	if (size > m_capacity - m_writePos)
		return TelephonyResult(kTelErrBufferTooSmall);
	sce_paf_memcpy(m_buffer + m_writePos, src, size);
	m_writePos += size;
	return TelephonyResult();
}

TelephonyResult TelBbmcLogBuffer::AdvanceRead(SceSize amount)
{
	if (m_writePos - m_readPos < amount)
		return TelephonyResult(kTelErrBufferTooSmall);
	m_readPos += amount;
	return TelephonyResult();
}

/* -------------------------------------------------------------------------
 * TelBbmcLogManager (0x813DAD04..0x813DB9FB)
 * ------------------------------------------------------------------------- */

TelBbmcLogManager::TelBbmcLogManager()
	: m_mutex("SceTelBbmcLogManager", 0),
	  m_logBuffer(NULL)
{
	(void)kUnknownStr;
}

TelBbmcLogManager::~TelBbmcLogManager()
{
}

__attribute__((noinline)) TelephonyResult TelBbmcLogManager::Initialize()
{
	if (g_telBbmcLogManager != NULL)
		return TelephonyResult(kTelErrAlreadyInit);

	g_telBbmcLogManager = new (telGetAllocator()) TelBbmcLogManager();
	if (g_telBbmcLogManager == NULL)
		return TelephonyResult(kTelErrNoMemory);

	return g_telBbmcLogManager->InitBuffer();
}

TelephonyResult TelBbmcLogManager::Terminate()
{
	TelBbmcLogManager *inst = g_telBbmcLogManager;
	if (inst != NULL) {
		if (inst->m_logBuffer != NULL) {
			delete inst->m_logBuffer;
			inst->m_logBuffer = NULL;
		}
		delete g_telBbmcLogManager;
		g_telBbmcLogManager = NULL;
	}
	return TelephonyResult();
}

TelBbmcLogManager *TelBbmcLogManager::GetInstance()
{
	return g_telBbmcLogManager;
}

TelephonyResult TelBbmcLogManager::InitBuffer()
{
	for (int i = 0; i < 5; ++i)
		m_clients[i] = NULL;

	TelBbmcLogBuffer *buf = new (telGetAllocator()) TelBbmcLogBuffer();
	m_logBuffer = buf;
	if (buf == NULL)
		return TelephonyResult(kTelErrNoMemory);
	return buf->Allocate(1024);
}

void TelBbmcLogManager::RegisterClient(int channelId, TelBbmcLogClient *client)
{
	m_clients[channelId] = client;
}

void TelBbmcLogManager::UnregisterClient(int channelId)
{
	m_clients[channelId] = NULL;
}

void TelBbmcLogManager::RewindRead()
{
	m_mutex.Lock();
	m_logBuffer->RewindRead();
	m_mutex.Unlock();
}

void TelBbmcLogManager::ClearLog()
{
	m_mutex.Lock();
	m_logBuffer->Reset();
	m_mutex.Unlock();
}

TelephonyResult TelBbmcLogManager::WriteTaggedRecord(SceUInt8 headerByte, SceUInt8 tagId,
						     const void *payload, SceSize payloadSize)
{
	if (m_logBuffer->IsFrozen())
		return TelephonyResult(kTelErrLogFrozen);

	m_logBuffer->SaveWritePos();

	TelephonyResult res = m_logBuffer->WriteBytes(&headerByte, 1);
	if (res.GetCode() == 0) {
		res = m_logBuffer->WriteBytes(&tagId, 1);
		if (res.GetCode() == 0) {
			res = m_logBuffer->WriteBytes(payload, payloadSize);
		}
	}

	if (res.GetCode() != 0) {
		m_logBuffer->RollbackAndFreeze();
	} else {
		m_logBuffer->CommitWrite();
	}
	return res;
}

TelephonyResult TelBbmcLogManager::WriteRawRecord(SceUInt8 headerByte, const void *payload,
						  SceSize payloadSize, bool alignEven)
{
	if (m_logBuffer->IsFrozen())
		return TelephonyResult(kTelErrLogFrozen);

	m_logBuffer->SaveWritePos();

	TelephonyResult res = m_logBuffer->WriteBytes(&headerByte, 1);
	if (res.GetCode() == 0) {
		res = m_logBuffer->WriteBytes(payload, payloadSize);
		if (res.GetCode() == 0 && alignEven && (payloadSize & 1) == 0) {
			SceUInt8 pad = 0;
			res = m_logBuffer->WriteBytes(&pad, 1);
		}
	}

	if (res.GetCode() != 0) {
		m_logBuffer->RollbackAndFreeze();
	} else {
		m_logBuffer->CommitWrite();
	}
	return res;
}

TelephonyResult TelBbmcLogManager::FormatRecord(const SceUInt8 *record,
						SceSize *outConsumed,
						SceSize *outTextLen)
{
	SceUInt8 hdr = record[0];
	*outConsumed = 1;

	int channel = (hdr >> 4) & 7;
	int kind = hdr & 0xF;
	const SceUInt8 *p = record + 1;

	m_lineBuf[0] = kLogChannelChars[channel];
	m_lineBuf[1] = ':';

	char *dst = NULL;
	switch (kind) {
	case 0:
	case 1:
	case 2: {
		m_lineBuf[2] = 'A';
		char *colon = &m_lineBuf[3];
		int tag = record[1];
		p = record + 2;
		++(*outConsumed);
		*colon = ':';
		dst = &m_lineBuf[4];
		const char *tagName = m_clients[channel]->GetLogTagName(tag);
		SceSize tagLen = sce_paf_strlen(tagName);
		if (tagLen > 16)
			tagLen = 16;
		sce_paf_memcpy(dst, tagName, tagLen);
		dst += tagLen;
		break;
	}
	case 3:
	case 4: {
		m_lineBuf[2] = 'A';
		m_lineBuf[3] = (kind == 3) ? '2' : '4';
		char *colon = &m_lineBuf[4];
		int tag = record[1];
		p = record + 2;
		++(*outConsumed);
		*colon = ':';
		dst = &m_lineBuf[5];
		const char *tagName = m_clients[channel]->GetLogTagName(tag);
		SceSize tagLen = sce_paf_strlen(tagName);
		if (tagLen > 16)
			tagLen = 16;
		sce_paf_memcpy(dst, tagName, tagLen);
		dst += tagLen;
		break;
	}
	case 5:
	case 6:
	case 7:
	case 8:
	case 9:
		m_lineBuf[2] = 'E';
		dst = &m_lineBuf[3];
		break;
	case 10:
		m_lineBuf[2] = 'S';
		dst = &m_lineBuf[3];
		break;
	case 11:
		m_lineBuf[2] = 'T';
		dst = &m_lineBuf[3];
		break;
	default:
		m_lineBuf[2] = '?';
		dst = &m_lineBuf[3];
		break;
	}

	*dst++ = ':';

	switch (kind) {
	case 0:
		*dst++ = '0';
		*outConsumed = (SceSize)(p - record);
		break;
	case 1:
		--dst;
		*outConsumed = (SceSize)(p - record);
		break;
	case 2:
	case 4: {
		SceUInt32 val = ((SceUInt32)p[0] << 24) |
				((SceUInt32)p[1] << 16) |
				((SceUInt32)p[2] << 8) |
				(SceUInt32)p[3];
		sce_paf_snprintf(dst, 9, "%08x", val);
		dst += 8;
		*outConsumed = (SceSize)(p - record) + 4;
		break;
	}
	case 3: {
		int val = (SceInt16)(((SceUInt16)p[0] << 8) | (SceUInt16)p[1]);
		sce_paf_snprintf(dst, 5, "%04x", val);
		dst += 4;
		*outConsumed = (SceSize)(p - record) + 2;
		break;
	}
	case 5:
		sce_paf_snprintf(dst, 9, "%08x", 1u << (p[0] & 0x1Fu));
		dst += 8;
		*outConsumed = (SceSize)(p - record) + 1;
		break;
	case 6:
	case 8:
		sce_paf_snprintf(dst, 9, "%08x", (SceUInt32)p[0] << 24);
		dst += 8;
		*outConsumed = (SceSize)(p - record) + 1;
		if (kind == 8)
			*dst++ = '+';
		break;
	case 7:
		sce_paf_snprintf(dst, 9, "%08x", (SceUInt32)p[0]);
		dst += 8;
		*outConsumed = (SceSize)(p - record) + 1;
		break;
	case 9: {
		SceUInt32 val = ((SceUInt32)p[0] << 16) |
				((SceUInt32)p[1] << 8) |
				(SceUInt32)p[2];
		sce_paf_snprintf(dst, 9, "%08x", val);
		dst += 8;
		*outConsumed = (SceSize)(p - record) + 3;
		break;
	}
	case 10: {
		SceSize sLen = sce_paf_strlen((const char *)p);
		SceSize padded = (sLen & 1) ? (sLen + 2) : (sLen + 1);
		*outConsumed = (SceSize)(p - record) + padded;
		SceSize copyLen = (sLen < 32) ? sLen : 32;
		sce_paf_snprintf(dst, copyLen + 1, "%s", (const char *)p);
		dst += copyLen;
		break;
	}
	case 11: {
		int secs = (int)(((SceUInt32)p[0] << 16) |
				 ((SceUInt32)p[1] << 8) |
				 (SceUInt32)p[2]);
		sce_paf_snprintf(dst, 9, "%02d%02d%02d%02d",
				 secs / 86400 + 1,
				 (secs % 86400) / 3600,
				 (secs % 86400 % 3600) / 60,
				 secs % 86400 % 3600 % 60);
		dst += 8;
		*outConsumed = (SceSize)(p - record) + 3;
		break;
	}
	default:
		*outConsumed = (SceSize)(p - record);
		break;
	}

	dst[0] = '\n';
	dst[1] = '\0';
	*outTextLen = sce_paf_strlen(m_lineBuf);
	return TelephonyResult();
}

int TelBbmcLogManager::ReadFormatted(char *outBuffer, SceSize maxLen)
{
	TelephonyResult res;
	m_mutex.Lock();
	sce_paf_memset(outBuffer, 0, maxLen);

	int totalWritten = 0;
	while (res.GetCode() == 0 && m_logBuffer->HasUnread()) {
		SceSize consumed = 0;
		SceSize textLen = 0;
		res = FormatRecord(m_logBuffer->GetReadPointer(), &consumed, &textLen);
		if (res.GetCode() != 0)
			continue;

		m_logBuffer->SaveReadPos();
		res = m_logBuffer->AdvanceRead(consumed);

		int stopFlag = 1;
		if (res.GetCode() == 0 && maxLen >= textLen) {
			sce_paf_memcpy(outBuffer, m_lineBuf, textLen);
			outBuffer += textLen;
			totalWritten += (int)textLen;
			maxLen -= textLen;
			stopFlag = 0;
		}
		if (stopFlag != 0)
			m_logBuffer->RollbackReadPos();
		if (stopFlag == 1)
			break;
	}

	m_mutex.Unlock();
	return totalWritten;
}

TelephonyResult TelBbmcLogManager::LogResult(int channelId, SceUInt8 tagId, int resultCode)
{
	TelephonyResult res;
	m_mutex.Lock();
	SceUInt8 ch = encodeChannelNibble(channelId);
	if (resultCode != 0) {
		SceUInt8 buf[4];
		buf[0] = (SceUInt8)(resultCode >> 24);
		buf[1] = (SceUInt8)(resultCode >> 16);
		buf[2] = (SceUInt8)(resultCode >> 8);
		buf[3] = (SceUInt8)resultCode;
		res = WriteTaggedRecord((SceUInt8)(ch | 2), tagId, buf, 4);
	} else {
		res = WriteTaggedRecord(ch, tagId, NULL, 0);
	}
	m_mutex.Unlock();
	return res;
}

TelephonyResult TelBbmcLogManager::LogU16(int channelId, SceUInt8 tagId, SceUInt16 value)
{
	m_mutex.Lock();
	SceUInt8 buf[2];
	buf[0] = (SceUInt8)(value >> 8);
	buf[1] = (SceUInt8)value;
	TelephonyResult res = WriteTaggedRecord(
		(SceUInt8)(encodeChannelNibble(channelId) | 3), tagId, buf, 2);
	m_mutex.Unlock();
	return res;
}

TelephonyResult TelBbmcLogManager::LogU32(int channelId, SceUInt8 tagId, SceUInt32 value)
{
	m_mutex.Lock();
	SceUInt8 buf[4];
	buf[0] = (SceUInt8)(value >> 24);
	buf[1] = (SceUInt8)(value >> 16);
	buf[2] = (SceUInt8)(value >> 8);
	buf[3] = (SceUInt8)value;
	TelephonyResult res = WriteTaggedRecord(
		(SceUInt8)(encodeChannelNibble(channelId) | 4), tagId, buf, 4);
	m_mutex.Unlock();
	return res;
}

TelephonyResult TelBbmcLogManager::LogEventMask(int channelId, SceUInt32 eventMask)
{
	m_mutex.Lock();
	int bits = countBits32(eventMask);
	if (bits <= 0) {
		m_mutex.Unlock();
		return TelephonyResult();
	}
	if (bits == 1) {
		SceUInt8 bitIndex = (SceUInt8)telFindFirstSetBit(eventMask);
		TelephonyResult res = WriteRawRecord(
			(SceUInt8)(encodeChannelNibble(channelId) | 5), &bitIndex, 1, false);
		m_mutex.Unlock();
		return res;
	}
	if ((eventMask & 0xFFFFFF00u) == 0) {
		SceUInt8 lowByte = (SceUInt8)eventMask;
		TelephonyResult res = WriteRawRecord(
			(SceUInt8)(encodeChannelNibble(channelId) | 7), &lowByte, 1, false);
		m_mutex.Unlock();
		return res;
	}

	TelephonyResult res;
	SceUInt32 low24 = eventMask & 0x00FFFFFFu;
	if ((eventMask & 0xFF000000u) != 0) {
		SceUInt8 kind = (low24 != 0) ? 8 : 6;
		SceUInt8 hiByte = (SceUInt8)(eventMask >> 24);
		res = WriteRawRecord((SceUInt8)(encodeChannelNibble(channelId) | kind),
				     &hiByte, 1, false);
		if (res.GetCode() != 0) {
			m_mutex.Unlock();
			return res;
		}
	}
	if (low24 != 0) {
		SceUInt8 buf[3];
		buf[0] = (SceUInt8)(eventMask >> 16);
		buf[1] = (SceUInt8)(eventMask >> 8);
		buf[2] = (SceUInt8)eventMask;
		res = WriteRawRecord((SceUInt8)(encodeChannelNibble(channelId) | 9),
				     buf, 3, false);
	}
	m_mutex.Unlock();
	return res;
}

TelephonyResult TelBbmcLogManager::LogTimestamp(int channelId)
{
	paf::rtc::DateTime dt;
	paf::rtc::DateTimeEx dtEx;
	SceUInt64 tick = 0;
	SceUInt32 encoded = 0;

	if (paf::rtc::GetCurrentLocalTick(&tick) == 0 &&
	    paf::rtc::ConvertTickToDateTime(&tick, &dt, &dtEx) == 0) {
		encoded = (SceUInt32)(dt.second +
				      60 * (dt.minute + 60 * (dt.hour + 24 * (dt.day - 1))));
	}

	m_mutex.Lock();
	SceUInt8 buf[3];
	buf[0] = (SceUInt8)(encoded >> 16);
	buf[1] = (SceUInt8)(encoded >> 8);
	buf[2] = (SceUInt8)encoded;
	TelephonyResult res = WriteRawRecord(
		(SceUInt8)(encodeChannelNibble(channelId) | 11), buf, 3, false);
	m_mutex.Unlock();
	return res;
}

/* -------------------------------------------------------------------------
 * TelBbmcLogClient (0x813DB9FC..0x813DBCD9)
 * ------------------------------------------------------------------------- */

TelBbmcLogClient::TelBbmcLogClient()
	: m_manager(NULL),
	  m_channelId(0)
{
}

TelBbmcLogClient::~TelBbmcLogClient()
{
	if (m_manager != NULL) {
		Unregister();
	}
}

TelephonyResult TelBbmcLogClient::Register(int channelId)
{
	if (m_manager == NULL) {
		m_manager = TelBbmcLogManager::GetInstance();
		if (m_manager == NULL)
			return TelephonyResult(kTelErrNotInitialized);
		m_channelId = channelId;
		m_manager->RegisterClient(channelId, this);
	}
	return TelephonyResult();
}

TelephonyResult TelBbmcLogClient::Unregister()
{
	if (m_manager != NULL) {
		m_manager->UnregisterClient(m_channelId);
		m_manager = NULL;
		m_channelId = 0;
	}
	return TelephonyResult();
}

TelephonyResult TelBbmcLogClient::LogResult(SceUInt8 tagId, int resultCode)
{
	if (m_manager != NULL)
		return m_manager->LogResult(m_channelId, tagId, resultCode);
	return TelephonyResult();
}

TelephonyResult TelBbmcLogClient::LogU16(SceUInt8 tagId, SceUInt16 value)
{
	if (m_manager != NULL)
		return m_manager->LogU16(m_channelId, tagId, value);
	return TelephonyResult();
}

TelephonyResult TelBbmcLogClient::LogU32(SceUInt8 tagId, SceUInt32 value)
{
	if (m_manager != NULL)
		return m_manager->LogU32(m_channelId, tagId, value);
	return TelephonyResult();
}

TelephonyResult TelBbmcLogClient::LogEventMask(SceUInt32 eventMask)
{
	if (m_manager != NULL)
		return m_manager->LogEventMask(m_channelId, eventMask);
	return TelephonyResult();
}

TelephonyResult TelBbmcLogClient::LogTimestamp()
{
	if (m_manager != NULL)
		return m_manager->LogTimestamp(m_channelId);
	return TelephonyResult();
}

} /* namespace telephony */
