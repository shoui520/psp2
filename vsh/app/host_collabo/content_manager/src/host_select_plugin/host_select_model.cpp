/*
 * host_select_model.cpp: Host device lists, PIN input buffer, selection
 * context, and connection info singletons for host_select_plugin.
 * 3.650.011-TOOL: 0x8102bdb8..0x8102cc62
 */
#include "host_select_plugin.h"

#include <common/char_encoding.h>
#include <std/algorithm>
#include <std/string.h>

extern "C" {
int SceMtpClient_EFC0794A(MtpClient *self, int *out4);
int SceMtpClient_6D71BBD2(MtpClient *self, int *out4);
int SceMtpClient_6C381167(MtpClient *self, int idx, void *out200);
int SceMtpClient_58CFD938(MtpClient *self, int *out4);
int imposeIsDolce(void);
}

static bool s_hsMtpInitialized = false;

/* RCO label IDs from host_select_plugin.xml */
#define HS_STR_PC		0x1DFBAE4Eu
#define HS_STR_NASNE		0x5D025D13u
#define HS_STR_PS3		0x7366C5FAu

/* RCO texture IDs from host_select_plugin.xml */
#define HS_TEX_PC		0x556A1026u
#define HS_TEX_NASNE		0x683AEEC4u
#define HS_TEX_PS3		0x6EEEA1DCu

/* 0x8102bfdc */
int hsClassifyHostStatus(const MtpClientStatus *status)
{
	if (status->kind == 1)
		return (status->linkType == 6) ? HS_HOST_NASNE : HS_HOST_PC;
	if (status->kind == 2)
		return HS_HOST_PS3;
	return HS_HOST_NONE;
}

/* 0x8102c004 */
int hsClassifyRawHostType(const HostSelectRawHost *raw)
{
	int deviceType = raw->GetDeviceType();
	if (deviceType > 2) {
		if (deviceType <= 3)
			return HS_HOST_NASNE;
		if (deviceType <= 4)
			return HS_HOST_PS3;
	} else if (deviceType > 0) {
		return HS_HOST_PC;
	}
	return HS_HOST_NONE;
}

/* 0x8102c098 */
static bool compareByTimestamp(const HostDeviceEntry &a, const HostDeviceEntry &b)
{
	return a.raw.GetTimestamp() > b.raw.GetTimestamp();
}

/* 0x8102c0b2 */
static bool compareByName(const HostDeviceEntry &a, const HostDeviceEntry &b)
{
	return sce_paf_strcmp(a.raw.GetName(), b.raw.GetName()) < 0;
}

/* 0x8102c0c0 */
bool sameDeviceId(const HostSelectRawHost *host, const MtpClientNetHost *netHost)
{
	return sce_paf_memcmp(host->GetDeviceId(), netHost->hostId, sizeof(netHost->hostId)) == 0;
}

static bool sameDeviceId(const HostSelectRawHost *a, const HostSelectRawHost *b)
{
	return sce_paf_memcmp(a->GetDeviceId(), b->GetDeviceId(), 0x10) == 0;
}

/* 0x8102c0d8 */
void HostDeviceEntry::Assign(const HostSelectRawHost *src)
{
	sce_paf_memcpy(&raw, src, sizeof(raw));
	hostType = hsClassifyRawHostType(src);
	paf::common::Utf8ToUtf16(src->GetName(), &displayName);
	if (displayName.empty()) {
		SceUInt32 strId = 0;
		switch (hostType) {
		case HS_HOST_PC:
			strId = HS_STR_PC;
			break;
		case HS_HOST_NASNE:
			strId = HS_STR_NASNE;
			break;
		case HS_HOST_PS3:
			strId = HS_STR_PS3;
			break;
		default:
			break;
		}
		const wchar_t *fallback = hsGetString(paf::IDParam(strId));
		if (fallback != NULL)
			displayName.assign(fallback);
	}
}

HostListBase::~HostListBase()
{
	Clear();
}

int HostListBase::GetCount() const
{
	return static_cast<int>(m_entries.size());
}

void HostListBase::OnAddOnline(const HostSelectRawHost *raw)
{
	(void)raw;
}

/* 0x8102c3d6 */
void HostListBase::Clear()
{
	m_entries.clear();
	m_selectedIndex = -1;
}

/* 0x8102c22e */
void HostListBase::Add(const HostSelectRawHost *raw)
{
	HostDeviceEntry entry;
	entry.isOnline = false;
	entry.isMarkedForDelete = false;
	entry.Assign(raw);
	m_entries.push_back(entry);
}

