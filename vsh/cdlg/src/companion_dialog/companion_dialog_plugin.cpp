/*
 * SceCompanionDialogPlugin (vs0:sys/external/libcdlg_companion.suprx).
 * PS4 Link / Second Screen / Remote Play Companion Common Dialog plugin.
 */
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <framework.h>
#include <module/module.h>
#include <std/map>
#include <std/vector>
#include <std/string>
#include <versatileparam/idparam.h>
#include <common/char_encoding.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <inputdevice/inputdevice.h>
#include <inputdevice/inputlistener.h>
#include <inputdevice/pad/pad.h>
#include <timer/timer.h>
#include <widget/core/widget.h>
#include <widget/core/event.h>
#include <widget/core/uiinputlistener.h>
#include <widget/w_button.h>
#include <widget/w_group.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_text.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "src/furl_stack.h"
#include "src/remote_play/ui/remoteplay_ui_devreg.h"

extern "C" {
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
void *__dso_handle = &__dso_handle;
void __cxa_finalize(void *dso);
SceInt32 SceCommonDialogMain_B9D0E5A8(SceInt32 slot);
void *SceCommonDialogMain_DD2CAC30(SceInt32 slot);
SceInt32 SceCommonDialogMain_5739BC42(SceInt32 slot);
SceInt32 SceCommonDialogMain_05EFC635(SceInt32 slot);
SceInt32 SceCommonDialogMain_75F10F83(SceInt32 slot);
void *sce_paf_memcpy(void *dst, const void *src, SceSize size);
void *sce_paf_memset(void *dst, int c, SceSize size);
int sce_paf_strncmp(const char *lhs, const char *rhs, SceSize n);
char *sce_paf_strncpy(char *dst, const char *src, SceSize n);
SceSize sce_paf_strlen(const char *s);
long long sce_paf_atoll(const char *nptr);
SceInt32 sceRegMgrSystemParamGetBin(SceInt32 key, void *buf, SceSize size);
SceInt32 sceRegMgrSystemParamSetBin(SceInt32 key, const void *buf, SceSize size);
SceInt32 sceRegMgrSystemParamSetInt(SceInt32 key, SceInt32 val);
SceInt32 sceNetCtlInetGetState(SceInt32 *state);
SceInt32 sceNetCtlInetGetInfo(SceInt32 code, void *info);
SceInt32 sceCompanionUtilSearchToOrbis(void);
SceInt32 sceCompanionUtilSetCallbackHandlerInternal(void (*cb)(SceUInt16, void *), SceInt32 opt);
SceInt32 SceCompanionUtil_7AB433EC(void *statusOut);
SceInt32 SceCompanionUtil_53445DBF(void *targetInfo);
SceInt32 SceCompanionUtil_2B0EF5F8(void *orbisInfo, void *dialogParam);
SceInt32 SceCompanionUtil_C93BB8F0(void *orbisInfo);
SceInt32 sceCompanionUtilStop(void);
}

static const SceInt32 kDialogSlotCompanion = 24;
static const SceInt32 kRegKeyOrbisList = 9757472;
static const SceInt32 kRegKeyOrbisCount = 5209696;
static const SceInt32 kErrCommonDialogLock = (SceInt32)0x80920063;
static const SceInt32 kErrCommonDialogUnlock = (SceInt32)0x80920064;

static const SceUInt32 kPageHashConnect = 0x0F246474U;
static const SceUInt32 kPageHashPasscode = 0xDEDA98D6U;
static const SceUInt32 kPageHashRegistPin = 0xE88F6DC4U;
static const SceUInt32 kPageHashRegistExec = 0xF6AAE7ABU;

static const SceUInt32 kHashViewContainer = 0x00DC8323U;
static const SceUInt32 kHashTplSearching = 0x6797BF3BU;
static const SceUInt32 kHashViewSearching = 0x35A946DFU;
static const SceUInt32 kHashViewSearchingBody = 0x3AF5C280U;
static const SceUInt32 kHashSearchingIcon = 0x57582729U;
static const SceUInt32 kHashSearchingBtnPanel = 0x460DDABDU;
static const SceUInt32 kHashSearchingSpinner = 0xEC1B9C53U;

static const SceUInt32 kHashTplDeviceList = 0xFA89D9F8U;
static const SceUInt32 kHashViewDeviceList = 0x1F79E4C6U;
static const SceUInt32 kHashViewDeviceListBody = 0x6DF69B8CU;
static const SceUInt32 kHashDeviceListIcon = 0x825DA2CDU;
static const SceUInt32 kHashDeviceListBtnPanel = 0x8EE78B54U;
static const SceUInt32 kHashDeviceListView = 0x34BEF718U;
static const SceUInt32 kHashDeviceListFurlRoot = 0x17F3E509U;
static const SceUInt32 kHashDeviceListTitleShort = 0x6A8FD1B4U;
static const SceUInt32 kHashDeviceListTitleLong = 0xE7FD9703U;

static const SceUInt32 kHashTplListItem = 0xB3829730U;
static const SceUInt32 kHashListItemRoot = 0x25BC11FCU;
static const SceUInt32 kHashListItemNameText = 0xB8D4E6E1U;
static const SceUInt32 kHashListItemStatusText = 0x1AF998C1U;
static const SceUInt32 kHashListItemButton = 0xE3AC049FU;
static const SceUInt32 kHashMsgStatusReady = 0x97FAEA10U;
static const SceUInt32 kHashMsgStatusStandby = 0xB8F31203U;

static const SceUInt32 kHashTplConnecting = 0x6284F8C7U;
static const SceUInt32 kHashViewConnecting = 0x2605FE11U;
static const SceUInt32 kHashViewConnectingBody = 0x1317A62FU;
static const SceUInt32 kHashConnectingBtnPanel = 0xF7763E4EU;
static const SceUInt32 kHashConnectingLabel = 0x162FEECEU;
static const SceUInt32 kHashWaitingOverlay = 0x1EF01C18U;

static const SceUInt32 kHashTplNotFound = 0x5392F775U;
static const SceUInt32 kHashViewNotFound = 0x7755E2D9U;
static const SceUInt32 kHashNotFoundBtnPanel = 0x6A810A4BU;

static const SceUInt32 kHashBtnCancel = 0x56001CF8U;
static const SceUInt32 kHashBtnRetry = 0x4E07C953U;

static const SceUInt32 kHashPasscodeRoot = 0x0ECD0592U;
static const SceUInt32 kHashPasscodeDots = 0x6B836A24U;
static const SceUInt32 kHashPasscodePromptNormal = 0xDBC612D0U;
static const SceUInt32 kHashPasscodePromptRetry = 0xD7CB6EC9U;
static const SceUInt32 kHashPasscodeBtnL2 = 0x26A2FF4AU;
static const SceUInt32 kHashPasscodeBtnR2 = 0xBE1DD4E1U;
static const SceUInt32 kHashPasscodeBtnCancel = 0xE0922287U;

static const SceUInt32 kHashRegistPinRoot = 0x59EF4573U;
static const SceUInt32 kHashRegistPinPanel = 0xBDA310ADU;
static const SceUInt32 kHashRegistExecRoot = 0xADB8B232U;
static const SceUInt32 kHashRegistExecPanel = 0xFE7BEAE9U;
static const SceUInt32 kHashRegistExecText = 0x446308E5U;

static const SceUInt32 kCompanionBtnMask = 0x30CCFU;

struct PasscodeButtonMapping {
	SceUInt32 buttonMask;
	char digit;
	char padding[3];
};

static const PasscodeButtonMapping kPasscodeButtonMap[10] = {
	{ 0x00004U, '1', { 0, 0, 0 } },
	{ 0x00001U, '2', { 0, 0, 0 } },
	{ 0x00008U, '3', { 0, 0, 0 } },
	{ 0x00002U, '4', { 0, 0, 0 } },
	{ 0x00800U, '5', { 0, 0, 0 } },
	{ 0x20000U, '6', { 0, 0, 0 } },
	{ 0x00400U, '7', { 0, 0, 0 } },
	{ 0x10000U, '8', { 0, 0, 0 } },
	{ 0x00040U, '9', { 0, 0, 0 } },
	{ 0x00080U, '0', { 0, 0, 0 } }
};

struct OrbisRegistryEntry {
	uint8_t macBytes[6];
	SceUInt32 registKeyBe;
};

struct OrbisRegistryTable {
	SceInt32 version;
	SceInt32 count;
	OrbisRegistryEntry entries[10];
	uint8_t tailBytes[20];
};

struct CompanionDialogResult {
	SceInt16 statusCode;
	uint8_t payload[42];
};

struct CompanionOrbisConnectInfo {
	SceUInt32 ipAddr;
	SceUInt16 port;
	char macHex[13];
	char passcode[5];
	SceUInt32 registKey;
};

struct CompanionSharedWork {
	uint8_t header[80];
	uint8_t connectParam[44];
	SceUInt16 modeFlag;
	uint8_t middle[34];
	CompanionDialogResult result;
	uint8_t alignGap[4];
	char lockTag[64];
};

struct CompanionDeviceRecord {
	SceUInt32 ipAddr;
	SceUInt16 port;
	SceUInt16 powerState;
	char hostName[126];
	char macHex[14];
};

struct CompanionDeviceList {
	SceUInt32 count;
	CompanionDeviceRecord devices[256];
};

struct CompanionNetCtlInfo {
	SceUInt32 device;
	uint8_t body[252];
};

static OrbisRegistryTable g_orbisRegistry;
static uint8_t g_orbisRegistryLoaded = 0;

static int DecodeHexNibble(char ch)
{
	if (ch >= '0' && ch <= '9')
		return ch - '0';
	if (ch >= 'a' && ch <= 'f')
		return ch - 'a' + 10;
	if (ch >= 'A' && ch <= 'F')
		return ch - 'A' + 10;
	return -1;
}

static void ParseHexPadded(uint8_t *dst, const char *src, SceInt32 hexLen)
{
	char padded[16];
	sce_paf_strncpy(padded, "000000000000", 13);
	sce_paf_memset(dst, 0, (SceSize)(hexLen / 2));
	if ((hexLen & 1) != 0 || hexLen > 12)
		return;

	SceInt32 actualLen = hexLen;
	for (SceInt32 idx = 0; idx < hexLen; ++idx) {
		if (src[idx] == '\0') {
			actualLen = idx;
			break;
		}
	}
	sce_paf_memcpy(padded + (hexLen - actualLen), src, (SceSize)actualLen);
	for (SceInt32 idx = 0; idx < hexLen; idx += 2) {
		int hi = DecodeHexNibble(padded[idx]);
		int lo = DecodeHexNibble(padded[idx + 1]);
		if (hi < 0 || lo < 0)
			break;
		dst[idx >> 1] = (uint8_t)((hi << 4) | lo);
	}
}

static char EncodeHexNibble(uint8_t val)
{
	return (val <= 9) ? (char)('0' + val) : (char)('a' + (val - 10));
}

static SceInt32 LoadOrbisRegistry()
{
	SceInt32 ret = sceRegMgrSystemParamGetBin(kRegKeyOrbisList, &g_orbisRegistry, sizeof(g_orbisRegistry));
	if (ret < 0 || g_orbisRegistry.version > 1) {
		sce_paf_memset(&g_orbisRegistry, 0, sizeof(g_orbisRegistry));
		g_orbisRegistry.version = 1;
		return ret;
	}
	if (g_orbisRegistry.version == 0) {
		sce_paf_memset(&g_orbisRegistry, 0, sizeof(g_orbisRegistry));
		g_orbisRegistry.version = 1;
	} else {
		g_orbisRegistry.version = 1;
	}
	g_orbisRegistryLoaded = 1;
	return ret;
}

extern "C" SceInt32 CompanionRegistrySaveOrbis(const char *ps4Mac, const char *ps4RegistKey)
{
	SceInt32 ret = LoadOrbisRegistry();
	if (ret < 0)
		return ret;

	uint8_t macBytes[6];
	ParseHexPadded(macBytes, ps4Mac, 12);

	SceInt32 matchIdx = -1;
	for (SceInt32 idx = 0; idx < g_orbisRegistry.count; ++idx) {
		bool same = true;
		for (int byteIdx = 0; byteIdx < 6; ++byteIdx) {
			if (g_orbisRegistry.entries[idx].macBytes[byteIdx] != macBytes[byteIdx]) {
				same = false;
				break;
			}
		}
		if (same) {
			matchIdx = idx;
			break;
		}
	}

	if (matchIdx < 0) {
		if (g_orbisRegistry.count < 10)
			++g_orbisRegistry.count;
		for (SceInt32 idx = 9; idx >= 1; --idx)
			g_orbisRegistry.entries[idx] = g_orbisRegistry.entries[idx - 1];
		sce_paf_memcpy(g_orbisRegistry.entries[0].macBytes, macBytes, 6);
	} else if (matchIdx > 0) {
		OrbisRegistryEntry savedEntry = g_orbisRegistry.entries[0];
		g_orbisRegistry.entries[0] = g_orbisRegistry.entries[matchIdx];
		g_orbisRegistry.entries[matchIdx] = savedEntry;
	}

	uint8_t keyBytes[4];
	ParseHexPadded(keyBytes, ps4RegistKey, 8);
	g_orbisRegistry.entries[0].registKeyBe =
		((SceUInt32)keyBytes[0] << 24) |
		((SceUInt32)keyBytes[1] << 16) |
		((SceUInt32)keyBytes[2] << 8) |
		(SceUInt32)keyBytes[3];

	ret = sceRegMgrSystemParamSetBin(kRegKeyOrbisList, &g_orbisRegistry, sizeof(g_orbisRegistry));
	if (ret >= 0)
		ret = sceRegMgrSystemParamSetInt(kRegKeyOrbisCount, g_orbisRegistry.count);
	return ret;
}

static SceInt32 GetOrbisRegistryCount()
{
	return (g_orbisRegistryLoaded != 0) ? g_orbisRegistry.count : -1;
}

static SceInt32 GetOrbisRegistryEntry(SceInt32 index, char *outMacHex, char *outKeyHex)
{
	if (g_orbisRegistryLoaded == 0 || index < 0 || index >= g_orbisRegistry.count)
		return -1;
	const OrbisRegistryEntry &entry = g_orbisRegistry.entries[index];
	for (int idx = 0; idx < 6; ++idx) {
		outMacHex[idx * 2] = EncodeHexNibble((uint8_t)(entry.macBytes[idx] >> 4));
		outMacHex[idx * 2 + 1] = EncodeHexNibble((uint8_t)(entry.macBytes[idx] & 0xF));
	}
	uint8_t keyBytes[4];
	keyBytes[0] = (uint8_t)((entry.registKeyBe >> 24) & 0xFF);
	keyBytes[1] = (uint8_t)((entry.registKeyBe >> 16) & 0xFF);
	keyBytes[2] = (uint8_t)((entry.registKeyBe >> 8) & 0xFF);
	keyBytes[3] = (uint8_t)(entry.registKeyBe & 0xFF);
	for (int idx = 0; idx < 4; ++idx) {
		outKeyHex[idx * 2] = EncodeHexNibble((uint8_t)(keyBytes[idx] >> 4));
		outKeyHex[idx * 2 + 1] = EncodeHexNibble((uint8_t)(keyBytes[idx] & 0xF));
	}
	return 0;
}

static SceInt32 LookupOrbisRegistKey(char *outKeyHex, const char *macHex)
{
	SceInt32 count = GetOrbisRegistryCount();
	if (count <= 0)
		return -1;

	char normalized[12];
	for (SceInt32 idx = 0; idx < count; ++idx) {
		char entryMac[12];
		char entryKey[8];
		GetOrbisRegistryEntry(idx, entryMac, entryKey);
		sce_paf_memcpy(normalized, macHex, 12);
		for (int pos = 0; pos < 12; ++pos) {
			if (normalized[pos] >= 'A' && normalized[pos] <= 'F')
				normalized[pos] = (char)(normalized[pos] + 32);
		}
		if (sce_paf_strncmp(entryMac, normalized, 12) == 0) {
			sce_paf_memset(outKeyHex, 0, 10);
			sce_paf_memcpy(outKeyHex, entryKey, 8);
			return 0;
		}
	}
	return -1;
}

static bool HasRegisteredOrbisKey(const char *macHex)
{
	char keyHex[12];
	return LookupOrbisRegistKey(keyHex, macHex) == 0;
}

template <typename WidgetT>
static __attribute__((always_inline)) inline WidgetT *FindTypedChild(paf::ui::Widget *parent, SceUInt32 hash)
{
	if (parent->FindChild(paf::IDParam(hash), 0) == 0)
		return 0;
	paf::ui::Widget *child = parent->FindChild(paf::IDParam(hash), 0);
	if (!child->IsInherit(WidgetT::TypeName()))
		return 0;
	return static_cast<WidgetT *>(parent->FindChild(paf::IDParam(hash), 0));
}

class CompanionDialogManager;
class CompanionPageManager;
class CompanionSceneManager;
class CompanionConnectPage;
class CompanionPasscodePage;
class CompanionRegistPinPage;
class CompanionRegistExecPage;

static CompanionDialogManager *g_dialogManager = 0;
static CompanionPageManager *g_pageManager = 0;
static CompanionSceneManager *g_sceneManager = 0;
static CompanionConnectPage *g_connectPageInstance = 0;
static bool g_companionUtilReady = false;

class CompanionPageBase {
public:
	CompanionPageBase(paf::Plugin *plugin, const paf::IDParam &pageId)
		: m_stateSlot(0)
		, m_plugin(plugin)
		, m_pageId(pageId)
		, m_isOpen(false)
		, m_rootWidget(0)
	{
	}
	virtual ~CompanionPageBase() {}
	virtual void OnCreate() {}
	virtual void OnInit(paf::ui::Widget *widget) { m_rootWidget = widget; }
	virtual void OnUpdate() {}
	virtual void OnClose() {}

	paf::Plugin *GetPlugin() const { return m_plugin; }
	const paf::IDParam &GetPageId() const { return m_pageId; }

protected:
	SceUInt32 m_stateSlot;
	paf::Plugin *m_plugin;
	paf::IDParam m_pageId;
	bool m_isOpen;
	paf::ui::Widget *m_rootWidget;
};

class CompanionSceneManager {
public:
	CompanionSceneManager()
		: m_headerWord(0)
	{
	}
	~CompanionSceneManager() {}

	SceInt32 OpenPage(paf::Plugin *plugin, const paf::IDParam &pageId,
		const paf::Plugin::PageOpenParam &param)
	{
		plugin->PageOpen(pageId, param);
		return 0;
	}

	SceInt32 RegisterActivePage(SceUInt32 hash, CompanionPageBase *page)
	{
		if (m_activePages.find(hash) != m_activePages.end())
			return -1;
		m_activePages.insert(paf::pair<SceUInt32, CompanionPageBase *>(hash, page));
		return 0;
	}

	SceInt32 MarkPageForRemoval(SceUInt32 hash)
	{
		if (m_activePages.find(hash) == m_activePages.end())
			return -1;
		m_pendingRemove.push_back(hash);
		return 0;
	}

	SceInt32 ClosePage(paf::Plugin *plugin, const paf::IDParam &pageId)
	{
		MarkPageForRemoval(pageId.GetIDHash());
		paf::Plugin::PageCloseParam closeParam;
		plugin->PageClose(pageId, closeParam);
		return 0;
	}

	void UpdateAll()
	{
		if (m_activePages.size() == 0)
			return;
		for (paf::map<SceUInt32, CompanionPageBase *>::iterator it = m_activePages.begin();
			it != m_activePages.end(); ++it) {
			it->second->OnUpdate();
		}
		for (paf::vector<SceUInt32>::iterator it = m_pendingRemove.begin();
			it != m_pendingRemove.end(); ++it) {
			paf::map<SceUInt32, CompanionPageBase *>::iterator found = m_activePages.find(*it);
			if (found != m_activePages.end())
				m_activePages.erase(found);
		}
		m_pendingRemove.clear();
	}

private:
	SceUInt32 m_headerWord;
	paf::map<SceUInt32, CompanionPageBase *> m_activePages;
	paf::vector<SceUInt32> m_pendingRemove;
};

class CompanionDialogManager {
public:
	CompanionDialogManager()
		: m_state(0)
		, m_isRemotePlayMode(false)
	{
		sce_paf_memset(&m_targetInfo, 0, sizeof(m_targetInfo));
	}
	virtual ~CompanionDialogManager();

	SceInt32 InitUI(paf::Plugin *plugin);
	__attribute__((noinline)) SceInt32 SetResult(const CompanionDialogResult *result);
	SceInt32 Start(paf::Plugin *plugin);
	SceInt32 Stop(paf::Plugin *plugin);
	SceInt32 ConnectToOrbis(CompanionOrbisConnectInfo *info);
	SceInt32 FinishDialog()
	{
		SceCommonDialogMain_05EFC635(kDialogSlotCompanion);
		return 0;
	}
	void Update();

	bool IsRemotePlayMode() const { return m_isRemotePlayMode; }
	CompanionOrbisConnectInfo *GetTargetInfo() { return &m_targetInfo; }
	SceUInt32 GetTargetIpAddr() const
	{
		CompanionOrbisConnectInfo copy;
		sce_paf_memcpy(&copy, &m_targetInfo, sizeof(copy));
		SceCompanionUtil_53445DBF(&copy);
		return copy.ipAddr;
	}

private:
	SceInt32 m_state;
	bool m_isRemotePlayMode;
	uint8_t m_alignPad[3];
	CompanionOrbisConnectInfo m_targetInfo;
};

class PasscodePadListener : public paf::ui::UIPadListener {
public:
	PasscodePadListener(paf::ui::Environment *env, CompanionPasscodePage *page)
		: paf::ui::UIPadListener(env)
		, m_page(page)
		, m_keyHeld(true)
	{
	}
	virtual ~PasscodePadListener() {}
	virtual void OnUpdate(const paf::inputdevice::Data *data);

	void HandleButtonMask(SceUInt32 mask);
	bool IsFull() const { return m_digits.size() == 4; }
	bool IsKeyHeld() const { return m_keyHeld; }
	void SetKeyHeld(bool held) { m_keyHeld = held; }

private:
	CompanionPasscodePage *m_page;
	bool m_keyHeld;
	paf::string m_digits;
};