/* 0x8102c412 */
void HostListBase::SortByTimestamp()
{
	paf::sort(m_entries.begin(), m_entries.end(), compareByTimestamp);
}

/* 0x8102c454 */
void HostListBase::SortByName()
{
	paf::sort(m_entries.begin(), m_entries.end(), compareByName);
}

/* 0x8102c496 */
const wchar_t *HostListBase::GetDisplayName(int index) const
{
	if (index < 0 || index >= GetCount())
		return NULL;
	return m_entries[index].displayName.c_str();
}

/* 0x8102c4be */
SceUInt32 HostListBase::GetIconHash(int index) const
{
	if (index < 0 || index >= GetCount())
		return 0;
	switch (m_entries[index].hostType) {
	case HS_HOST_PC:
		return HS_TEX_PC;
	case HS_HOST_NASNE:
		return HS_TEX_NASNE;
	case HS_HOST_PS3:
		return HS_TEX_PS3;
	default:
		return 0;
	}
}

/* 0x810a0a3c */
void HostListBase::SetSelectedIndex(int index)
{
	if (index >= 0 && index < GetCount())
		m_selectedIndex = index;
}

/* 0x8102c51a */
void HostListBase::SelectByDeviceId(const HostSelectRawHost *raw)
{
	m_selectedIndex = -1;
	int count = GetCount();
	for (int i = 0; i < count; ++i) {
		if (sameDeviceId(&m_entries[i].raw, raw)) {
			m_selectedIndex = i;
			return;
		}
	}
}

/* 0x8102c55e */
HostDeviceEntry *HostListBase::GetEntry(int index) const
{
	if (index < 0 || index >= GetCount())
		return NULL;
	return const_cast<HostDeviceEntry *>(&m_entries[index]);
}

/* 0x8102c582 */
HostDeviceEntry *HostListBase::FindByDeviceId(const HostSelectRawHost *raw) const
{
	int count = GetCount();
	for (int i = 0; i < count; ++i) {
		if (sameDeviceId(&m_entries[i].raw, raw))
			return const_cast<HostDeviceEntry *>(&m_entries[i]);
	}
	return NULL;
}

/* 0x8102c5cc */
HostPinInput::HostPinInput(int maxLen, int fieldType)
	: m_maxLen(maxLen), m_len(0), m_fieldType(fieldType)
{
	m_buf = new wchar_t[maxLen + 1];
	sce_paf_memset(m_buf, 0, sizeof(wchar_t) * (maxLen + 1));
}

HostPinInput::~HostPinInput()
{
	if (m_buf != NULL) {
		delete[] m_buf;
		m_buf = NULL;
	}
}

/* 0x8102c63c */
void HostPinInput::ToUtf8(paf::string *out) const
{
	paf::common::Utf16ToUtf8(m_buf, out);
}

/* 0x8102c646 */
void HostPinInput::SetText(const wchar_t *text)
{
	if (text != NULL) {
		sce_paf_wcsncpy(m_buf, text, m_maxLen);
		m_len = static_cast<int>(sce_paf_wcslen(m_buf));
	} else {
		m_buf[0] = L'\0';
		m_len = 0;
	}
}

/* 0x8102cc62 */
int hsGetMaxRegisteredHosts()
{
	return HS_MAX_REGISTERED_HOSTS;
}

/* 0x8102cb7e */
static int hsRefreshHostList(HostListBase *list, bool includeAllTypes)
{
	list->Clear();
	int expectedType = (g_hsContext != NULL) ? g_hsContext->m_hostType : HS_HOST_NONE;

	int count = 0;
	int ret = SceMtpClient_6D71BBD2(g_hsMtpClient, &count);
	if (ret < 0) {
		list->Clear();
		return ret;
	}

	for (int i = 0; i < count; ++i) {
		HostSelectRawHost raw;
		ret = SceMtpClient_6C381167(g_hsMtpClient, i, &raw);
		if (ret < 0) {
			list->Clear();
			return ret;
		}
		if (includeAllTypes || hsClassifyRawHostType(&raw) == expectedType)
			list->Add(&raw);
	}

	list->SortByTimestamp();

	int assigned = 0;
	ret = SceMtpClient_58CFD938(g_hsMtpClient, &assigned);
	if (ret < 0) {
		list->Clear();
		return ret;
	}

	if (assigned != 0) {
		MtpClientNetHost netHost;
		ret = g_hsMtpClient->GetNetHost(&netHost);
		if (ret < 0) {
			list->Clear();
			return ret;
		}
		HostSelectRawHost raw;
		sce_paf_memcpy(&raw, &netHost, sizeof(raw));
		if (includeAllTypes || hsClassifyRawHostType(&raw) == expectedType)
			list->OnAddOnline(&raw);
	}

	return ret;
}