class CompanionPasscodePage : public CompanionPageBase {
public:
	CompanionPasscodePage(paf::Plugin *plugin, const paf::IDParam &pageId)
		: CompanionPageBase(plugin, pageId)
		, m_isRetry(false)
		, m_phase(0)
		, m_closeTimer(0.0f)
		, m_closeResult(0)
	{
	}
	virtual ~CompanionPasscodePage() {}

	virtual void OnInit(paf::ui::Widget *widget);
	virtual void OnUpdate();

	void SetRetryMode(bool retry) { m_isRetry = retry; }
	bool IsFinished() const { return m_phase == 2 || m_phase == 3; }
	SceInt32 GetCloseResult() const { return m_closeResult; }
	void OnPasscodeInput(const paf::string &digits);
	void BeginClose(SceInt32 result);

private:
	void SetupControls();
	static void OnButtonL2Clicked(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);
	static void OnButtonR2Clicked(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);
	static void OnCancelClicked(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);

	bool m_isRetry;
	SceInt32 m_phase;
	paf::Timer m_closeTimer;
	SceInt32 m_closeResult;
	paf::common::SharedPtr<paf::inputdevice::InputListener> m_padListener;
};

class CompanionRegistExecPage : public CompanionPageBase {
public:
	CompanionRegistExecPage(paf::Plugin *plugin, const paf::IDParam &pageId)
		: CompanionPageBase(plugin, pageId)
		, m_phase(0)
		, m_timer(0.0f)
		, m_result(0)
	{
	}
	virtual ~CompanionRegistExecPage() {}

	virtual void OnInit(paf::ui::Widget *widget);
	virtual void OnUpdate();

	bool IsFinished() const { return m_phase == 0 || m_phase == 4 || m_phase == 5; }
	bool IsCanceled() const { return (m_phase == 5) && (m_result == 2); }

private:
	void BeginClose(bool slidePanel, bool slideText);

	SceInt32 m_phase;
	paf::Timer m_timer;
	SceInt32 m_result;
	CompanionSpinnerAnimator m_spinner;
};

class CompanionRegistPinPage : public CompanionPageBase {
public:
	CompanionRegistPinPage(paf::Plugin *plugin, const paf::IDParam &pageId)
		: CompanionPageBase(plugin, pageId)
		, m_phase(0)
		, m_timer(0.0f)
		, m_result(0)
	{
	}
	virtual ~CompanionRegistPinPage() {}

	virtual void OnInit(paf::ui::Widget *widget);
	virtual void OnUpdate();

	bool IsFinished() const { return m_phase == 0 || m_phase == 3; }
	bool IsCanceled() const { return (m_phase == 3) && (m_result == 2); }

private:
	void BeginClose(bool slidePanel);

	SceInt32 m_phase;
	paf::Timer m_timer;
	SceInt32 m_result;
};

class CompanionConnectPage : public CompanionPageBase {
public:
	CompanionConnectPage(paf::Plugin *plugin, const paf::IDParam &pageId)
		: CompanionPageBase(plugin, pageId)
		, m_phase(0)
		, m_currentViewHash(0)
		, m_waitingTwoStageFade(false)
		, m_errorDialogHandle(-1)
		, m_needPollStop(false)
		, m_connectViaDirect(false)
		, m_pendingErrorCode(0)
		, m_deviceListDirty(false)
		, m_utilEventKind(0)
		, m_utilEventDetail(0)
		, m_freezeSearchUpdates(false)
		, m_searchTimer(0.0f)
		, m_waitingOverlayDirty(false)
		, m_furlStack(0)
	{
		g_connectPageInstance = this;
		sce_paf_memset(&m_incomingDevices, 0, sizeof(m_incomingDevices));
		sce_paf_memset(&m_activeDevices, 0, sizeof(m_activeDevices));
	}
	virtual ~CompanionConnectPage() {}

	virtual void OnInit(paf::ui::Widget *widget);
	virtual void OnUpdate();
	virtual void OnClose() { CloseCurrentViewImmediate(); }

	void SetupListItem(SceUInt32 index, paf::ui::ListItem *item);
	void FinishWithStatus(SceUInt16 statusCode);

private:
	void AnimateViewEntrance(paf::ui::Widget *rootWidget, SceUInt32 viewHash);
	void AnimateViewExit(paf::ui::Widget *rootWidget, SceUInt32 viewHash);
	void ShowSearchingView(bool fadeIn);
	void ShowDeviceListView();
	void ShowConnectingView(bool slideLabel);
	void ShowNotFoundView();
	void CloseCurrentViewImmediate();
	void TransitionOutCurrentView(bool twoStage);
	void HideWaitingOverlay(float fadeMs);
	__attribute__((noinline)) bool CheckSelectedDeviceReady();
	void OpenPasscodePage(bool retry);
	void OpenDevRegPage();
	SceInt32 ShowCommonErrorDialog(SceInt32 errorCode, SceUInt16 closeStatus);
	void RefreshDeviceList();
	void InitDeviceListView(paf::ui::Widget *listRoot);
	void SelectDevice(SceUInt32 index);
	void OnCompanionUtilEvent(SceUInt16 eventKind, void *eventArg);

	static void OnCompanionUtilCallback(SceUInt16 eventKind, void *eventArg);
	static void OnButtonClicked(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);
	static void OnHeaderTextBoundsChanged(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);
	static void OnViewFadeOutComplete(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *widget, void *userData, void *extra);
	static void OnSearchSpinnerTick(void *userData);

	SceInt32 m_phase;
	SceUInt32 m_currentViewHash;
	bool m_waitingTwoStageFade;
	SceInt32 m_errorDialogHandle;
	bool m_needPollStop;
	bool m_connectViaDirect;
	SceInt32 m_pendingErrorCode;
	bool m_deviceListDirty;
	CompanionDeviceList m_incomingDevices;
	CompanionDeviceList m_activeDevices;
	SceUInt16 m_utilEventKind;
	SceInt32 m_utilEventDetail;
	bool m_freezeSearchUpdates;
	paf::Timer m_searchTimer;
	bool m_waitingOverlayDirty;
	CompanionSpinnerAnimator m_spinner;
	FurlStack *m_furlStack;
};

class DeviceListItemFactory : public paf::ui::listview::ItemFactory {
public:
	virtual ~DeviceListItemFactory() {}
	virtual paf::ui::ListItem *Create(CreateParam &param)
	{
		paf::Plugin *plugin = g_connectPageInstance->GetPlugin();
		paf::Plugin::TemplateOpenParam openParam;
		plugin->TemplateOpen(param.m_parent, paf::IDParam(kHashTplListItem), openParam);
		paf::ui::ListItem *item = FindTypedChild<paf::ui::ListItem>(param.m_parent, kHashListItemRoot);
		item->m_name = paf::IDParam("");
		paf::math::v4 cellSize = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
		item->SetSize(cellSize, 0, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, 0, 0);
		item->SetAdjust(1, item->m_adjust_y, item->m_adjust_z);
		g_connectPageInstance->SetupListItem((SceUInt32)param.m_cell, item);
		item->Hide(0xff, 0, 0, 0.0f);
		item->Show(0xff, new paf::Timer(250.0f), 0, 0.0f);
		return item;
	}
	virtual void Start(StartParam &param) { (void)param; }
	virtual void Stop(StopParam &param) { (void)param; }
	virtual void Dispose(DisposeParam &param)
	{
		if (param.m_item != 0)
			param.m_item->DestroyWidget();
	}
};

class ConnectErrorOpenHandler : public CommonGuiMessageDialogOpenHandler {
public:
	virtual ~ConnectErrorOpenHandler() {}
	virtual void operator()(CommonGuiMessageDialogParam *param)
	{
		(void)param;
	}
};

class ConnectErrorCloseHandler : public CommonGuiDialogHandler {
public:
	ConnectErrorCloseHandler(CompanionConnectPage *page, SceUInt16 statusCode)
		: m_page(page)
		, m_statusCode(statusCode)
	{
	}
	virtual ~ConnectErrorCloseHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		m_page->FinishWithStatus(m_statusCode);
	}

private:
	CompanionConnectPage *m_page;
	SceUInt16 m_statusCode;
};

class CompanionPageManager {
public:
	CompanionPageManager()
		: m_headerWord(0)
		, m_connectPage(0)
		, m_passcodePage(0)
		, m_registPinPage(0)
		, m_registExecPage(0)
	{
	}
	~CompanionPageManager()
	{
		delete m_connectPage;
		m_connectPage = 0;
		delete m_passcodePage;
		m_passcodePage = 0;
		delete m_registPinPage;
		m_registPinPage = 0;
		delete m_registExecPage;
		m_registExecPage = 0;
	}

	SceInt32 CreatePages(paf::Plugin *plugin)
	{
		if (m_connectPage == 0)
			m_connectPage = new CompanionConnectPage(plugin, paf::IDParam(kPageHashConnect));
		if (m_passcodePage == 0)
			m_passcodePage = new CompanionPasscodePage(plugin, paf::IDParam(kPageHashPasscode));
		if (m_registPinPage == 0)
			m_registPinPage = new CompanionRegistPinPage(plugin, paf::IDParam(kPageHashRegistPin));
		if (m_registExecPage == 0)
			m_registExecPage = new CompanionRegistExecPage(plugin, paf::IDParam(kPageHashRegistExec));
		return 0;
	}

	SceInt32 RegisterPagePlugin(SceInt32 tableIndex, paf::Plugin *plugin);

	static void OnPageInitDispatch(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData)
	{
		(void)eventId;
		(void)event;
		(void)userData;
		paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(handler);
		if (g_pageManager == 0 || widget == 0)
			return;
		SceUInt32 hash = widget->m_name.GetIDHash();
		if (hash == kPageHashRegistExec && g_pageManager->m_registExecPage != 0)
			g_pageManager->m_registExecPage->OnInit(widget);
		else if (hash == kPageHashRegistPin && g_pageManager->m_registPinPage != 0)
			g_pageManager->m_registPinPage->OnInit(widget);
		else if (hash == kPageHashPasscode && g_pageManager->m_passcodePage != 0)
			g_pageManager->m_passcodePage->OnInit(widget);
		else if (hash == kPageHashConnect && g_pageManager->m_connectPage != 0)
			g_pageManager->m_connectPage->OnInit(widget);
	}

	CompanionConnectPage *GetConnectPage() const { return m_connectPage; }
	CompanionPasscodePage *GetPasscodePage() const { return m_passcodePage; }
	CompanionRegistPinPage *GetRegistPinPage() const { return m_registPinPage; }
	CompanionRegistExecPage *GetRegistExecPage() const { return m_registExecPage; }

private:
	SceUInt32 m_headerWord;
	CompanionConnectPage *m_connectPage;
	CompanionPasscodePage *m_passcodePage;
	CompanionRegistPinPage *m_registPinPage;
	CompanionRegistExecPage *m_registExecPage;
	paf::map<SceUInt32, paf::Plugin *> m_pagePlugins;
};

static const paf::InitEventFunctionEntry s_companionInitEvents[] = {
	{ paf::IDParam(kPageHashConnect), CompanionPageManager::OnPageInitDispatch },
	{ paf::IDParam(kPageHashPasscode), CompanionPageManager::OnPageInitDispatch },
	{ paf::IDParam(kPageHashRegistPin), CompanionPageManager::OnPageInitDispatch },
	{ paf::IDParam(kPageHashRegistExec), CompanionPageManager::OnPageInitDispatch },
	{ paf::IDParam((SceUInt32)0), 0 }
};

struct CompanionInitTableEntry {
	SceInt32 tableId;
	const paf::InitEventFunctionEntry *entries;
};

static const CompanionInitTableEntry s_companionInitTables[] = {
	{ 0, s_companionInitEvents }
};

SceInt32 CompanionPageManager::RegisterPagePlugin(SceInt32 tableIndex, paf::Plugin *plugin)
{
	const paf::InitEventFunctionEntry *entries = 0;
	for (SceSize idx = 0; idx < 1; ++idx) {
		if (s_companionInitTables[idx].tableId == tableIndex) {
			entries = s_companionInitTables[idx].entries;
			break;
		}
	}
	if (entries == 0)
		return 0;

	plugin->SetInitEventHandler(entries);
	for (SceUInt32 idx = 0; idx < 256U; ++idx) {
		SceUInt32 hash = entries[idx].id.GetIDHash();
		if (hash == 0)
			break;
		if (m_pagePlugins.find(hash) != m_pagePlugins.end())
			return -1;
		m_pagePlugins.insert(paf::pair<SceUInt32, paf::Plugin *>(hash, plugin));
	}
	return 0;
}

void PasscodePadListener::HandleButtonMask(SceUInt32 mask)
{
	if (m_digits.size() == 4 || m_keyHeld)
		return;
	m_keyHeld = true;
	paf::Framework::Instance()->PlayCommonSE(1, 0.0f, false);
	PasscodeButtonMapping table[10];
	sce_paf_memcpy(table, kPasscodeButtonMap, sizeof(table));
	for (SceUInt32 idx = 0; idx < 10U; ++idx) {
		if ((table[idx].buttonMask & mask) != 0) {
			m_digits.append(1, table[idx].digit);
			break;
		}
	}
	m_page->OnPasscodeInput(m_digits);
}

void PasscodePadListener::OnUpdate(const paf::inputdevice::Data *data)
{
	if (data == 0 || data->m_pad_data == 0 || m_digits.size() == 4)
		return;
	SceUInt32 pressed = data->m_pad_data->buttons & kCompanionBtnMask;
	if (pressed != 0)
		HandleButtonMask(pressed);
	else
		m_keyHeld = false;
}

void CompanionPasscodePage::BeginClose(SceInt32 result)
{
	if (m_phase != 1)
		return;
	m_closeResult = result;
	paf::ui::Widget *panel = m_rootWidget->FindChild(paf::IDParam(kHashPasscodeRoot), 0);
	if (panel != 0)
		panel->Hide(0xff, new paf::Timer(250.0f), 0, 0.0f);
	m_closeTimer.InitTimer(250.0f, paf::Timer::FUNC_LINEAR, paf::Timer::REPEAT_NONE, -1, 0);
	m_phase = 2;
}

void CompanionPasscodePage::OnPasscodeInput(const paf::string &digits)
{
	if (m_phase != 1)
		return;

	SceSize count = digits.size();
	for (SceSize idx = 0; idx < count; ++idx) {
		paf::ui::Widget *dotRow = m_rootWidget->FindChild(paf::IDParam(kHashPasscodeDots), 0);
		paf::ui::Widget *slot = dotRow->GetChild((SceInt32)idx);
		paf::ui::Widget *dot = slot->GetChild(0);
		dot->Show(0xff, 0, 0, 0.0f);
	}
	for (SceSize idx = count; idx < 4; ++idx) {
		paf::ui::Widget *dotRow = m_rootWidget->FindChild(paf::IDParam(kHashPasscodeDots), 0);
		paf::ui::Widget *slot = dotRow->GetChild((SceInt32)idx);
		paf::ui::Widget *dot = slot->GetChild(0);
		dot->Hide(0xff, 0, 0, 0.0f);
	}

	if (count == 4 && g_dialogManager != 0) {
		CompanionOrbisConnectInfo *info = g_dialogManager->GetTargetInfo();
		for (int idx = 0; idx < 4; ++idx)
			info->passcode[idx] = digits.c_str()[idx];
		BeginClose(1);
	}
}

void CompanionPasscodePage::OnButtonL2Clicked(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	CompanionPasscodePage *page = static_cast<CompanionPasscodePage *>(userData);
	PasscodePadListener *listener = static_cast<PasscodePadListener *>(page->m_padListener.get());
	if (listener == 0)
		return;
	listener->HandleButtonMask(0x10000U);
	if (!listener->IsFull())
		listener->SetKeyHeld(false);
}

void CompanionPasscodePage::OnButtonR2Clicked(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	CompanionPasscodePage *page = static_cast<CompanionPasscodePage *>(userData);
	PasscodePadListener *listener = static_cast<PasscodePadListener *>(page->m_padListener.get());
	if (listener == 0)
		return;
	listener->HandleButtonMask(0x20000U);
	if (!listener->IsFull())
		listener->SetKeyHeld(false);
}

void CompanionPasscodePage::OnCancelClicked(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	CompanionPasscodePage *page = static_cast<CompanionPasscodePage *>(userData);
	page->BeginClose(2);
}

void CompanionPasscodePage::SetupControls()
{
	for (SceInt32 idx = 0; idx < 4; ++idx) {
		paf::ui::Widget *dotRow = m_rootWidget->FindChild(paf::IDParam(kHashPasscodeDots), 0);
		paf::ui::Widget *slot = dotRow->GetChild(idx);
		paf::ui::Widget *dot = slot->GetChild(0);
		dot->Hide(0xff, 0, 0, 0.0f);
	}

	paf::ui::Widget *normalMsg = m_rootWidget->FindChild(paf::IDParam(kHashPasscodePromptNormal), 0);
	paf::ui::Widget *retryMsg = m_rootWidget->FindChild(paf::IDParam(kHashPasscodePromptRetry), 0);
	if (m_isRetry) {
		normalMsg->Hide(0xff, 0, 0, 0.0f);
		retryMsg->Show(0xff, 0, 0, 0.0f);
	} else {
		normalMsg->Show(0xff, 0, 0, 0.0f);
		retryMsg->Hide(0xff, 0, 0, 0.0f);
	}

	paf::ui::Widget *l2Btn = m_rootWidget->FindChild(paf::IDParam(kHashPasscodeBtnL2), 0);
	if (l2Btn != 0) {
		l2Btn->AddEventListener(0x10000008, new paf::ui::EventCBListener(OnButtonL2Clicked, this), true);
		l2Btn->EnableFocusEvent(false);
	}
	paf::ui::Widget *r2Btn = m_rootWidget->FindChild(paf::IDParam(kHashPasscodeBtnR2), 0);
	if (r2Btn != 0) {
		r2Btn->AddEventListener(0x10000008, new paf::ui::EventCBListener(OnButtonR2Clicked, this), true);
		r2Btn->EnableFocusEvent(false);
	}
	paf::ui::Widget *cancelBtn = m_rootWidget->FindChild(paf::IDParam(kHashPasscodeBtnCancel), 0);
	if (cancelBtn != 0) {
		cancelBtn->AddEventListener(0x10000008, new paf::ui::EventCBListener(OnCancelClicked, this), true);
		cancelBtn->EnableFocusEvent(false);
	}

	paf::common::SharedPtr<paf::inputdevice::InputListener> listener(
		new PasscodePadListener(m_rootWidget->m_env, this));
	m_padListener = listener;
	if (m_padListener.get() != 0) {
		m_padListener->m_type = paf::inputdevice::DEVICE_TYPE_TOUCHSCREEN_BACK;
		paf::inputdevice::AddInputListener(m_padListener);
	}
	m_phase = 1;
}

void CompanionPasscodePage::OnInit(paf::ui::Widget *widget)
{
	CompanionPageBase::OnInit(widget);
	g_sceneManager->RegisterActivePage(m_pageId.GetIDHash(), this);
	m_closeResult = 2;
	m_rootWidget->Hide(0xff, 0, 0, 0.0f);
	m_rootWidget->Show(0xff, new paf::Timer(250.0f), 0, 0.0f);
	SetupControls();
}

void CompanionPasscodePage::OnUpdate()
{
	if (m_phase != 2)
		return;
	if (m_padListener.get() != 0) {
		paf::inputdevice::DelInputListener(m_padListener);
		m_padListener.reset();
	}
	m_closeTimer.DoTick();
	if (m_closeTimer.IsFinished()) {
		g_sceneManager->ClosePage(m_plugin, m_pageId);
		m_phase = 3;
	}
}

void CompanionRegistExecPage::OnInit(paf::ui::Widget *widget)
{
	CompanionPageBase::OnInit(widget);
	g_sceneManager->RegisterActivePage(m_pageId.GetIDHash(), this);
	m_result = 0;

	paf::ui::Widget *panel = m_rootWidget->FindChild(paf::IDParam(kHashRegistExecRoot), 0);
	panel->Hide(0xff, 0, 0, 0.0f);
	panel->Show(0xff, new paf::Timer(250.0f), 0, 0.0f);

	RemotePlayUiInitWaitPage(widget);
	m_spinner.Start(widget);
	m_timer.InitTimer(250.0f, paf::Timer::FUNC_LINEAR, paf::Timer::REPEAT_NONE, -1, 0);
	m_phase = 1;
}