HostRegisteredList::HostRegisteredList() {}
HostRegisteredList::~HostRegisteredList() {}

/* 0x8102c6e0 */
int HostRegisteredList::Refresh()
{
	return hsRefreshHostList(&m_list, false);
}

/* 0x8102c6ec */
void HostRegisteredList::Select(const HostDeviceEntry *entry)
{
	m_list.SelectByDeviceId(&entry->raw);
}

/* 0x8102c6f8 */
bool HostRegisteredList::IsFull() const
{
	return static_cast<int>(m_list.m_entries.size()) >= hsGetMaxRegisteredHosts();
}

HostUnregisteredList::HostUnregisteredList() {}
HostUnregisteredList::~HostUnregisteredList() {}

/* 0x8102c8a4 */
HostDeleteList::HostDeleteList()
{
	Refresh();
}

HostDeleteList::~HostDeleteList() {}

/* 0x8102c896 */
int HostDeleteList::Refresh()
{
	return hsRefreshHostList(&m_list, false);
}

HostSelectedDevice::~HostSelectedDevice() {}

/* 0x8102bdb8 */
HostSelectContext::HostSelectContext()
	: m_hostType(HS_HOST_NONE), m_connectionType(-1)
{
}

HostSelectContext::~HostSelectContext() {}

/* 0x8102be1a */
void HostSelectContext::SetHostType(int type)
{
	m_hostType = type;
	if (type == HS_HOST_NASNE) {
		m_connectionType = 2;
	} else if (type == 4) {
		m_connectionType = 0;
	} else {
		m_connectionType = imposeIsDolce() ? 2 : -1;
	}
}

/* 0x8102be4c */
void HostSelectContext::Reset()
{
	m_hostType = HS_HOST_NONE;
	m_connectionType = -1;
}

/* 0x8102be58 */
int HostSelectContext::LoadCurrentConnection()
{
	int ret = hsGetConnectedHost(&m_hostType, &m_connectionType);
	if (ret < 0) {
		Reset();
		return -1;
	}
	return ret;
}

/* 0x8102beb4 */
HostConnectionInfo::HostConnectionInfo()
	: m_state(0), m_netHost(NULL)
{
}

/* 0x8102bf12 */
HostConnectionInfo::~HostConnectionInfo()
{
	if (m_netHost != NULL) {
		delete m_netHost;
		m_netHost = NULL;
	}
}

/* 0x8102bf56 */
void HostConnectionInfo::SetNetHost(const HostSelectRawHost *raw)
{
	if (m_netHost != NULL)
		delete m_netHost;
	m_netHost = new HostSelectRawHost();
	sce_paf_memcpy(m_netHost, raw, sizeof(HostSelectRawHost));
}

/* 0x8102bdb8 */
void hsCreateContext()
{
	if (g_hsContext == NULL)
		g_hsContext = new HostSelectContext();
}

/* 0x8102bdf4 */
void hsDestroyContext()
{
	if (g_hsContext != NULL) {
		delete g_hsContext;
		g_hsContext = NULL;
	}
}

/* 0x8102beb4 */
void hsCreateConnInfo()
{
	if (g_hsConnInfo == NULL)
		g_hsConnInfo = new HostConnectionInfo();
}

/* 0x8102beec */
void hsDestroyConnInfo()
{
	if (g_hsConnInfo != NULL) {
		delete g_hsConnInfo;
		g_hsConnInfo = NULL;
	}
}

/* 0x8102c66a */
void hsCreateRegisteredList()
{
	if (g_hsRegisteredList == NULL)
		g_hsRegisteredList = new HostRegisteredList();
}

/* 0x8102c6b8 */
void hsDestroyRegisteredList()
{
	if (g_hsRegisteredList != NULL) {
		delete g_hsRegisteredList;
		g_hsRegisteredList = NULL;
	}
}

/* 0x8102c70e */
void hsCreateUnregisteredList()
{
	if (g_hsUnregisteredList == NULL)
		g_hsUnregisteredList = new HostUnregisteredList();
}

/* 0x8102c75c */
void hsDestroyUnregisteredList()
{
	if (g_hsUnregisteredList != NULL) {
		delete g_hsUnregisteredList;
		g_hsUnregisteredList = NULL;
	}
}

/* 0x8102c782 */
void hsCreateSelectedDevice(const HostDeviceEntry *entry)
{
	if (g_hsSelectedDevice == NULL)
		g_hsSelectedDevice = new HostSelectedDevice(entry);
}

/* 0x8102c85c */
void hsDestroySelectedDevice()
{
	if (g_hsSelectedDevice != NULL) {
		delete g_hsSelectedDevice;
		g_hsSelectedDevice = NULL;
	}
}

/* 0x8102c8a4 */
void hsCreateDeleteList()
{
	if (g_hsDeleteList == NULL)
		g_hsDeleteList = new HostDeleteList();
}

/* 0x8102c8fa */
void hsDestroyDeleteList()
{
	if (g_hsDeleteList != NULL) {
		delete g_hsDeleteList;
		g_hsDeleteList = NULL;
	}
}

/* 0x8102bfbe */
void hsCleanupSingletons()
{
	hsDestroyContext();
	hsDestroyRegisteredList();
	hsDestroyUnregisteredList();
	hsDestroySelectedDevice();
	hsDestroyDeleteList();
	hsDestroyConnInfo();
}

/* 0x8102c924 */
int hsMtpInit(MtpClient *client)
{
	if (!s_hsMtpInitialized) {
		g_hsMtpClient = client;
		s_hsMtpInitialized = true;
	}
	return 0;
}

/* 0x8102c94c */
void hsMtpTerm()
{
	if (s_hsMtpInitialized) {
		s_hsMtpInitialized = false;
		g_hsMtpClient = NULL;
	}
}

/* 0x8102c96a */
int hsUpdateConnInfo()
{
	int connected = 0;
	int ret = SceMtpClient_EFC0794A(g_hsMtpClient, &connected);
	if (ret < 0)
		return ret;
	if (!connected) {
		g_hsConnInfo->m_state = 0;
		return 0;
	}
	int mode = 0;
	ret = g_hsMtpClient->Bgdl_81138498(&mode);
	if (ret < 0)
		return ret;
	if (mode == 1) {
		g_hsConnInfo->m_state = 1;
		return 0;
	}
	MtpClientNetHost netHost;
	ret = g_hsMtpClient->GetNetHost(&netHost);
	if (ret < 0)
		return ret;
	g_hsConnInfo->m_state = 2;
	HostSelectRawHost raw;
	sce_paf_memcpy(&raw, &netHost, sizeof(raw));
	g_hsConnInfo->SetNetHost(&raw);
	return 0;
}

/* 0x8102c9fa */
int hsCheckConnection(int expectedHostType)
{
	MtpClientStatus status;
	int ret = g_hsMtpClient->Bgdl_81138432(&status);
	if (ret < 0)
		return ret;
	int mode = 0;
	ret = g_hsMtpClient->Bgdl_81138498(&mode);
	if (ret < 0)
		return ret;
	int hostType = hsClassifyHostStatus(&status);
	if (status.state == 4 || status.state == 3) {
		if (expectedHostType != 0 && hostType != expectedHostType)
			return HS_ERROR_HOST_TYPE_MISMATCH;
		return 0;
	}
	if (status.state == 0) {
		if (mode == 1)
			return (status.reason == 0xF) ? HS_ERROR_HOST_TYPE_MISMATCH
						      : HS_ERROR_NOT_CONNECTED;
		switch (status.reason) {
		case 3:
			return HS_ERROR_HOST_BUSY;
		case 4:
			return HS_ERROR_INCOMPATIBLE;
		case 5:
			return ((int)0x805400D4u);
		case 10:
			return ((int)0x805400E0u);
		case 11:
			return ((int)0x805400E1u);
		case 12:
			return ((int)0x805400E2u);
		case 13:
			return ((int)0x805400E3u);
		default:
			return HS_ERROR_NOT_CONNECTED;
		}
	}
	if (status.state == 6)
		return HS_ERROR_NET_UNAVAILABLE;
	if (status.state == 5) {
		if (expectedHostType != 0 && hostType != expectedHostType)
			return HS_ERROR_HOST_TYPE_MISMATCH;
		return HS_ERROR_WAITING_HOST;
	}
	return HS_ERROR_NOT_CONNECTED;
}

/* 0x8102cb0e */
int hsGetConnectedHost(int *outHostType, int *outMode)
{
	MtpClientStatus status;
	int ret = g_hsMtpClient->Bgdl_81138432(&status);
	if (ret < 0)
		return ret;
	if (status.state != 4 && status.state != 3)
		return HS_ERROR_NOT_CONNECTED;
	int mode = 0;
	ret = g_hsMtpClient->Bgdl_81138498(&mode);
	if (ret < 0)
		return ret;
	*outMode = mode;
	*outHostType = hsClassifyHostStatus(&status);
	return 0;
}