void CompanionRegistExecPage::BeginClose(bool slidePanel, bool slideText)
{
	paf::ui::Widget *panel = m_rootWidget->FindChild(paf::IDParam(kHashRegistExecRoot), 0);
	panel->Hide(0xff, new paf::Timer(250.0f), 0, 0.0f);
	m_timer.InitTimer(250.0f, paf::Timer::FUNC_LINEAR, paf::Timer::REPEAT_NONE, -1, 0);
	m_spinner.Stop();

	if (slidePanel) {
		paf::ui::Widget *bottomPanel = m_rootWidget->FindChild(paf::IDParam(kHashRegistExecPanel), 0);
		paf::math::v4 size = *bottomPanel->GetSize(0);
		paf::math::v4 pos = bottomPanel->GetPos(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(pos.extract_y() - size.extract_y());
		bottomPanel->SetPos(pos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, 0, 0);
	}

	if (slideText) {
		m_phase = 4;
		paf::ui::Widget *statusText = m_rootWidget->FindChild(paf::IDParam(kHashRegistExecText), 0);
		paf::math::v4 pos = statusText->GetPos(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(pos.extract_y() - 20.0f);
		statusText->SetPos(pos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, 0, 0);
	} else {
		m_phase = 3;
	}
}

void CompanionRegistExecPage::OnUpdate()
{
	switch (m_phase) {
	case 1:
		m_timer.DoTick();
		if (m_timer.IsFinished())
			m_phase = 2;
		break;
	case 2: {
		SceInt32 state = RemotePlayUiGetRegistState();
		switch (state) {
		case 1:
			return;
		case 4:
			if (!m_spinner.IsCyclePause())
				return;
			m_result = 1;
			BeginClose(false, true);
			break;
		case 3:
			BeginClose(false, false);
			break;
		default:
			BeginClose(true, false);
			break;
		}
		if (m_phase != 2)
			RemotePlayUiStop(m_plugin);
		break;
	}
	case 3:
		m_timer.DoTick();
		if (m_timer.IsFinished()) {
			SceInt32 state = RemotePlayUiGetRegistState();
			if (state == 3) {
				paf::Plugin::PageOpenParam openParam;
				openParam.overwrite_draw_priority = 100;
				g_sceneManager->OpenPage(m_plugin, paf::IDParam(kPageHashRegistPin), openParam);
				m_result = 1;
			} else {
				m_result = 2;
			}
			g_sceneManager->ClosePage(m_plugin, m_pageId);
			m_phase = 5;
		}
		break;
	case 4:
		m_timer.DoTick();
		if (m_timer.IsFinished()) {
			g_sceneManager->ClosePage(m_plugin, m_pageId);
			m_phase = 5;
		}
		break;
	default:
		break;
	}
}

void CompanionRegistPinPage::OnInit(paf::ui::Widget *widget)
{
	CompanionPageBase::OnInit(widget);
	g_sceneManager->RegisterActivePage(m_pageId.GetIDHash(), this);
	m_result = 0;

	m_rootWidget->Hide(0xff, 0, 0, 0.0f);
	m_rootWidget->Show(0xff, new paf::Timer(250.0f), 0, 0.0f);
	RemotePlayUiStart(m_plugin);
	RemotePlayUiInitPinPage(widget);
	m_phase = 1;
}

void CompanionRegistPinPage::BeginClose(bool slidePanel)
{
	paf::ui::Widget *panel = m_rootWidget->FindChild(paf::IDParam(kHashRegistPinRoot), 0);
	panel->Hide(0xff, new paf::Timer(250.0f), 0, 0.0f);
	m_timer.InitTimer(250.0f, paf::Timer::FUNC_LINEAR, paf::Timer::REPEAT_NONE, -1, 0);

	if (slidePanel) {
		paf::ui::Widget *bottomPanel = m_rootWidget->FindChild(paf::IDParam(kHashRegistPinPanel), 0);
		paf::math::v4 size = *bottomPanel->GetSize(0);
		paf::math::v4 pos = bottomPanel->GetPos(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(pos.extract_y() - size.extract_y());
		bottomPanel->SetPos(pos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, 0, 0);
	}
	m_phase = 2;
}

void CompanionRegistPinPage::OnUpdate()
{
	if (m_phase == 1) {
		SceInt32 state = RemotePlayUiGetPinState();
		if (state == 2)
			BeginClose(true);
		else if (state == 3)
			BeginClose(false);
	} else if (m_phase == 2) {
		m_timer.DoTick();
		if (m_timer.IsFinished()) {
			if (RemotePlayUiGetPinState() == 3) {
				paf::Plugin::PageOpenParam openParam;
				openParam.overwrite_draw_priority = 100;
				g_sceneManager->OpenPage(m_plugin, paf::IDParam(kPageHashRegistExec), openParam);
				m_result = 1;
			} else {
				RemotePlayUiStop(m_plugin);
				m_result = 2;
			}
			g_sceneManager->ClosePage(m_plugin, m_pageId);
			m_phase = 3;
		}
	}
}

void CompanionConnectPage::AnimateViewEntrance(paf::ui::Widget *rootWidget, SceUInt32 viewHash)
{
	if (g_dialogManager == 0 || !g_dialogManager->IsRemotePlayMode())
		return;

	SceUInt32 iconHash = 0;
	if (viewHash == kHashViewSearching)
		iconHash = kHashSearchingIcon;
	else if (viewHash == kHashViewDeviceList)
		iconHash = kHashDeviceListIcon;
	if (iconHash != 0) {
		paf::ui::Widget *icon = rootWidget->FindChild(paf::IDParam(iconHash), 0);
		if (icon != 0) {
			paf::math::v4 origPos = icon->GetPos(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			paf::math::v4 startPos = origPos;
			startPos.set_x(origPos.extract_x() + 400.0f);
			icon->SetPos(startPos, 0, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, 0, 0);
			icon->SetPos(origPos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, 0, 0);
		}
	}

	SceUInt32 panelHash = 0;
	if (viewHash == kHashViewSearching)
		panelHash = kHashSearchingBtnPanel;
	else if (viewHash == kHashViewDeviceList)
		panelHash = kHashDeviceListBtnPanel;
	else if (viewHash == kHashViewNotFound)
		panelHash = kHashNotFoundBtnPanel;
	else if (viewHash == kHashViewConnecting)
		panelHash = kHashConnectingBtnPanel;
	if (panelHash != 0) {
		paf::ui::Widget *panel = rootWidget->FindChild(paf::IDParam(panelHash), 0);
		paf::math::v4 origPos = panel->GetPos(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		paf::math::v4 startPos = origPos;
		paf::math::v4 size = *panel->GetSize(0);
		startPos.set_y(origPos.extract_y() - size.extract_y());
		panel->SetPos(startPos, 0, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, 0, 0);
		panel->SetPos(origPos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, 0, 0);
	}
}

void CompanionConnectPage::AnimateViewExit(paf::ui::Widget *rootWidget, SceUInt32 viewHash)
{
	if (g_dialogManager == 0 || !g_dialogManager->IsRemotePlayMode())
		return;

	SceUInt32 iconHash = 0;
	if (viewHash == kHashViewSearching)
		iconHash = kHashSearchingIcon;
	else if (viewHash == kHashViewDeviceList)
		iconHash = kHashDeviceListIcon;
	if (iconHash != 0) {
		paf::ui::Widget *icon = rootWidget->FindChild(paf::IDParam(iconHash), 0);
		if (icon != 0) {
			paf::math::v4 pos = icon->GetPos(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_x(pos.extract_x() + 400.0f);
			icon->SetPos(pos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, 0, 0);
		}
	}

	SceUInt32 panelHash = 0;
	if (viewHash == kHashViewSearching)
		panelHash = kHashSearchingBtnPanel;
	else if (viewHash == kHashViewDeviceList)
		panelHash = kHashDeviceListBtnPanel;
	else if (viewHash == kHashViewNotFound)
		panelHash = kHashNotFoundBtnPanel;
	else if (viewHash == kHashViewConnecting)
		panelHash = kHashConnectingBtnPanel;
	if (panelHash != 0) {
		paf::ui::Widget *panel = rootWidget->FindChild(paf::IDParam(panelHash), 0);
		paf::math::v4 pos = panel->GetPos(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		paf::math::v4 size = *panel->GetSize(0);
		pos.set_y(pos.extract_y() - size.extract_y());
		panel->SetPos(pos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, 0, 0);
	}
}

void CompanionConnectPage::OnSearchSpinnerTick(void *userData)
{
	paf::ui::Widget *root = static_cast<paf::ui::Widget *>(userData);
	paf::ui::Widget *spinner = root->FindChild(paf::IDParam(kHashSearchingSpinner), 0);
	if (spinner != 0) {
		paf::math::v4 rot = spinner->GetRot(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), 0);
		rot.set_z(rot.extract_z() - 0.104719736f);
		spinner->SetRot(rot, 0, 0, paf::ui::Widget::ANIM_ROT, 0, 0.0f, 0, 0);
	}
}

void CompanionConnectPage::ShowSearchingView(bool fadeIn)
{
	paf::ui::Widget *container = m_rootWidget->FindChild(paf::IDParam(kHashViewContainer), 0);
	paf::Plugin::TemplateOpenParam openParam;
	m_plugin->TemplateOpen(container, paf::IDParam(kHashTplSearching), openParam);
	paf::ui::Widget *view = container->FindChild(paf::IDParam(kHashViewSearching), 0);
	paf::ui::Button *cancelBtn = FindTypedChild<paf::ui::Button>(view, kHashBtnCancel);
	cancelBtn->AddEventListener(0x10000008, new paf::ui::EventCBListener(OnButtonClicked, this), false);
	paf::common::MainThreadCallList::Register(OnSearchSpinnerTick, m_rootWidget);
	if (fadeIn) {
		view->Hide(0xff, 0, 0, 0.0f);
		view->Show(0xff, new paf::Timer(250.0f), 0, 0.0f);
	} else {
		AnimateViewEntrance(m_rootWidget, kHashViewSearching);
	}
	m_currentViewHash = kHashViewSearching;
}

void CompanionConnectPage::FinishWithStatus(SceUInt16 statusCode)
{
	CompanionDialogResult result;
	sce_paf_memset(&result, 0, sizeof(result));
	result.statusCode = (SceInt16)statusCode;

	switch (statusCode) {
	case 1:
	case 2:
		if (g_dialogManager != 0) {
			CompanionOrbisConnectInfo *info = g_dialogManager->GetTargetInfo();
			sce_paf_memcpy(result.payload, info, 6);
		}
		break;
	case 0x8001:
	case 0x8003:
	case 0x8005:
		sceCompanionUtilStop();
		m_needPollStop = false;
		break;
	case 0x8002:
	case 0x8004:
	default:
		break;
	}

	if (g_dialogManager != 0)
		g_dialogManager->SetResult(&result);
	m_phase = 17;
	AnimateViewExit(m_rootWidget, m_currentViewHash);
	m_rootWidget->Hide(0xff, new paf::Timer(250.0f), 0, 0.0f);
}

void CompanionConnectPage::OnInit(paf::ui::Widget *widget)
{
	CompanionPageBase::OnInit(widget);
	m_furlStack = new FurlStack(false);
	g_sceneManager->RegisterActivePage(m_pageId.GetIDHash(), this);

	m_rootWidget->Hide(0xff, 0, 0, 0.0f);
	m_rootWidget->Show(0xff, new paf::Timer(250.0f), 0, 0.0f);

	sceCompanionUtilSetCallbackHandlerInternal(OnCompanionUtilCallback, 1);
	m_utilEventKind = 0;
	m_utilEventDetail = 0;
	if (sceCompanionUtilSearchToOrbis() != 0) {
		FinishWithStatus(0x8005);
		return;
	}
	ShowSearchingView(false);
	if (g_dialogManager != 0 && g_dialogManager->IsRemotePlayMode())
		m_searchTimer.InitTimer(5000.0f, paf::Timer::FUNC_LINEAR, paf::Timer::REPEAT_NONE, -1, 0);
	m_freezeSearchUpdates = false;
	m_phase = 1;
}

void CompanionConnectPage::CloseCurrentViewImmediate()
{
	if (m_currentViewHash == kHashViewConnecting)
		m_spinner.Stop();
	else if (m_currentViewHash == kHashViewSearching)
		paf::common::MainThreadCallList::Unregister(OnSearchSpinnerTick, m_rootWidget);

	paf::ui::Widget *view = m_rootWidget->FindChild(paf::IDParam(m_currentViewHash), 0);
	if (view != 0)
		view->DestroyWidget();
	m_currentViewHash = 0;
}

void CompanionConnectPage::OnViewFadeOutComplete(paf::Timer *timer, paf::ui::AnimListener *listener,
	void *widget, void *userData, void *extra)
{
	(void)timer;
	(void)listener;
	(void)userData;
	(void)extra;
	paf::ui::Widget *finishedWidget = static_cast<paf::ui::Widget *>(widget);
	CompanionConnectPage *self = static_cast<CompanionConnectPage *>(finishedWidget->m_user_data[1]);
	paf::ui::Widget *targetView = static_cast<paf::ui::Widget *>(finishedWidget->m_user_data[0]);
	if (!self->m_waitingTwoStageFade) {
		targetView->DestroyWidget();
		return;
	}
	self->m_waitingTwoStageFade = false;
	self->m_currentViewHash = 0;
	targetView->m_user_data[0] = targetView;
	targetView->m_user_data[1] = self;
	targetView->Hide(0xff, new paf::Timer(250.0f), OnViewFadeOutComplete, 0.0f);
}

void CompanionConnectPage::TransitionOutCurrentView(bool twoStage)
{
	if (m_currentViewHash == kHashViewConnecting)
		m_spinner.Stop();
	else if (m_currentViewHash == kHashViewSearching)
		paf::common::MainThreadCallList::Unregister(OnSearchSpinnerTick, m_rootWidget);

	if (twoStage) {
		paf::ui::Widget *view = m_rootWidget->FindChild(paf::IDParam(m_currentViewHash), 0);
		SceUInt32 bodyHash = m_currentViewHash;
		if (m_currentViewHash == kHashViewSearching)
			bodyHash = kHashViewSearchingBody;
		else if (m_currentViewHash == kHashViewDeviceList)
			bodyHash = kHashViewDeviceListBody;
		else if (m_currentViewHash == kHashViewConnecting)
			bodyHash = kHashViewConnectingBody;

		paf::ui::Widget *body = m_rootWidget->FindChild(paf::IDParam(bodyHash), 0);
		body->m_user_data[0] = view;
		body->m_user_data[1] = this;
		body->Hide(0xff, new paf::Timer(250.0f), OnViewFadeOutComplete, 0.0f);
		m_waitingTwoStageFade = true;
	} else {
		paf::ui::Widget *view = m_rootWidget->FindChild(paf::IDParam(m_currentViewHash), 0);
		view->m_user_data[0] = view;
		view->m_user_data[1] = this;
		view->Hide(0xff, new paf::Timer(250.0f), OnViewFadeOutComplete, 0.0f);
		m_currentViewHash = 0;
	}
}

void CompanionConnectPage::HideWaitingOverlay(float fadeMs)
{
	paf::ui::Widget *container = m_rootWidget->FindChild(paf::IDParam(kHashViewContainer), 0);
	if (container == 0)
		return;
	paf::ui::Widget *overlay = container->FindChild(paf::IDParam(kHashWaitingOverlay), 0);
	if (overlay == 0)
		return;
	if (fadeMs > 0.0f)
		overlay->Hide(0xff, new paf::Timer(fadeMs), 0, 0.0f);
	else
		overlay->Hide(0xff, 0, 0, 0.0f);
}

bool CompanionConnectPage::CheckSelectedDeviceReady()
{
	const char *targetMac = g_dialogManager->GetTargetInfo()->macHex;
	if (m_deviceListDirty) {
		m_deviceListDirty = false;
		m_activeDevices = m_incomingDevices;
	}
	for (SceUInt32 idx = 0; idx < m_activeDevices.count; ++idx) {
		if (sce_paf_strncmp(targetMac, m_activeDevices.devices[idx].macHex, 13) == 0) {
			if (m_activeDevices.devices[idx].powerState != 1)
				return false;
			HideWaitingOverlay(0.0f);
			return true;
		}
	}
	return false;
}

void CompanionConnectPage::ShowConnectingView(bool slideLabel)
{
	paf::ui::Widget *container = m_rootWidget->FindChild(paf::IDParam(kHashViewContainer), 0);
	paf::Plugin::TemplateOpenParam openParam;
	m_plugin->TemplateOpen(container, paf::IDParam(kHashTplConnecting), openParam);
	paf::ui::Widget *view = container->FindChild(paf::IDParam(kHashViewConnecting), 0);
	paf::ui::Button *cancelBtn = FindTypedChild<paf::ui::Button>(view, kHashBtnCancel);
	cancelBtn->AddEventListener(0x10000008, new paf::ui::EventCBListener(OnButtonClicked, this), false);

	CheckSelectedDeviceReady();
	m_spinner.Start(m_rootWidget);

	view->Hide(0xff, 0, 0, 0.0f);
	view->Show(0xff, new paf::Timer(250.0f), 0, 0.0f);
	if (slideLabel) {
		paf::ui::Widget *label = view->FindChild(paf::IDParam(kHashConnectingLabel), 0);
		paf::math::v4 origPos = label->GetPos(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		paf::math::v4 startPos = origPos;
		startPos.set_y(origPos.extract_y() + 20.0f);
		label->SetPos(startPos, 0, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, 0, 0);
		label->SetPos(origPos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, 0, 0);
	}
	m_currentViewHash = kHashViewConnecting;
}

void CompanionConnectPage::OpenPasscodePage(bool retry)
{
	if (m_errorDialogHandle >= 0) {
		SceCommonGuiDialog_BC311DC0(m_errorDialogHandle);
		m_errorDialogHandle = -1;
	}
	g_pageManager->GetPasscodePage()->SetRetryMode(retry);
	paf::Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 99;
	g_sceneManager->OpenPage(m_plugin, paf::IDParam(kPageHashPasscode), openParam);
	m_phase = 11;
}

void CompanionConnectPage::OpenDevRegPage()
{
	paf::Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 99;
	g_sceneManager->OpenPage(m_plugin, paf::IDParam(kPageHashRegistPin), openParam);
	m_phase = 8;
}

SceInt32 CompanionConnectPage::ShowCommonErrorDialog(SceInt32 errorCode, SceUInt16 closeStatus)
{
	CommonGuiMessageDialogParam param;
	param.type = errorCode;

	switch (errorCode) {
	case (SceInt32)0x80FFFFFF - 0x00FFFF88: /* -2130706601 = 0x80FFFF57 */
		if (closeStatus == 0x8006)
			param.messageId = 0x43A8925CU;
		else if (closeStatus == 0x8007)
			param.messageId = 0x6E33F260U;
		else
			param.messageId = 0x8A5D4D03U;
		param.defaultButton = 0;
		break;
	case (SceInt32)0x80FFFF58: /* -2130706600 */
		param.messageId = 0x6578306FU;
		param.defaultButton = 0;
		break;
	case (SceInt32)0x80FFFF59: /* -2130706599 */
		param.messageId = 0xE9743D94U;
		param.defaultButton = 0;
		break;
	case (SceInt32)0x80FFFF60: /* -2130706592 */
		param.messageId = 0x7315E498U;
		param.defaultButton = 0;
		break;
	case (SceInt32)0x80FFFF61: /* -2130706591 */
	case (SceInt32)0x80FFFF62: /* -2130706590 */
	case (SceInt32)0x80FFFF63: /* -2130706589 */
	case (SceInt32)0x80FFFF65: /* -2130706587 */
		param.messageId = 0x8A5D4D03U;
		param.defaultButton = 0;
		break;
	default:
		param.messageId = 0;
		param.defaultButton = 1;
		break;
	}

	param.option.flags = 0x13;
	param.cancelButton = 2;
	param.buttonCount = 0;

	if (m_errorDialogHandle != -1)
		return -1;

	param.resourcePlugin = m_plugin;
	sce_paf_memset(param.dimmerColor, 0, sizeof(param.dimmerColor));
	param.openHandler = new ConnectErrorOpenHandler();
	param.handler = new ConnectErrorCloseHandler(this, closeStatus);
	m_errorDialogHandle = SceCommonGuiDialog_20B141F1(&param);
	return m_errorDialogHandle;
}

void CompanionConnectPage::RefreshDeviceList()
{
	paf::ui::ListView *listView = FindTypedChild<paf::ui::ListView>(m_rootWidget, kHashDeviceListView);
	if (listView == 0)
		return;
	listView->BlockSync();
	SceInt32 cellNum = listView->GetCellNum(0);
	if (cellNum > 0)
		listView->DeleteCell(0, 0, (SceUInt32)cellNum);
	if (m_activeDevices.count != 0)
		listView->InsertCell(0, 0, m_activeDevices.count);
	listView->UnblockSync();
}

void CompanionConnectPage::InitDeviceListView(paf::ui::Widget *listRoot)
{
	paf::ui::ListView *listView = FindTypedChild<paf::ui::ListView>(listRoot, kHashDeviceListView);
	if (listView == 0)
		return;
	listView->Clear();
	listView->BlockSync();
	listView->SetScrollType(paf::ui::ListView::SCROLL_TYPE_VERTICAL);
	paf::math::v2 margin(0.0f, 32.0f);
	listView->SetGenerateMargin(margin);
	listView->SetItemFactory(new DeviceListItemFactory());
	listView->InsertSegment(0, 1);
	paf::math::v4 cellSize(0.0f, 90.0f, 0.0f, 0.0f);
	listView->SetCellSizeDefault(0, cellSize);
	listView->InsertCell(0, 0, m_activeDevices.count);
	listView->UnblockSync();
}

void CompanionConnectPage::OnHeaderTextBoundsChanged(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	paf::ui::Text *shortText = static_cast<paf::ui::Text *>(handler);
	paf::ui::Widget *longText = static_cast<paf::ui::Widget *>(userData);
	paf::math::v2 bounds(0.0f, 0.0f);
	shortText->GetBounds(bounds);
	paf::math::v4 size = *shortText->GetSize(0);
	paf::ui::Widget *shown = (size.extract_x() <= bounds.extract_x()) ? longText : shortText;
	shown->Show(0xff, new paf::Timer(250.0f), 0, 0.0f);
}

void CompanionConnectPage::ShowDeviceListView()
{
	paf::ui::Widget *container = m_rootWidget->FindChild(paf::IDParam(kHashViewContainer), 0);
	paf::Plugin::TemplateOpenParam openParam;
	m_plugin->TemplateOpen(container, paf::IDParam(kHashTplDeviceList), openParam);
	paf::ui::Widget *view = container->FindChild(paf::IDParam(kHashViewDeviceList), 0);

	InitDeviceListView(view);

	paf::ui::Text *longTitle = FindTypedChild<paf::ui::Text>(view, kHashDeviceListTitleLong);
	longTitle->Hide(0xff, 0, 0, 0.0f);

	paf::ui::Text *shortTitle = FindTypedChild<paf::ui::Text>(view, kHashDeviceListTitleShort);
	shortTitle->AddEventListener(0x00100004,
		new paf::ui::EventCBListener(OnHeaderTextBoundsChanged, longTitle), true);
	shortTitle->Hide(0xff, 0, 0, 0.0f);

	paf::ui::Button *retryBtn = FindTypedChild<paf::ui::Button>(view, kHashBtnRetry);
	retryBtn->Hide(0xff, 0, 0, 0.0f);
	retryBtn->Show(0xff, new paf::Timer(250.0f), 0, 0.0f);
	retryBtn->AddEventListener(0x10000008, new paf::ui::EventCBListener(OnButtonClicked, this), false);

	paf::ui::Button *cancelBtn = FindTypedChild<paf::ui::Button>(view, kHashBtnCancel);
	cancelBtn->AddEventListener(0x10000008, new paf::ui::EventCBListener(OnButtonClicked, this), false);

	paf::ui::Widget *btnPanel = view->FindChild(paf::IDParam(kHashDeviceListBtnPanel), 0);
	btnPanel->Hide(0xff, 0, 0, 0.0f);
	btnPanel->Show(0xff, new paf::Timer(250.0f), 0, 0.0f);

	m_phase = 2;
	m_currentViewHash = kHashViewDeviceList;
}

void CompanionConnectPage::SelectDevice(SceUInt32 index)
{
	if (index >= m_activeDevices.count)
		return;

	if (g_dialogManager != 0 && g_dialogManager->IsRemotePlayMode() &&
		m_currentViewHash == kHashViewDeviceList && m_rootWidget != 0) {
		paf::ui::Widget *furlRoot = m_rootWidget->FindChild(paf::IDParam(kHashDeviceListFurlRoot), 0);
		if (furlRoot != 0) {
			m_furlStack->Clear();
			m_furlStack->Push(furlRoot);
			m_furlStack->Push(new paf::ui::Group(furlRoot, 0));
		}
	}

	TransitionOutCurrentView(true);
	CompanionOrbisConnectInfo *info = g_dialogManager->GetTargetInfo();
	sce_paf_memset(info, 0, sizeof(*info));
	info->ipAddr = m_activeDevices.devices[index].ipAddr;
	info->port = m_activeDevices.devices[index].port;
	sce_paf_memcpy(info->macHex, m_activeDevices.devices[index].macHex, 13);
	m_waitingOverlayDirty = false;

	if (HasRegisteredOrbisKey(info->macHex)) {
		if (g_dialogManager->ConnectToOrbis(info) != 0)
			FinishWithStatus(0x8005);
		else
			m_phase = 3;
	} else {
		m_phase = 7;
	}
}

void CompanionConnectPage::ShowNotFoundView()
{
	paf::ui::Widget *container = m_rootWidget->FindChild(paf::IDParam(kHashViewContainer), 0);
	paf::Plugin::TemplateOpenParam openParam;
	m_plugin->TemplateOpen(container, paf::IDParam(kHashTplNotFound), openParam);
	paf::ui::Widget *view = container->FindChild(paf::IDParam(kHashViewNotFound), 0);

	paf::ui::Button *retryBtn = FindTypedChild<paf::ui::Button>(view, kHashBtnRetry);
	retryBtn->AddEventListener(0x10000008, new paf::ui::EventCBListener(OnButtonClicked, this), false);

	paf::ui::Button *cancelBtn = FindTypedChild<paf::ui::Button>(view, kHashBtnCancel);
	cancelBtn->AddEventListener(0x10000008, new paf::ui::EventCBListener(OnButtonClicked, this), false);

	view->Hide(0xff, 0, 0, 0.0f);
	view->Show(0xff, new paf::Timer(250.0f), 0, 0.0f);

	m_phase = 16;
	m_currentViewHash = kHashViewNotFound;
}

void CompanionConnectPage::OnButtonClicked(SceInt32 eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	paf::ui::Widget *btn = static_cast<paf::ui::Widget *>(handler);
	CompanionConnectPage *self = static_cast<CompanionConnectPage *>(userData);
	SceUInt32 hash = btn->m_name.GetIDHash();

	if (hash == kHashListItemButton) {
		paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(btn);
		SceInt32 cellIdx = item->GetCellIndex();
		self->SelectDevice((SceUInt32)cellIdx);
	} else if (hash == kHashBtnCancel) {
		self->FinishWithStatus(0x8001);
	} else if (hash == kHashBtnRetry) {
		self->TransitionOutCurrentView(false);
		self->ShowSearchingView(true);
		if (g_dialogManager != 0 && g_dialogManager->IsRemotePlayMode())
			self->m_searchTimer.InitTimer(5000.0f, paf::Timer::FUNC_LINEAR, paf::Timer::REPEAT_NONE, -1, 0);
		self->m_freezeSearchUpdates = false;
		self->m_phase = 1;
	}
}

void CompanionConnectPage::SetupListItem(SceUInt32 index, paf::ui::ListItem *item)
{
	if (index >= m_activeDevices.count)
		return;

	const CompanionDeviceRecord &dev = m_activeDevices.devices[index];
	paf::ui::Text *nameText = FindTypedChild<paf::ui::Text>(item, kHashListItemNameText);
	paf::string utf8Name(dev.hostName);
	paf::wstring wideName;
	paf::common::Utf8ToUtf16(utf8Name, &wideName, 0);
	nameText->SetString(wideName);

	paf::ui::Text *statusText = FindTypedChild<paf::ui::Text>(item, kHashListItemStatusText);
	paf::wstring statusStr;
	if (dev.powerState == 1) {
		const wchar_t *msg = m_plugin->GetString(paf::IDParam(kHashMsgStatusReady));
		statusStr = (msg != 0) ? msg : L"";
	} else if (dev.powerState == 2) {
		const wchar_t *msg = m_plugin->GetString(paf::IDParam(kHashMsgStatusStandby));
		statusStr = (msg != 0) ? msg : L"";
	} else {
		statusStr = L"";
	}
	statusText->SetString(statusStr);

	paf::ui::Button *itemBtn = FindTypedChild<paf::ui::Button>(item, kHashListItemButton);
	itemBtn->AddEventListener(0x10000008, new paf::ui::EventCBListener(OnButtonClicked, this), false);
}

void CompanionConnectPage::OnCompanionUtilEvent(SceUInt16 eventKind, void *eventArg)
{
	switch (eventKind) {
	case 2:
		if (!m_freezeSearchUpdates && eventArg != 0) {
			m_deviceListDirty = true;
			m_incomingDevices = *static_cast<const CompanionDeviceList *>(eventArg);
		}
		break;
	case 3: {
		SceUInt32 status = static_cast<const SceUInt32 *>(eventArg)[1];
		m_waitingOverlayDirty = true;
		if (status == 2)
			m_pendingErrorCode = (SceInt32)0x80FFFF58;
		else if (status == 3)
			m_pendingErrorCode = (SceInt32)0x80FFFF59;
		break;
	}
	case 5: {
		SceInt32 code = *static_cast<const SceInt32 *>(eventArg);
		switch (code) {
		case 0:
		case 0x14:
		case 0x17:
			return;
		case 6:
			m_pendingErrorCode = (SceInt32)0x80FFFF61;
			break;
		case 7:
			m_pendingErrorCode = (SceInt32)0x80FFFF60;
			break;
		case 8:
			m_pendingErrorCode = (SceInt32)0x80FFFF62;
			break;
		case 0x11:
			m_pendingErrorCode = (SceInt32)0x80FFFF63;
			break;
		case 0x15:
			m_phase = 6;
			break;
		case 0x16:
			if (m_phase == 3 || m_phase == 4)
				m_phase = 9;
			break;
		case 0x18:
			if (m_phase == 12)
				m_phase = 13;
			break;
		case 0x1E:
			m_pendingErrorCode = (SceInt32)0x80FFFF65;
			break;
		default:
			m_pendingErrorCode = (SceInt32)0x80FFFFF0;
			break;
		}
		break;
	}
	case 6: {
		SceInt32 mode = *static_cast<const SceInt32 *>(eventArg);
		m_connectViaDirect = false;
		if (mode == 0 || mode == 10 || mode == 16)
			m_connectViaDirect = true;
		break;
	}
	case 7:
		m_utilEventKind = eventKind;
		m_utilEventDetail = 0;
		break;
	case 8:
		m_utilEventKind = eventKind;
		m_utilEventDetail = *static_cast<const SceInt32 *>(eventArg);
		break;
	case 18:
		g_companionUtilReady = true;
		break;
	default:
		break;
	}
}

void CompanionConnectPage::OnCompanionUtilCallback(SceUInt16 eventKind, void *eventArg)
{
	if (g_connectPageInstance != 0)
		g_connectPageInstance->OnCompanionUtilEvent(eventKind, eventArg);
}

void CompanionConnectPage::OnUpdate()
{
	switch (m_phase) {
	case 1: {
		if (g_dialogManager != 0 && g_dialogManager->IsRemotePlayMode()) {
			m_searchTimer.DoTick();
			if (!m_searchTimer.IsFinished())
				return;
		} else if (!m_deviceListDirty) {
			return;
		}

		SceInt32 netState = 0;
		SceInt32 ret = sceNetCtlInetGetState(&netState);
		if (ret != 0) {
			ShowCommonErrorDialog(ret, 0x8006);
			m_phase = 15;
			return;
		}
		if (netState != 3) {
			ShowCommonErrorDialog((SceInt32)0x80FFFF57, 0x8006);
			m_phase = 15;
			return;
		}

		CompanionNetCtlInfo netInfo;
		ret = sceNetCtlInetGetInfo(2, &netInfo);
		if (ret != 0) {
			ShowCommonErrorDialog(ret, 0x8006);
			m_phase = 15;
			return;
		}
		if (netInfo.device == 2) {
			ShowCommonErrorDialog((SceInt32)0x80FFFF57, 0x8006);
			m_phase = 15;
			return;
		}

		if (m_deviceListDirty) {
			m_deviceListDirty = false;
			m_activeDevices = m_incomingDevices;
		}
		if (m_activeDevices.count == 0) {
			TransitionOutCurrentView(false);
			ShowNotFoundView();
		} else if (m_activeDevices.count == 1) {
			SelectDevice(0);
		} else {
			TransitionOutCurrentView(false);
			ShowDeviceListView();
		}
		break;
	}
	case 2:
		if (g_dialogManager != 0 && !g_dialogManager->IsRemotePlayMode() && m_deviceListDirty) {
			m_deviceListDirty = false;
			m_activeDevices = m_incomingDevices;
			RefreshDeviceList();
		}
		break;
	case 3:
		if (m_currentViewHash == 0) {
			ShowConnectingView(false);
			m_phase = 4;
		}
		break;
	case 4:
	case 12:
		if (m_pendingErrorCode != 0) {
			ShowCommonErrorDialog(m_pendingErrorCode, 0x8003);
			m_phase = 15;
			return;
		}
		if (m_waitingOverlayDirty) {
			m_waitingOverlayDirty = false;
			HideWaitingOverlay(250.0f);
		}
		if (m_utilEventKind == 7) {
			m_phase = 5;
		} else if (m_utilEventKind == 8) {
			SceUInt16 status = (m_utilEventDetail == 2 || m_utilEventDetail == 3 || m_utilEventDetail == 4)
				? (SceUInt16)0x8007 : (SceUInt16)0x8003;
			ShowCommonErrorDialog((SceInt32)0x80FFFF57, status);
			m_phase = 15;
		}
		break;
	case 5:
		if (g_companionUtilReady)
			FinishWithStatus(m_connectViaDirect ? 1 : 2);
		break;
	case 6:
		TransitionOutCurrentView(true);
		m_phase = 7;
		break;
	case 7:
		if (m_currentViewHash == 0)
			OpenDevRegPage();
		break;
	case 8:
		if (g_pageManager->GetRegistPinPage()->IsFinished() &&
			g_pageManager->GetRegistExecPage()->IsFinished()) {
			if (g_pageManager->GetRegistPinPage()->IsCanceled() ||
				g_pageManager->GetRegistExecPage()->IsCanceled()) {
				FinishWithStatus(0x8001);
			} else {
				if (g_dialogManager->ConnectToOrbis(g_dialogManager->GetTargetInfo()) != 0)
					g_pageManager->GetConnectPage()->FinishWithStatus(0x8005);
				ShowConnectingView(true);
				m_phase = 12;
			}
		}
		break;
	case 9:
		TransitionOutCurrentView(true);
		m_phase = 10;
		break;
	case 10:
		if (m_currentViewHash == 0)
			OpenPasscodePage(false);
		break;
	case 11:
		if (g_pageManager->GetPasscodePage()->IsFinished()) {
			SceInt32 res = g_pageManager->GetPasscodePage()->GetCloseResult();
			if (res == 1) {
				if (g_dialogManager->ConnectToOrbis(g_dialogManager->GetTargetInfo()) != 0) {
					FinishWithStatus(0x8005);
				} else {
					ShowConnectingView(false);
					m_phase = 12;
				}
			} else if (res == 2) {
				FinishWithStatus(0x8001);
			}
		}
		break;
	case 13:
		TransitionOutCurrentView(true);
		m_phase = 14;
		break;
	case 14:
		OpenPasscodePage(true);
		break;
	case 17:
		if (m_rootWidget->m_meta_alpha < 0.02f) {
			if (m_currentViewHash != 0)
				CloseCurrentViewImmediate();
			if (m_needPollStop) {
				m_phase = 18;
			} else {
				sceCompanionUtilSetCallbackHandlerInternal(0, 1);
				delete m_furlStack;
				m_furlStack = 0;
				g_sceneManager->ClosePage(m_plugin, m_pageId);
				g_dialogManager->FinishDialog();
				m_phase = 19;
			}
		}
		break;
	case 18: {
		SceUInt16 utilStatus = 0;
		SceCompanionUtil_7AB433EC(&utilStatus);
		if (utilStatus == 1)
			return;
		sceCompanionUtilSetCallbackHandlerInternal(0, 1);
		delete m_furlStack;
		m_furlStack = 0;
		g_sceneManager->ClosePage(m_plugin, m_pageId);
		g_dialogManager->FinishDialog();
		m_phase = 19;
		break;
	}
	default:
		break;
	}
}

CompanionDialogManager::~CompanionDialogManager()
{
	delete g_pageManager;
	g_pageManager = 0;
	delete g_sceneManager;
	g_sceneManager = 0;
}

SceInt32 CompanionDialogManager::InitUI(paf::Plugin *plugin)
{
	m_state = 1;
	if (g_pageManager == 0)
		g_pageManager = new CompanionPageManager();
	if (g_sceneManager == 0)
		g_sceneManager = new CompanionSceneManager();

	if (SceCommonDialogMain_B9D0E5A8(kDialogSlotCompanion) == 0) {
		CompanionSharedWork *work = static_cast<CompanionSharedWork *>(
			SceCommonDialogMain_DD2CAC30(kDialogSlotCompanion));
		if (work != 0) {
			sce_paf_strncpy(work->lockTag, "InitiazeleUI", sizeof(work->lockTag));
			work->lockTag[sizeof(work->lockTag) - 1] = '\0';
			m_isRemotePlayMode = (work->modeFlag == 1);
			if (sce_paf_strncmp(work->lockTag, "InitiazeleUI", sizeof(work->lockTag)) != 0)
				return kErrCommonDialogUnlock;
			sce_paf_memset(work->lockTag, 0, sizeof(work->lockTag));
			if (SceCommonDialogMain_5739BC42(kDialogSlotCompanion) != 0)
				return kErrCommonDialogUnlock;
		} else {
			SceCommonDialogMain_5739BC42(kDialogSlotCompanion);
		}
	}

	if (g_pageManager != 0)
		g_pageManager->RegisterPagePlugin(0, plugin);
	return 0;
}

SceInt32 CompanionDialogManager::SetResult(const CompanionDialogResult *result)
{
	if (SceCommonDialogMain_B9D0E5A8(kDialogSlotCompanion) != 0)
		return kErrCommonDialogLock;
	CompanionSharedWork *work = static_cast<CompanionSharedWork *>(
		SceCommonDialogMain_DD2CAC30(kDialogSlotCompanion));
	if (work == 0) {
		SceCommonDialogMain_5739BC42(kDialogSlotCompanion);
		return kErrCommonDialogLock;
	}
	sce_paf_strncpy(work->lockTag, "SetResult", sizeof(work->lockTag));
	work->lockTag[sizeof(work->lockTag) - 1] = '\0';
	sce_paf_memcpy(&work->result, result, sizeof(work->result));
	if (sce_paf_strncmp(work->lockTag, "SetResult", sizeof(work->lockTag)) != 0)
		return kErrCommonDialogUnlock;
	sce_paf_memset(work->lockTag, 0, sizeof(work->lockTag));
	if (SceCommonDialogMain_5739BC42(kDialogSlotCompanion) != 0)
		return kErrCommonDialogUnlock;
	return 0;
}

SceInt32 CompanionDialogManager::Start(paf::Plugin *plugin)
{
	CompanionDialogResult result;
	sce_paf_memset(&result, 0, sizeof(result));

	SceUInt32 initParam = 0;
	SceInt32 ret = SceCompanionUtil_7AB433EC(&initParam);
	if (ret >= 0) {
		result.statusCode = (SceInt16)0x80FF;
		if (g_pageManager != 0)
			g_pageManager->CreatePages(plugin);
		paf::Plugin::PageOpenParam openParam;
		if (g_sceneManager != 0)
			g_sceneManager->OpenPage(plugin, paf::IDParam(kPageHashConnect), openParam);
		m_state = 2;
	} else {
		result.statusCode = (SceInt16)0x8004;
		m_state = 3;
	}
	SetResult(&result);
	return ret;
}

SceInt32 CompanionDialogManager::Stop(paf::Plugin *plugin)
{
	m_state = 4;
	if (plugin != 0)
		plugin->PageCloseAll();
	return 0;
}

SceInt32 CompanionDialogManager::ConnectToOrbis(CompanionOrbisConnectInfo *info)
{
	if (SceCommonDialogMain_B9D0E5A8(kDialogSlotCompanion) != 0)
		return kErrCommonDialogLock;
	CompanionSharedWork *work = static_cast<CompanionSharedWork *>(
		SceCommonDialogMain_DD2CAC30(kDialogSlotCompanion));
	if (work == 0) {
		SceCommonDialogMain_5739BC42(kDialogSlotCompanion);
		return kErrCommonDialogLock;
	}
	sce_paf_strncpy(work->lockTag, "connectToOrbis", sizeof(work->lockTag));
	work->lockTag[sizeof(work->lockTag) - 1] = '\0';

	char keyHex[12];
	LookupOrbisRegistKey(keyHex, info->macHex);
	char hexPrefixed[12];
	hexPrefixed[0] = '0';
	hexPrefixed[1] = 'x';
	sce_paf_memcpy(hexPrefixed + 2, keyHex, 10);
	info->registKey = (SceUInt32)sce_paf_atoll(hexPrefixed);

	if (m_isRemotePlayMode)
		SceCompanionUtil_C93BB8F0(info);
	else
		SceCompanionUtil_2B0EF5F8(info, work->connectParam);

	if (sce_paf_strncmp(work->lockTag, "connectToOrbis", sizeof(work->lockTag)) != 0)
		return kErrCommonDialogUnlock;
	sce_paf_memset(work->lockTag, 0, sizeof(work->lockTag));
	if (SceCommonDialogMain_5739BC42(kDialogSlotCompanion) != 0)
		return kErrCommonDialogUnlock;
	return 0;
}

void CompanionDialogManager::Update()
{
	switch (m_state) {
	case 3:
		SceCommonDialogMain_05EFC635(kDialogSlotCompanion);
		m_state = 4;
		if (g_sceneManager != 0)
			g_sceneManager->UpdateAll();
		break;
	case 4:
		break;
	default:
		if (g_sceneManager != 0)
			g_sceneManager->UpdateAll();
		break;
	}
}

extern "C" bool CompanionIsRemotePlayMode()
{
	return (g_dialogManager != 0) ? g_dialogManager->IsRemotePlayMode() : false;
}

extern "C" SceUInt32 CompanionGetTargetIpAddr()
{
	return (g_dialogManager != 0) ? g_dialogManager->GetTargetIpAddr() : 0;
}

static void CompanionMainLoopCallback(void *userData)
{
	(void)userData;
	if (g_dialogManager != 0)
		g_dialogManager->Update();
	if (SceCommonDialogMain_75F10F83(kDialogSlotCompanion) != 0) {
		if (g_dialogManager != 0) {
			CompanionDialogResult result;
			sce_paf_memset(&result, 0, sizeof(result));
			result.statusCode = (SceInt16)0x8002;
			g_dialogManager->SetResult(&result);
		}
		SceCommonDialogMain_05EFC635(kDialogSlotCompanion);
	}
}

struct CompanionPluginInterface {
	void (*OnBoot)();
	void (*OnLoad)(paf::Plugin *plugin);
	void (*OnStart)();
	void (*OnStop)();
	void (*OnUnload)();
};

static paf::Plugin *g_companionPlugin = 0;
static CompanionPluginInterface s_companionPluginIf;

static void CompanionPluginOnBoot()
{
}

static void CompanionPluginOnLoad(paf::Plugin *plugin)
{
	g_companionPlugin = plugin;
	LoadOrbisRegistry();
	if (g_dialogManager == 0)
		g_dialogManager = new CompanionDialogManager();
	if (g_dialogManager != 0)
		g_dialogManager->InitUI(plugin);
}

static void CompanionPluginOnStart()
{
	if (g_dialogManager != 0)
		g_dialogManager->Start(g_companionPlugin);
	paf::common::MainThreadCallList::Register(CompanionMainLoopCallback, g_companionPlugin);
}

static void CompanionPluginOnStop()
{
	paf::common::MainThreadCallList::Unregister(CompanionMainLoopCallback, g_companionPlugin);
	if (g_dialogManager != 0)
		g_dialogManager->Stop(g_companionPlugin);
}

static void CompanionPluginOnUnload()
{
	delete g_dialogManager;
	g_dialogManager = 0;
	g_companionPlugin = 0;
}

extern "C" SceInt32 module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	for (void (**fn)(void) = __start__Zinit_array; fn < __stop__Zinit_array; ++fn) {
		if (*fn != 0)
			(*fn)();
	}
	s_companionPluginIf.OnBoot = CompanionPluginOnBoot;
	s_companionPluginIf.OnLoad = CompanionPluginOnLoad;
	s_companionPluginIf.OnStart = CompanionPluginOnStart;
	s_companionPluginIf.OnStop = CompanionPluginOnStop;
	s_companionPluginIf.OnUnload = CompanionPluginOnUnload;
	if (argp != 0) {
		paf::Module *mod = *(paf::Module *const *)argp;
		if (mod != 0)
			mod->SetInterface(1, &s_companionPluginIf);
	}
	return 0;
}

extern "C" SceInt32 module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	__cxa_finalize(__dso_handle);
	return 0;
}
