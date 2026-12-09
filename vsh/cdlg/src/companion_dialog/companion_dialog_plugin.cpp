/*
 * SceCompanionDialogPlugin (vs0:sys/external/libcdlg_companion.suprx).
 * PS4 Link / Second Screen / Remote Play Companion Common Dialog plugin.
 */
#include <stdint.h>
#include <scetypes.h>
#include <libnetctl.h>
#include <plugin.h>
#include <framework.h>
#include <module/module.h>
#include <std/map>
#include <std/vector>
#include <std/string>
#include <math/math.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <common/char_encoding.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <inputdevice/inputdevice.h>
#include <inputdevice/inputlistener.h>
#include <inputdevice/pad/pad.h>
#include <widget/core/widget.h>
#include <widget/core/event.h>
#include <widget/core/uiinputlistener.h>
#include <widget/w_button.h>
#include <widget/w_group.h>
#include <widget/w_text.h>
#include <widget/w_list_view.h>
#include <widget/w_list_item.h>
#include <common_gui_dialog.h>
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
SceInt32 sceCompanionUtilSearchToOrbis(void);
SceInt32 sceCompanionUtilStop(void);
SceInt32 sceCompanionUtilSetCallbackHandlerInternal(
	void (*cb)(SceUInt16 event, void *data), SceInt32 index);
SceInt32 SceCompanionUtil_7AB433EC(SceUInt16 *outState);
SceInt32 SceCompanionUtil_53445DBF(void *targetInfo);
SceInt32 SceCompanionUtil_2B0EF5F8(void *orbisInfo, void *dialogParam);
SceInt32 SceCompanionUtil_C93BB8F0(void *orbisInfo);
}

static const SceInt32 kDialogSlotCompanion = 24;
static const SceInt32 kRegKeyOrbisList = 9757472;
static const SceInt32 kRegKeyOrbisCount = 5209696;
static const SceInt32 kErrCommonDialogLock = (SceInt32)0x80930063;
static const SceInt32 kErrCommonDialogUnlock = (SceInt32)0x80930064;

static const SceUInt32 kPageHashConnect = 0x0F245D14U;
static const SceUInt32 kPageHashPasscode = 0xDEDA8F16U;
static const SceUInt32 kPageHashRegistPin = 0xE88F81C4U;
static const SceUInt32 kPageHashRegistExec = 0xF6AB0C4BU;

static const SceInt32 kEventButtonDecide = 0x10000008;
static const SceInt32 kEventStateReady = 0x00100004;

static const SceUInt32 kConnectRootPlaneHash = 0x00DC8323U;
static const SceUInt32 kTemplateSearchingHash = 0x6797D23BU;
static const SceUInt32 kViewSearchingHash = 0x35A9325FU;
static const SceUInt32 kTemplateDeviceListHash = 0xFA89CDF8U;
static const SceUInt32 kViewDeviceListHash = 0x1F7A18A6U;
static const SceUInt32 kTemplateConnectingHash = 0x62851327U;
static const SceUInt32 kViewConnectingHash = 0x2605F751U;
static const SceUInt32 kTemplateNoDeviceHash = 0x53937435U;
static const SceUInt32 kViewNoDeviceHash = 0x7755BC79U;

static const SceUInt32 kButtonCancelHash = 0x560074F8U;
static const SceUInt32 kButtonRetryHash = 0x4E079173U;
static const SceUInt32 kButtonDeviceConnectHash = 0xE3ABF0DFU;
static const SceUInt32 kListViewDeviceHash = 0x34BEC858U;
static const SceUInt32 kTemplateDeviceItemHash = 0xB38352F0U;
static const SceUInt32 kListItemDeviceHash = 0x25BC19FCU;

static const SceInt32 kErrCompanionGeneral = (SceInt32)0x80FFFF57;
static const SceInt32 kErrCompanionWakeFailed = (SceInt32)0x80FFFF58;
static const SceInt32 kErrCompanionWakeTimeout = (SceInt32)0x80FFFF59;
static const SceInt32 kErrCompanionBusy = (SceInt32)0x80FFFF60;
static const SceInt32 kErrCompanionReject6 = (SceInt32)0x80FFFF61;
static const SceInt32 kErrCompanionReject8 = (SceInt32)0x80FFFF62;
static const SceInt32 kErrCompanionReject11 = (SceInt32)0x80FFFF63;
static const SceInt32 kErrCompanionReject1E = (SceInt32)0x80FFFF65;
static const SceInt32 kErrCompanionUnknown = (SceInt32)0x80FFFFF0;

struct __attribute__((packed)) OrbisRegistryEntry {
	uint8_t macBytes[6];
	SceUInt32 registKeyBe;
};

struct OrbisRegistryTable {
	SceInt32 version;
	SceInt32 count;
	OrbisRegistryEntry entries[10];
	uint8_t extra[20];
};

struct CompanionDialogResult {
	SceUInt16 statusCode;
	SceUInt16 flags;
	SceUInt32 ipAddr;
	SceUInt16 port;
	uint8_t extra[34];
};

struct CompanionOrbisConnectInfo {
	SceUInt32 ipAddr;
	SceUInt16 port;
	char macHex[13];
	char passcode[4];
	uint8_t flags;
	SceUInt32 registKey;
};

struct CompanionSharedWork {
	uint8_t header[80];
	uint8_t connectParam[44];
	SceUInt16 modeFlag;
	uint8_t middle[34];
	CompanionDialogResult result;
	SceInt32 drawPriority;
	char lockTag[64];
};

struct CompanionDeviceEntry {
	SceUInt32 ipAddr;
	SceUInt16 port;
	SceUInt16 status;
	char hostName[126];
	char macHex[14];
};

struct CompanionDeviceList {
	SceUInt32 count;
	CompanionDeviceEntry entries[256];
};

struct PasscodeKeyEntry {
	SceUInt32 mask;
	SceUInt32 ch;
};

static const PasscodeKeyEntry kPasscodeKeyTable[10] = {
	{ 0x00000004U, '1' },
	{ 0x00000001U, '2' },
	{ 0x00000008U, '3' },
	{ 0x00000002U, '4' },
	{ 0x00000800U, '5' },
	{ 0x00020000U, '6' },
	{ 0x00000400U, '7' },
	{ 0x00010000U, '8' },
	{ 0x00000040U, '9' },
	{ 0x00000080U, '0' }
};

template<typename T>
static inline T *FindChildOfType(paf::ui::Widget *parent, SceUInt32 hash)
{
	if (parent->FindChild(paf::IDParam(hash), 0) != NULL &&
	    parent->FindChild(paf::IDParam(hash), 0)->IsInherit(T::TypeName()))
		return static_cast<T *>(parent->FindChild(paf::IDParam(hash), 0));
	return NULL;
}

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

__attribute__((noinline)) SceInt32 LoadOrbisRegistry()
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
		for (int b = 0; b < 6; ++b) {
			if (g_orbisRegistry.entries[idx].macBytes[b] != macBytes[b]) {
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
		OrbisRegistryEntry tmp = g_orbisRegistry.entries[0];
		g_orbisRegistry.entries[0] = g_orbisRegistry.entries[matchIdx];
		g_orbisRegistry.entries[matchIdx] = tmp;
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

__attribute__((noinline)) SceInt32 GetOrbisRegistryCount()
{
	return (g_orbisRegistryLoaded != 0) ? g_orbisRegistry.count : -1;
}

SceInt32 GetOrbisRegistryEntry(SceInt32 index, char *outMacHex, char *outKeyHex)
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

SceInt32 LookupOrbisRegistKeyCore(char *outKeyHex, const char *macHex)
{
	SceInt32 count = GetOrbisRegistryCount();
	if (count <= 0)
		return -1;

	for (SceInt32 idx = 0; idx < count; ++idx) {
		char entryMac[12];
		char entryKey[8];
		char normalized[12];
		GetOrbisRegistryEntry(idx, entryMac, entryKey);
		sce_paf_memcpy(normalized, macHex, 12);
		for (int c = 0; c < 12; ++c) {
			if (normalized[c] >= 'A' && normalized[c] <= 'F')
				normalized[c] = (char)(normalized[c] + 32);
		}
		if (sce_paf_strncmp(entryMac, normalized, 12) == 0) {
			sce_paf_memset(outKeyHex, 0, 10);
			sce_paf_memcpy(outKeyHex, entryKey, 8);
			return 0;
		}
	}
	return -1;
}

__attribute__((noinline)) SceInt32 IsOrbisRegistered(const char *macHex)
{
	char keyHex[12];
	return (LookupOrbisRegistKeyCore(keyHex, macHex) == 0) ? 1 : 0;
}

__attribute__((noinline)) SceInt32 LookupOrbisRegistKey(char *outKeyHex, const char *macHex)
{
	return LookupOrbisRegistKeyCore(outKeyHex, macHex);
}

class CompanionDialogManager;
class CompanionPageManager;
class CompanionSceneManager;
class CompanionConnectPage;
class CompanionPasscodePage;
class CompanionRegistPinPage;
class CompanionRegistExecPage;

static CompanionDialogManager *g_dialogManager = NULL;
static CompanionPageManager *g_pageManager = NULL;
static CompanionSceneManager *g_sceneManager = NULL;
static CompanionConnectPage *g_connectPage = NULL;
static bool g_companionConnected = false;
extern "C" bool g_companionIsRemotePlayMode = false;

class CompanionPageBase {
public:
	CompanionPageBase(paf::Plugin *plugin, const paf::IDParam &pageId)
		: m_flags(0)
		, m_plugin(plugin)
		, m_pageId(pageId)
		, m_isActive(false)
		, m_rootWidget(NULL)
	{
	}

	virtual void OnCreate() {}
	virtual void OnDestroy() {}
	virtual void SetPlugin(paf::Plugin *plugin) { m_plugin = plugin; }
	virtual void OnInit(paf::ui::Widget *widget);
	virtual void OnEnter() {}
	virtual void OnExit() {}
	virtual void OnFocus() {}
	virtual void OnBlur() {}
	virtual void OnBack() {}
	virtual void OnCancel() {}
	virtual void OnDecide() {}
	virtual void OnUpdate() {}
	virtual ~CompanionPageBase() {}

protected:
	SceInt32 m_flags;
	paf::Plugin *m_plugin;
	paf::IDParam m_pageId;
	bool m_isActive;
	paf::ui::Widget *m_rootWidget;
};

void CompanionPageBase::OnInit(paf::ui::Widget *widget)
{
	m_rootWidget = widget;
}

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

	CompanionPasscodePage *m_page;
	bool m_keyHeld;
	paf::string m_passcode;
};

class CompanionPasscodePage : public CompanionPageBase {
public:
	CompanionPasscodePage(paf::Plugin *plugin, const paf::IDParam &pageId);

	virtual void OnCreate() {}
	virtual void OnDestroy() {}
	virtual void OnInit(paf::ui::Widget *widget);
	virtual void OnEnter() {}
	virtual void OnExit() {}
	virtual void OnFocus() {}
	virtual void OnBlur() {}
	virtual void OnBack() {}
	virtual void OnCancel() {}
	virtual void OnDecide() {}
	virtual void OnUpdate();
	virtual ~CompanionPasscodePage();

	void BeginClose(SceInt32 result);
	void OnPasscodeChanged(const paf::string &code);
	void SetupUI();
	bool IsFinished() const;

	void SetRetry(bool retry) { m_isRetry = retry; }
	SceInt32 GetResult() const { return m_result; }

private:
	static void OnL2Button(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);
	static void OnR2Button(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);
	static void OnCancelButton(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);

	bool m_isRetry;
	SceInt32 m_state;
	paf::Timer m_closeTimer;
	SceInt32 m_result;
	paf::common::SharedPtr<paf::inputdevice::InputListener> m_padListener;
};

class CompanionRegistExecPage : public CompanionPageBase {
public:
	CompanionRegistExecPage(paf::Plugin *plugin, const paf::IDParam &pageId);

	virtual void OnCreate() {}
	virtual void OnDestroy() {}
	virtual void OnInit(paf::ui::Widget *widget);
	virtual void OnEnter() {}
	virtual void OnExit() {}
	virtual void OnFocus() {}
	virtual void OnBlur() {}
	virtual void OnBack() {}
	virtual void OnCancel() {}
	virtual void OnDecide() {}
	virtual void OnUpdate();
	virtual ~CompanionRegistExecPage();

	void BeginClose(bool slideOut, bool success);
	bool IsFinished() const;
	bool WasCancelled() const;

private:
	SceInt32 m_state;
	paf::Timer m_timer;
	SceInt32 m_result;
	CompanionSpinnerAnimator m_spinner;
};

class CompanionRegistPinPage : public CompanionPageBase {
public:
	CompanionRegistPinPage(paf::Plugin *plugin, const paf::IDParam &pageId);

	virtual void OnCreate() {}
	virtual void OnDestroy() {}
	virtual void OnInit(paf::ui::Widget *widget);
	virtual void OnEnter() {}
	virtual void OnExit() {}
	virtual void OnFocus() {}
	virtual void OnBlur() {}
	virtual void OnBack() {}
	virtual void OnCancel() {}
	virtual void OnDecide() {}
	virtual void OnUpdate();
	virtual ~CompanionRegistPinPage();

	void BeginClose(bool slideOut);
	bool IsFinished() const;
	bool WasCancelled() const;

private:
	SceInt32 m_state;
	paf::Timer m_timer;
	SceInt32 m_result;
};

class CompanionConnectPage : public CompanionPageBase {
public:
	CompanionConnectPage(paf::Plugin *plugin, const paf::IDParam &pageId);

	virtual void OnCreate() {}
	virtual void OnDestroy() {}
	virtual void OnInit(paf::ui::Widget *widget);
	virtual void OnEnter() {}
	virtual void OnExit() {}
	virtual void OnFocus() {}
	virtual void OnBlur() {}
	virtual void OnBack() {}
	virtual void OnCancel() {}
	virtual void OnDecide() {}
	virtual void OnUpdate();
	virtual ~CompanionConnectPage();

	void AnimateViewIn(paf::ui::Widget *root, SceUInt32 viewHash);
	void ShowSearchingView(bool fadeIn);
	void AnimateViewOut(paf::ui::Widget *root, SceUInt32 viewHash);
	void FinishWithStatus(SceUInt16 statusCode);
	void DestroyCurrentView();
	void OpenPasscodePage(bool isRetry);
	void FadeOutCurrentView(bool twoStage);
	void HideWaitingLabel(float durationMs);
	bool CheckStandbyDevice();
	void ShowConnectingView(bool fromRegist);
	void OpenRegistPinPage();
	SceInt32 ShowErrorDialog(SceInt32 errorCode, SceUInt16 resultCode);
	void RefreshDeviceListView();
	void InitDeviceListView(paf::ui::Widget *viewWidget);
	void ShowDeviceListView();
	void ConnectToDevice(SceUInt32 index);
	void ShowNoDeviceView();
	void BindListItem(SceUInt32 index, paf::ui::Widget *itemWidget);
	void OnUtilCallback(SceUInt16 event, void *data);

	paf::Plugin *GetPlugin() const { return m_plugin; }

private:
	static void OnButtonEvent(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);
	static void StaticUtilCallback(SceUInt16 event, void *data);
	static void OnHeaderTextLayout(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);
	static void OnViewFadeOutDone(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *widget, void *userData, void *unused);
	static void OnBusyIconTick(void *userData);

	SceInt32 m_state;
	SceUInt32 m_currentViewHash;
	bool m_fadingOut;
	SceInt32 m_errorDialogId;
	bool m_needWaitStop;
	bool m_connectResultType;
	SceInt32 m_pendingError;
	bool m_hasNewDeviceList;
	CompanionDeviceList m_incomingList;
	CompanionDeviceList m_displayList;
	SceUInt16 m_utilEvent;
	SceInt32 m_utilError;
	bool m_listFrozen;
	paf::Timer m_searchTimer;
	bool m_hideWaiting;
	CompanionSpinnerAnimator m_spinner;
	FurlStack *m_furlStack;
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

class ConnectErrorOpenHandler : public CommonGuiMessageDialogOpenHandler {
public:
	ConnectErrorOpenHandler() {}
	virtual ~ConnectErrorOpenHandler() {}
	virtual void operator()(CommonGuiMessageDialogParam *param) { (void)param; }
};

class DeviceListItemFactory : public paf::ui::listview::ItemFactory {
public:
	DeviceListItemFactory() {}
	virtual ~DeviceListItemFactory() {}
	virtual paf::ui::ListItem *Create(CreateParam &param);
	virtual void Start(StartParam &param) { (void)param; }
};

class CompanionPageManager {
public:
	CompanionPageManager();
	~CompanionPageManager();

	SceInt32 CreatePages(paf::Plugin *plugin);
	SceInt32 RegisterPagePlugin(SceInt32 tableId, paf::Plugin *plugin);

	static void OnPageInitDispatch(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);

	SceUInt32 m_flags;
	CompanionConnectPage *m_connectPage;
	CompanionPasscodePage *m_passcodePage;
	CompanionRegistPinPage *m_registPinPage;
	CompanionRegistExecPage *m_registExecPage;
	paf::map<SceUInt32, paf::Plugin *> m_pagePlugins;
};

class CompanionSceneManager {
public:
	CompanionSceneManager();
	~CompanionSceneManager();

	SceInt32 OpenPage(paf::Plugin *plugin, const paf::IDParam &pageId,
		const paf::Plugin::PageOpenParam &param);
	SceInt32 QueueRemove(SceUInt32 hash);
	SceInt32 ClosePage(paf::Plugin *plugin, const paf::IDParam &pageId);
	SceInt32 RegisterActivePage(SceUInt32 hash, CompanionPageBase *page);
	void UpdateAll();

private:
	SceUInt32 m_flags;
	paf::map<SceUInt32, CompanionPageBase *> m_activePages;
	paf::vector<SceUInt32> m_pendingRemove;
};

class CompanionDialogManager {
public:
	CompanionDialogManager();
	virtual ~CompanionDialogManager();

	SceInt32 NotifyFinish();
	void Update();
	SceInt32 InitUI(paf::Plugin *plugin);
	SceInt32 SetResult(const CompanionDialogResult *result);
	SceInt32 Start(paf::Plugin *plugin);
	SceInt32 Stop(paf::Plugin *plugin);
	SceInt32 ConnectToOrbis(CompanionOrbisConnectInfo *info);

	bool IsRemotePlayMode() const { return m_isRemotePlayMode; }
	CompanionOrbisConnectInfo &TargetInfo() { return m_targetInfo; }
	const CompanionOrbisConnectInfo &TargetInfo() const { return m_targetInfo; }

private:
	SceInt32 m_state;
	bool m_isRemotePlayMode;
	CompanionOrbisConnectInfo m_targetInfo;
};

struct PluginInitTableEntry {
	SceInt32 tableId;
	const paf::InitEventFunctionEntry *entries;
};

static paf::InitEventFunctionEntry s_pageInitTable[5] = {
	{ paf::IDParam(kPageHashConnect), CompanionPageManager::OnPageInitDispatch },
	{ paf::IDParam(kPageHashPasscode), CompanionPageManager::OnPageInitDispatch },
	{ paf::IDParam(kPageHashRegistPin), CompanionPageManager::OnPageInitDispatch },
	{ paf::IDParam(kPageHashRegistExec), CompanionPageManager::OnPageInitDispatch },
	{ paf::IDParam((SceUInt32)0), NULL }
};

static const PluginInitTableEntry s_pluginInitTables[1] = {
	{ 0, s_pageInitTable }
};

/* --- CompanionDialogManager --- */

__attribute__((noinline)) CompanionDialogManager::CompanionDialogManager()
	: m_state(0)
	, m_isRemotePlayMode(false)
{
	sce_paf_memset(&m_targetInfo, 0, sizeof(m_targetInfo));
}

CompanionDialogManager::~CompanionDialogManager()
{
	delete g_pageManager;
	g_pageManager = NULL;
	delete g_sceneManager;
	g_sceneManager = NULL;
}

__attribute__((noinline)) SceInt32 CompanionDialogManager::NotifyFinish()
{
	SceCommonDialogMain_05EFC635(kDialogSlotCompanion);
	return 0;
}

__attribute__((noinline)) void CompanionDialogManager::Update()
{
	switch (m_state) {
	case 0:
	case 1:
	case 2:
		g_sceneManager->UpdateAll();
		break;
	case 3:
		SceCommonDialogMain_05EFC635(kDialogSlotCompanion);
		m_state = 4;
		g_sceneManager->UpdateAll();
		break;
	case 4:
		break;
	default:
		g_sceneManager->UpdateAll();
		break;
	}
}

SceInt32 CompanionDialogManager::InitUI(paf::Plugin *plugin)
{
	m_state = 1;
	if (g_pageManager == NULL)
		g_pageManager = new CompanionPageManager();
	if (g_sceneManager == NULL)
		g_sceneManager = new CompanionSceneManager();

	if (SceCommonDialogMain_B9D0E5A8(kDialogSlotCompanion) == 0) {
		CompanionSharedWork *work = static_cast<CompanionSharedWork *>(
			SceCommonDialogMain_DD2CAC30(kDialogSlotCompanion));
		if (work != NULL) {
			sce_paf_strncpy(work->lockTag, "InitiazeleUI", sizeof(work->lockTag));
			work->lockTag[sizeof(work->lockTag) - 1] = '\0';
			m_isRemotePlayMode = (work->modeFlag == 1);
			g_companionIsRemotePlayMode = m_isRemotePlayMode;
			if (sce_paf_strncmp(work->lockTag, "InitiazeleUI", sizeof(work->lockTag)) != 0)
				return kErrCommonDialogUnlock;
			sce_paf_memset(work->lockTag, 0, sizeof(work->lockTag));
			if (SceCommonDialogMain_5739BC42(kDialogSlotCompanion) != 0)
				return kErrCommonDialogUnlock;
		} else {
			SceCommonDialogMain_5739BC42(kDialogSlotCompanion);
		}
	}

	g_pageManager->RegisterPagePlugin(0, plugin);
	return 0;
}

__attribute__((noinline)) SceInt32 CompanionDialogManager::SetResult(const CompanionDialogResult *result)
{
	if (SceCommonDialogMain_B9D0E5A8(kDialogSlotCompanion) != 0)
		return kErrCommonDialogLock;
	CompanionSharedWork *work = static_cast<CompanionSharedWork *>(
		SceCommonDialogMain_DD2CAC30(kDialogSlotCompanion));
	if (work == NULL) {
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

	SceUInt16 initState = 0;
	SceInt32 ret = SceCompanionUtil_7AB433EC(&initState);
	if (ret >= 0) {
		result.statusCode = 0x80FFU;
		g_pageManager->CreatePages(plugin);
		paf::Plugin::PageOpenParam openParam;
		openParam.overwrite_draw_priority = 100;
		g_sceneManager->OpenPage(plugin, paf::IDParam(kPageHashConnect), openParam);
		m_state = 2;
	} else {
		result.statusCode = 0x8004U;
		m_state = 3;
	}
	SetResult(&result);
	return ret;
}

__attribute__((noinline)) SceInt32 CompanionDialogManager::Stop(paf::Plugin *plugin)
{
	m_state = 4;
	plugin->PageCloseAll();
	return 0;
}

SceInt32 CompanionDialogManager::ConnectToOrbis(CompanionOrbisConnectInfo *info)
{
	if (SceCommonDialogMain_B9D0E5A8(kDialogSlotCompanion) != 0)
		return kErrCommonDialogLock;
	CompanionSharedWork *work = static_cast<CompanionSharedWork *>(
		SceCommonDialogMain_DD2CAC30(kDialogSlotCompanion));
	if (work == NULL) {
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

extern "C" SceUInt32 CompanionGetTargetIpAddr()
{
	CompanionOrbisConnectInfo info = g_dialogManager->TargetInfo();
	SceCompanionUtil_53445DBF(&info);
	return info.ipAddr;
}

/* --- CompanionPageManager --- */

__attribute__((noinline)) CompanionPageManager::CompanionPageManager()
	: m_flags(0)
	, m_connectPage(NULL)
	, m_passcodePage(NULL)
	, m_registPinPage(NULL)
	, m_registExecPage(NULL)
{
}

CompanionPageManager::~CompanionPageManager()
{
	if (m_connectPage != NULL) {
		delete m_connectPage;
		m_connectPage = NULL;
	}
	if (m_passcodePage != NULL) {
		delete m_passcodePage;
		m_passcodePage = NULL;
	}
	if (m_registPinPage != NULL) {
		delete m_registPinPage;
		m_registPinPage = NULL;
	}
	if (m_registExecPage != NULL) {
		delete m_registExecPage;
		m_registExecPage = NULL;
	}
}

SceInt32 CompanionPageManager::CreatePages(paf::Plugin *plugin)
{
	if (m_connectPage == NULL)
		m_connectPage = new CompanionConnectPage(plugin, paf::IDParam(kPageHashConnect));
	if (m_passcodePage == NULL)
		m_passcodePage = new CompanionPasscodePage(plugin, paf::IDParam(kPageHashPasscode));
	if (m_registPinPage == NULL)
		m_registPinPage = new CompanionRegistPinPage(plugin, paf::IDParam(kPageHashRegistPin));
	if (m_registExecPage == NULL)
		m_registExecPage = new CompanionRegistExecPage(plugin, paf::IDParam(kPageHashRegistExec));
	return 0;
}

void CompanionPageManager::OnPageInitDispatch(SceInt32 type, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	(void)userData;
	if (g_pageManager == NULL)
		return;
	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(handler);
	SceUInt32 hash = widget->m_name.GetIDHash();
	if (hash == kPageHashRegistExec)
		g_pageManager->m_registExecPage->OnInit(widget);
	else if (hash == kPageHashRegistPin)
		g_pageManager->m_registPinPage->OnInit(widget);
	else if (hash == kPageHashPasscode)
		g_pageManager->m_passcodePage->OnInit(widget);
	else if (hash == kPageHashConnect)
		g_pageManager->m_connectPage->OnInit(widget);
}

SceInt32 CompanionPageManager::RegisterPagePlugin(SceInt32 tableId, paf::Plugin *plugin)
{
	const paf::InitEventFunctionEntry *entries = NULL;
	for (SceSize idx = 0; idx < 1; ++idx) {
		if (s_pluginInitTables[idx].tableId == tableId) {
			entries = s_pluginInitTables[idx].entries;
			break;
		}
	}
	if (entries == NULL)
		return 0;

	plugin->SetInitEventHandler(entries);
	for (SceSize idx = 0; idx < 256; ++idx) {
		SceUInt32 hash = entries[idx].id.GetIDHash();
		if (hash == 0)
			break;
		if (m_pagePlugins.find(hash) != m_pagePlugins.end())
			return -1;
		m_pagePlugins.insert(paf::pair<SceUInt32, paf::Plugin *>(hash, plugin));
	}
	return 0;
}

/* --- CompanionSceneManager --- */

__attribute__((noinline)) CompanionSceneManager::CompanionSceneManager()
	: m_flags(0)
{
}

__attribute__((noinline)) CompanionSceneManager::~CompanionSceneManager()
{
}

__attribute__((noinline)) SceInt32 CompanionSceneManager::OpenPage(paf::Plugin *plugin, const paf::IDParam &pageId,
	const paf::Plugin::PageOpenParam &param)
{
	plugin->PageOpen(pageId, param);
	return 0;
}

SceInt32 CompanionSceneManager::QueueRemove(SceUInt32 hash)
{
	if (m_activePages.find(hash) == m_activePages.end())
		return -1;
	m_pendingRemove.push_back(hash);
	return 0;
}

__attribute__((noinline)) SceInt32 CompanionSceneManager::ClosePage(paf::Plugin *plugin, const paf::IDParam &pageId)
{
	QueueRemove(pageId.GetIDHash());
	paf::Plugin::PageCloseParam param;
	plugin->PageClose(pageId, param);
	return 0;
}

SceInt32 CompanionSceneManager::RegisterActivePage(SceUInt32 hash, CompanionPageBase *page)
{
	if (m_activePages.find(hash) != m_activePages.end())
		return -1;
	m_activePages.insert(paf::pair<SceUInt32, CompanionPageBase *>(hash, page));
	return 0;
}

void CompanionSceneManager::UpdateAll()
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

/* --- PasscodePadListener & CompanionPasscodePage --- */

void PasscodePadListener::OnUpdate(const paf::inputdevice::Data *data)
{
	if (data == NULL || data->m_pad_data == NULL || m_passcode.size() == 4)
		return;

	SceUInt32 buttons = data->m_pad_data->buttons & 0x30CCFU;
	if (buttons != 0) {
		if (!m_keyHeld) {
			m_keyHeld = true;
			paf::Framework::Instance()->PlayCommonSE(1, 0.0f, false);
			PasscodeKeyEntry keyTable[10];
			sce_paf_memcpy(keyTable, kPasscodeKeyTable, sizeof(keyTable));
			for (SceUInt32 i = 0; i < 10; ++i) {
				if ((keyTable[i].mask & buttons) != 0) {
					m_passcode.append(1, (char)keyTable[i].ch);
					break;
				}
			}
			m_page->OnPasscodeChanged(m_passcode);
		}
	} else {
		m_keyHeld = false;
	}
}

CompanionPasscodePage::CompanionPasscodePage(paf::Plugin *plugin, const paf::IDParam &pageId)
	: CompanionPageBase(plugin, pageId)
	, m_isRetry(false)
	, m_state(0)
	, m_closeTimer(0.0f)
	, m_result(0)
{
}

CompanionPasscodePage::~CompanionPasscodePage()
{
}

void CompanionPasscodePage::BeginClose(SceInt32 result)
{
	if (m_state != 1)
		return;
	m_result = result;
	paf::ui::Widget *panel = m_rootWidget->FindChild(paf::IDParam(0x0ECCF792U), 0);
	panel->Hide(0xFF, new paf::Timer(250.0f), NULL, 0.0f);
	m_closeTimer.InitTimer(250.0f, 0, 0, -1, NULL);
	m_state = 2;
}

void CompanionPasscodePage::OnPasscodeChanged(const paf::string &code)
{
	if (m_state != 1)
		return;

	SceUInt32 len = (SceUInt32)code.size();
	for (SceUInt32 i = 0; i < len; ++i) {
		paf::ui::Widget *box = m_rootWidget->FindChild(paf::IDParam(0x6B835E44U), 0);
		paf::ui::Widget *mark = box->GetChild((SceInt32)i)->GetChild(0);
		mark->Show(0xFF, NULL, NULL, 0.0f);
	}
	for (SceUInt32 i = len; i < 4; ++i) {
		paf::ui::Widget *box = m_rootWidget->FindChild(paf::IDParam(0x6B835E44U), 0);
		paf::ui::Widget *mark = box->GetChild((SceInt32)i)->GetChild(0);
		mark->Hide(0xFF, NULL, NULL, 0.0f);
	}
	if (code.size() == 4) {
		CompanionOrbisConnectInfo &target = g_dialogManager->TargetInfo();
		for (SceInt32 i = 0; i < 4; ++i)
			target.passcode[i] = code[(SceSize)i];
		BeginClose(1);
	}
}

void CompanionPasscodePage::SetupUI()
{
	for (SceInt32 i = 0; i < 4; ++i) {
		paf::ui::Widget *box = m_rootWidget->FindChild(paf::IDParam(0x6B835E44U), 0);
		paf::ui::Widget *mark = box->GetChild(i)->GetChild(0);
		mark->Hide(0xFF, NULL, NULL, 0.0f);
	}

	if (m_isRetry) {
		m_rootWidget->FindChild(paf::IDParam(0xDBC653F0U), 0)->Hide(0xFF, NULL, NULL, 0.0f);
		m_rootWidget->FindChild(paf::IDParam(0xD7CBB429U), 0)->Show(0xFF, NULL, NULL, 0.0f);
	} else {
		m_rootWidget->FindChild(paf::IDParam(0xDBC653F0U), 0)->Show(0xFF, NULL, NULL, 0.0f);
		m_rootWidget->FindChild(paf::IDParam(0xD7CBB429U), 0)->Hide(0xFF, NULL, NULL, 0.0f);
	}

	if (m_rootWidget != NULL) {
		paf::ui::Widget *btnL2 = m_rootWidget->FindChild(paf::IDParam(0x26A2F20AU), 0);
		if (btnL2 != NULL) {
			btnL2->AddEventListener(kEventButtonDecide,
				new paf::ui::EventCBListener(OnL2Button, this), true);
			btnL2->EnableFocusEvent(false);
		}
		paf::ui::Widget *btnR2 = m_rootWidget->FindChild(paf::IDParam(0xBE1E7F21U), 0);
		if (btnR2 != NULL) {
			btnR2->AddEventListener(kEventButtonDecide,
				new paf::ui::EventCBListener(OnR2Button, this), true);
			btnR2->EnableFocusEvent(false);
		}
		paf::ui::Widget *btnCancel = m_rootWidget->FindChild(paf::IDParam(0xE0922C87U), 0);
		if (btnCancel != NULL) {
			btnCancel->AddEventListener(kEventButtonDecide,
				new paf::ui::EventCBListener(OnCancelButton, this), true);
			btnCancel->EnableFocusEvent(false);
		}
	}

	m_padListener = paf::common::SharedPtr<paf::inputdevice::InputListener>(
		new PasscodePadListener(m_rootWidget->m_env, this));
	if (m_padListener.get() != NULL) {
		m_padListener->m_type = paf::inputdevice::DEVICE_TYPE_TOUCHSCREEN_BACK;
		paf::inputdevice::AddInputListener(m_padListener);
	}
	m_state = 1;
}

void CompanionPasscodePage::OnInit(paf::ui::Widget *widget)
{
	CompanionPageBase::OnInit(widget);
	g_sceneManager->RegisterActivePage(m_pageId.GetIDHash(), this);
	m_result = 2;
	m_rootWidget->Hide(0xFF, NULL, NULL, 0.0f);
	m_rootWidget->Show(0xFF, new paf::Timer(250.0f), NULL, 0.0f);
	SetupUI();
}

void CompanionPasscodePage::OnUpdate()
{
	if (m_state != 2)
		return;
	if (m_padListener.get() != NULL) {
		paf::inputdevice::DelInputListener(m_padListener);
		m_padListener.reset();
	}
	m_closeTimer.DoTick();
	if (m_closeTimer.IsFinished()) {
		g_sceneManager->ClosePage(m_plugin, m_pageId);
		m_state = 3;
	}
}

__attribute__((noinline)) bool CompanionPasscodePage::IsFinished() const
{
	return (m_state == 3 || m_state == 2);
}

void CompanionPasscodePage::OnL2Button(SceInt32 type, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	CompanionPasscodePage *page = static_cast<CompanionPasscodePage *>(userData);
	PasscodePadListener *listener = static_cast<PasscodePadListener *>(page->m_padListener.get());
	if (listener->m_passcode.size() != 4 && !listener->m_keyHeld) {
		listener->m_keyHeld = true;
		paf::Framework::Instance()->PlayCommonSE(1, 0.0f, false);
		PasscodeKeyEntry keyTable[10];
		sce_paf_memcpy(keyTable, kPasscodeKeyTable, sizeof(keyTable));
		for (SceUInt32 i = 0; i < 10; ++i) {
			if ((keyTable[i].mask & 0x10000U) != 0) {
				listener->m_passcode.append(1, (char)keyTable[i].ch);
				break;
			}
		}
		listener->m_page->OnPasscodeChanged(listener->m_passcode);
	}
	if (listener->m_passcode.size() != 4)
		listener->m_keyHeld = false;
}

void CompanionPasscodePage::OnR2Button(SceInt32 type, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	CompanionPasscodePage *page = static_cast<CompanionPasscodePage *>(userData);
	PasscodePadListener *listener = static_cast<PasscodePadListener *>(page->m_padListener.get());
	if (listener->m_passcode.size() != 4 && !listener->m_keyHeld) {
		listener->m_keyHeld = true;
		paf::Framework::Instance()->PlayCommonSE(1, 0.0f, false);
		PasscodeKeyEntry keyTable[10];
		sce_paf_memcpy(keyTable, kPasscodeKeyTable, sizeof(keyTable));
		for (SceUInt32 i = 0; i < 10; ++i) {
			if ((keyTable[i].mask & 0x20000U) != 0) {
				listener->m_passcode.append(1, (char)keyTable[i].ch);
				break;
			}
		}
		listener->m_page->OnPasscodeChanged(listener->m_passcode);
	}
	if (listener->m_passcode.size() != 4)
		listener->m_keyHeld = false;
}

void CompanionPasscodePage::OnCancelButton(SceInt32 type, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	static_cast<CompanionPasscodePage *>(userData)->BeginClose(2);
}

/* --- CompanionRegistExecPage --- */

CompanionRegistExecPage::CompanionRegistExecPage(paf::Plugin *plugin, const paf::IDParam &pageId)
	: CompanionPageBase(plugin, pageId)
	, m_state(0)
	, m_timer(0.0f)
	, m_result(0)
{
}

CompanionRegistExecPage::~CompanionRegistExecPage()
{
}

void CompanionRegistExecPage::OnInit(paf::ui::Widget *widget)
{
	CompanionPageBase::OnInit(widget);
	g_sceneManager->RegisterActivePage(m_pageId.GetIDHash(), this);
	m_result = 0;
	paf::ui::Widget *body = m_rootWidget->FindChild(paf::IDParam(0xADB91232U), 0);
	body->Hide(0xFF, NULL, NULL, 0.0f);
	body->Show(0xFF, new paf::Timer(250.0f), NULL, 0.0f);
	RemotePlayUiInitWaitPage(0, widget);
	m_spinner.Start(widget);
	m_timer.InitTimer(250.0f, 0, 0, -1, NULL);
	m_state = 1;
}

void CompanionRegistExecPage::BeginClose(bool slideOut, bool success)
{
	paf::ui::Widget *body = m_rootWidget->FindChild(paf::IDParam(0xADB91232U), 0);
	body->Hide(0xFF, new paf::Timer(250.0f), NULL, 0.0f);
	m_timer.InitTimer(250.0f, 0, 0, -1, NULL);
	m_spinner.Stop();

	if (slideOut) {
		paf::ui::Widget *bottom = m_rootWidget->FindChild(paf::IDParam(0xFE7BECA9U), 0);
		paf::math::v4 size = *bottom->GetSize(0);
		paf::math::v4 pos = bottom->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(pos.extract_y() - size.extract_y());
		bottom->SetPos(pos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}

	if (success) {
		m_state = 4;
		paf::ui::Widget *panel = m_rootWidget->FindChild(paf::IDParam(0x44633565U), 0);
		paf::math::v4 pos = panel->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(pos.extract_y() - 20.0f);
		panel->SetPos(pos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	} else {
		m_state = 3;
	}
}

void CompanionRegistExecPage::OnUpdate()
{
	switch (m_state) {
	case 1:
		m_timer.DoTick();
		if (m_timer.IsFinished())
			m_state = 2;
		break;
	case 2: {
		SceInt32 regState = RemotePlayUiGetRegistState();
		switch (regState) {
		case 1:
			return;
		case 4:
			if (!m_spinner.IsWaitingReverse())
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
		if (m_state != 2)
			RemotePlayUiStop(m_plugin);
		break;
	}
	case 3:
		m_timer.DoTick();
		if (m_timer.IsFinished()) {
			SceInt32 regState = RemotePlayUiGetRegistState();
			if (regState == 2) {
				m_result = 2;
			} else if (regState == 3) {
				paf::Plugin::PageOpenParam openParam;
				openParam.overwrite_draw_priority = 100;
				g_sceneManager->OpenPage(m_plugin, paf::IDParam(kPageHashRegistPin), openParam);
				m_result = 1;
			} else {
				m_result = 2;
			}
			g_sceneManager->ClosePage(m_plugin, m_pageId);
			m_state = 5;
		}
		break;
	case 4:
		m_timer.DoTick();
		if (m_timer.IsFinished()) {
			g_sceneManager->ClosePage(m_plugin, m_pageId);
			m_state = 5;
		}
		break;
	default:
		break;
	}
}

__attribute__((noinline)) bool CompanionRegistExecPage::IsFinished() const
{
	return (m_state == 0 || m_state == 4 || m_state == 5);
}

__attribute__((noinline)) bool CompanionRegistExecPage::WasCancelled() const
{
	return (m_state == 5 && m_result == 2);
}

/* --- CompanionRegistPinPage --- */

CompanionRegistPinPage::CompanionRegistPinPage(paf::Plugin *plugin, const paf::IDParam &pageId)
	: CompanionPageBase(plugin, pageId)
	, m_state(0)
	, m_timer(0.0f)
	, m_result(0)
{
}

CompanionRegistPinPage::~CompanionRegistPinPage()
{
}

void CompanionRegistPinPage::OnInit(paf::ui::Widget *widget)
{
	CompanionPageBase::OnInit(widget);
	g_sceneManager->RegisterActivePage(m_pageId.GetIDHash(), this);
	m_result = 0;
	m_rootWidget->Hide(0xFF, NULL, NULL, 0.0f);
	m_rootWidget->Show(0xFF, new paf::Timer(250.0f), NULL, 0.0f);
	RemotePlayUiStart(m_plugin);
	RemotePlayUiInitPinPage(0, widget);
	m_state = 1;
}

void CompanionRegistPinPage::BeginClose(bool slideOut)
{
	paf::ui::Widget *body = m_rootWidget->FindChild(paf::IDParam(0x59F07363U), 0);
	body->Hide(0xFF, new paf::Timer(250.0f), NULL, 0.0f);
	m_timer.InitTimer(250.0f, 0, 0, -1, NULL);
	if (slideOut) {
		paf::ui::Widget *bottom = m_rootWidget->FindChild(paf::IDParam(0xBDA28F6DU), 0);
		paf::math::v4 size = *bottom->GetSize(0);
		paf::math::v4 pos = bottom->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(pos.extract_y() - size.extract_y());
		bottom->SetPos(pos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}
	m_state = 2;
}

void CompanionRegistPinPage::OnUpdate()
{
	if (m_state == 1) {
		SceInt32 pinState = RemotePlayUiGetPinState();
		if (pinState == 2)
			BeginClose(true);
		else if (pinState == 3)
			BeginClose(false);
	} else if (m_state == 2) {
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
			m_state = 3;
		}
	}
}

__attribute__((noinline)) bool CompanionRegistPinPage::IsFinished() const
{
	return (m_state == 0 || m_state == 3);
}

__attribute__((noinline)) bool CompanionRegistPinPage::WasCancelled() const
{
	return (m_state == 3 && m_result == 2);
}

/* --- DeviceListItemFactory & CompanionConnectPage --- */

paf::ui::ListItem *DeviceListItemFactory::Create(CreateParam &param)
{
	paf::Plugin *plugin = g_connectPage->GetPlugin();
	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(param.m_parent, paf::IDParam(kTemplateDeviceItemHash), openParam);
	paf::ui::ListItem *item = FindChildOfType<paf::ui::ListItem>(param.m_parent, kListItemDeviceHash);
	item->SetName("");
	paf::math::v4 cellSize = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
	item->SetSize(cellSize, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	item->SetAdjust(1, item->m_adjust_y, item->m_adjust_z);
	g_connectPage->BindListItem((SceUInt32)param.m_cell, item);
	item->Hide(0xFF, NULL, NULL, 0.0f);
	item->Show(0xFF, new paf::Timer(250.0f), NULL, 0.0f);
	return item;
}

CompanionConnectPage::CompanionConnectPage(paf::Plugin *plugin, const paf::IDParam &pageId)
	: CompanionPageBase(plugin, pageId)
	, m_state(0)
	, m_currentViewHash(0)
	, m_fadingOut(false)
	, m_errorDialogId(-1)
	, m_needWaitStop(false)
	, m_connectResultType(false)
	, m_pendingError(0)
	, m_hasNewDeviceList(false)
	, m_utilEvent(0)
	, m_utilError(0)
	, m_listFrozen(false)
	, m_searchTimer(0.0f)
	, m_hideWaiting(false)
	, m_furlStack(NULL)
{
	g_connectPage = this;
	sce_paf_memset(&m_incomingList, 0, sizeof(m_incomingList));
	sce_paf_memset(&m_displayList, 0, sizeof(m_displayList));
}

CompanionConnectPage::~CompanionConnectPage()
{
	g_connectPage = NULL;
}

void CompanionConnectPage::AnimateViewIn(paf::ui::Widget *root, SceUInt32 viewHash)
{
	if (!g_dialogManager->IsRemotePlayMode())
		return;

	SceUInt32 slideXHash = 0;
	if (viewHash == kViewSearchingHash)
		slideXHash = 0x5757A539U;
	else if (viewHash == kViewDeviceListHash)
		slideXHash = 0x825EA8ADU;

	if (slideXHash != 0) {
		paf::ui::Widget *w = root->FindChild(paf::IDParam(slideXHash), 0);
		if (w != NULL) {
			paf::math::v4 origPos = w->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			paf::math::v4 startPos = origPos;
			startPos.set_x(origPos.extract_x() + 400.0f);
			w->SetPos(startPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			w->SetPos(origPos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		}
	}

	SceUInt32 slideYHash = 0;
	if (viewHash == kViewSearchingHash)
		slideYHash = 0x460E307DU;
	else if (viewHash == kViewDeviceListHash)
		slideYHash = 0x8EE7BC74U;
	else if (viewHash == kViewNoDeviceHash)
		slideYHash = 0x6A80D5CBU;
	else if (viewHash == kViewConnectingHash)
		slideYHash = 0xF776216EU;

	if (slideYHash != 0) {
		paf::ui::Widget *w = root->FindChild(paf::IDParam(slideYHash), 0);
		paf::math::v4 origPos = w->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		paf::math::v4 startPos = origPos;
		startPos.set_y(origPos.extract_y() - w->GetSize(0)->extract_y());
		w->SetPos(startPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		w->SetPos(origPos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}
}

void CompanionConnectPage::ShowSearchingView(bool fadeIn)
{
	paf::ui::Widget *container = m_rootWidget->FindChild(paf::IDParam(kConnectRootPlaneHash), 0);
	paf::Plugin::TemplateOpenParam openParam;
	m_plugin->TemplateOpen(container, paf::IDParam(kTemplateSearchingHash), openParam);
	paf::ui::Widget *view = container->FindChild(paf::IDParam(kViewSearchingHash), 0);
	paf::ui::Button *cancelBtn = FindChildOfType<paf::ui::Button>(view, kButtonCancelHash);
	cancelBtn->AddEventListener(kEventButtonDecide,
		new paf::ui::EventCBListener(OnButtonEvent, this), false);
	paf::common::MainThreadCallList::Register(OnBusyIconTick, m_rootWidget);
	if (fadeIn) {
		view->Hide(0xFF, NULL, NULL, 0.0f);
		view->Show(0xFF, new paf::Timer(250.0f), NULL, 0.0f);
	} else {
		AnimateViewIn(m_rootWidget, kViewSearchingHash);
	}
	m_currentViewHash = kViewSearchingHash;
}

void CompanionConnectPage::AnimateViewOut(paf::ui::Widget *root, SceUInt32 viewHash)
{
	if (!g_dialogManager->IsRemotePlayMode())
		return;

	SceUInt32 slideXHash = 0;
	if (viewHash == kViewSearchingHash)
		slideXHash = 0x5757A539U;
	else if (viewHash == kViewDeviceListHash)
		slideXHash = 0x825EA8ADU;

	if (slideXHash != 0) {
		paf::ui::Widget *w = root->FindChild(paf::IDParam(slideXHash), 0);
		if (w != NULL) {
			paf::math::v4 origPos = w->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			paf::math::v4 endPos = origPos;
			endPos.set_x(origPos.extract_x() + 400.0f);
			w->SetPos(endPos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		}
	}

	SceUInt32 slideYHash = 0;
	if (viewHash == kViewSearchingHash)
		slideYHash = 0x460E307DU;
	else if (viewHash == kViewDeviceListHash)
		slideYHash = 0x8EE7BC74U;
	else if (viewHash == kViewNoDeviceHash)
		slideYHash = 0x6A80D5CBU;
	else if (viewHash == kViewConnectingHash)
		slideYHash = 0xF776216EU;

	if (slideYHash != 0) {
		paf::ui::Widget *w = root->FindChild(paf::IDParam(slideYHash), 0);
		paf::math::v4 origPos = w->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		paf::math::v4 endPos = origPos;
		endPos.set_y(origPos.extract_y() - w->GetSize(0)->extract_y());
		w->SetPos(endPos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}
}

void CompanionConnectPage::FinishWithStatus(SceUInt16 statusCode)
{
	CompanionDialogResult result;
	sce_paf_memset(&result, 0, sizeof(result));
	result.statusCode = statusCode;

	switch (statusCode) {
	case 1:
	case 2:
		result.ipAddr = g_dialogManager->TargetInfo().ipAddr;
		result.port = g_dialogManager->TargetInfo().port;
		break;
	case 0x8001U:
	case 0x8003U:
	case 0x8005U:
		sceCompanionUtilStop();
		m_needWaitStop = false;
		break;
	default:
		break;
	}

	g_dialogManager->SetResult(&result);
	m_state = 17;
	AnimateViewOut(m_rootWidget, m_currentViewHash);
	m_rootWidget->Hide(0xFF, new paf::Timer(250.0f), NULL, 0.0f);
}

void CompanionConnectPage::OnInit(paf::ui::Widget *widget)
{
	CompanionPageBase::OnInit(widget);
	m_furlStack = new FurlStack(false);
	g_sceneManager->RegisterActivePage(m_pageId.GetIDHash(), this);
	m_rootWidget->Hide(0xFF, NULL, NULL, 0.0f);
	m_rootWidget->Show(0xFF, new paf::Timer(250.0f), NULL, 0.0f);

	sceCompanionUtilSetCallbackHandlerInternal(StaticUtilCallback, 1);
	m_utilEvent = 0;
	m_utilError = 0;
	if (sceCompanionUtilSearchToOrbis() != 0) {
		FinishWithStatus(0x8005U);
		return;
	}

	ShowSearchingView(false);
	if (g_dialogManager->IsRemotePlayMode())
		m_searchTimer.InitTimer(5000.0f, 0, 0, -1, NULL);
	m_listFrozen = false;
	m_state = 1;
}

void CompanionConnectPage::DestroyCurrentView()
{
	if (m_currentViewHash == kViewConnectingHash)
		m_spinner.Stop();
	else if (m_currentViewHash == kViewSearchingHash)
		paf::common::MainThreadCallList::Unregister(OnBusyIconTick, m_rootWidget);

	paf::ui::Widget *view = m_rootWidget->FindChild(paf::IDParam(m_currentViewHash), 0);
	if (view != NULL)
		view->DestroyWidget();
	m_currentViewHash = 0;
}

void CompanionConnectPage::OpenPasscodePage(bool isRetry)
{
	if (m_errorDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_errorDialogId);
		m_errorDialogId = -1;
	}
	g_pageManager->m_passcodePage->SetRetry(isRetry);
	paf::Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 99;
	g_sceneManager->OpenPage(m_plugin, paf::IDParam(kPageHashPasscode), openParam);
	m_state = 11;
}

void CompanionConnectPage::FadeOutCurrentView(bool twoStage)
{
	if (m_currentViewHash == kViewConnectingHash)
		m_spinner.Stop();
	else if (m_currentViewHash == kViewSearchingHash)
		paf::common::MainThreadCallList::Unregister(OnBusyIconTick, m_rootWidget);

	if (twoStage) {
		paf::ui::Widget *view = m_rootWidget->FindChild(paf::IDParam(m_currentViewHash), 0);
		SceUInt32 innerHash = m_currentViewHash;
		if (m_currentViewHash == kViewSearchingHash)
			innerHash = 0x3AF58780U;
		else if (m_currentViewHash == kViewDeviceListHash)
			innerHash = 0x6DF7638CU;
		else if (m_currentViewHash == kViewConnectingHash)
			innerHash = 0x1317D02FU;

		paf::ui::Widget *inner = m_rootWidget->FindChild(paf::IDParam(innerHash), 0);
		inner->m_user_data[0] = view;
		inner->m_user_data[1] = this;
		inner->Hide(0xFF, new paf::Timer(250.0f), OnViewFadeOutDone, 0.0f);
		m_fadingOut = true;
	} else {
		paf::ui::Widget *view = m_rootWidget->FindChild(paf::IDParam(m_currentViewHash), 0);
		view->m_user_data[0] = view;
		view->m_user_data[1] = this;
		view->Hide(0xFF, new paf::Timer(250.0f), OnViewFadeOutDone, 0.0f);
		m_currentViewHash = 0;
	}
}

void CompanionConnectPage::HideWaitingLabel(float durationMs)
{
	paf::ui::Widget *container = m_rootWidget->FindChild(paf::IDParam(kConnectRootPlaneHash), 0);
	if (container == NULL)
		return;
	paf::ui::Widget *label = container->FindChild(paf::IDParam(0x1EF00FB8U), 0);
	if (label == NULL)
		return;
	if (durationMs > 0.0f)
		label->Hide(0xFF, new paf::Timer(durationMs), NULL, 0.0f);
	else
		label->Hide(0xFF, NULL, NULL, 0.0f);
}

__attribute__((noinline)) bool CompanionConnectPage::CheckStandbyDevice()
{
	const char *targetMac = g_dialogManager->TargetInfo().macHex;
	if (m_hasNewDeviceList) {
		m_hasNewDeviceList = false;
		m_displayList = m_incomingList;
	}
	for (SceUInt32 i = 0; i < m_displayList.count; ++i) {
		if (sce_paf_strncmp(targetMac, m_displayList.entries[i].macHex, 13) == 0) {
			if (m_displayList.entries[i].status != 1)
				return false;
			HideWaitingLabel(0.0f);
			return true;
		}
	}
	return false;
}

void CompanionConnectPage::ShowConnectingView(bool fromRegist)
{
	paf::ui::Widget *container = m_rootWidget->FindChild(paf::IDParam(kConnectRootPlaneHash), 0);
	paf::Plugin::TemplateOpenParam openParam;
	m_plugin->TemplateOpen(container, paf::IDParam(kTemplateConnectingHash), openParam);
	paf::ui::Widget *view = container->FindChild(paf::IDParam(kViewConnectingHash), 0);
	paf::ui::Button *cancelBtn = FindChildOfType<paf::ui::Button>(view, kButtonCancelHash);
	cancelBtn->AddEventListener(kEventButtonDecide,
		new paf::ui::EventCBListener(OnButtonEvent, this), false);
	CheckStandbyDevice();
	m_spinner.Start(m_rootWidget);
	view->Hide(0xFF, NULL, NULL, 0.0f);
	view->Show(0xFF, new paf::Timer(250.0f), NULL, 0.0f);

	if (fromRegist) {
		paf::ui::Widget *body = view->FindChild(paf::IDParam(0x162FDF8EU), 0);
		paf::math::v4 origPos = body->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		paf::math::v4 startPos = origPos;
		startPos.set_y(origPos.extract_y() + 20.0f);
		body->SetPos(startPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		body->SetPos(origPos, new paf::Timer(250.0f), paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}
	m_currentViewHash = kViewConnectingHash;
}

void CompanionConnectPage::OpenRegistPinPage()
{
	paf::Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 99;
	g_sceneManager->OpenPage(m_plugin, paf::IDParam(kPageHashRegistPin), openParam);
	m_state = 8;
}

SceInt32 CompanionConnectPage::ShowErrorDialog(SceInt32 errorCode, SceUInt16 resultCode)
{
	CommonGuiMessageDialogParam param(errorCode);
	switch (errorCode) {
	case kErrCompanionGeneral:
		if (resultCode == 0x8006U)
			param.messageId = 0x43A87C3CU;
		else if (resultCode == 0x8007U)
			param.messageId = 0x6E34F330U;
		else
			param.messageId = 0x8A5D28C3U;
		param.defaultButton = 0;
		break;
	case kErrCompanionWakeFailed:
		param.messageId = 0x6578516FU;
		param.defaultButton = 0;
		break;
	case kErrCompanionWakeTimeout:
		param.messageId = 0xE9742534U;
		param.defaultButton = 0;
		break;
	case kErrCompanionBusy:
		param.messageId = 0x7315D978U;
		param.defaultButton = 0;
		break;
	case kErrCompanionReject6:
	case kErrCompanionReject8:
	case kErrCompanionReject11:
	case kErrCompanionReject1E:
		param.messageId = 0x8A5D28C3U;
		param.defaultButton = 0;
		break;
	default:
		param.messageId = 0;
		param.defaultButton = 1;
		break;
	}

	param.option.flags = 19;
	param.cancelButton = 2;
	param.buttonCount = 0;

	if (m_errorDialogId != -1)
		return -1;

	param.resourcePlugin = m_plugin;
	sce_paf_memset(param.dimmerColor, 0, sizeof(param.dimmerColor));
	param.openHandler = new ConnectErrorOpenHandler();
	param.handler = new ConnectErrorCloseHandler(this, resultCode);
	m_errorDialogId = SceCommonGuiDialog_20B141F1(&param);
	return m_errorDialogId;
}

void CompanionConnectPage::RefreshDeviceListView()
{
	paf::ui::ListView *listView = FindChildOfType<paf::ui::ListView>(m_rootWidget, kListViewDeviceHash);
	if (listView == NULL)
		return;
	listView->BlockSync();
	SceInt32 num = listView->GetCellNum(0);
	if (num > 0)
		listView->DeleteCell(0, 0, (SceUInt32)num);
	if (m_displayList.count != 0)
		listView->InsertCell(0, 0, m_displayList.count);
	listView->UnblockSync();
}

void CompanionConnectPage::InitDeviceListView(paf::ui::Widget *viewWidget)
{
	paf::ui::ListView *listView = FindChildOfType<paf::ui::ListView>(viewWidget, kListViewDeviceHash);
	if (listView == NULL)
		return;
	listView->Clear();
	listView->BlockSync();
	listView->SetScrollType(paf::ui::ListView::SCROLL_TYPE_VERTICAL);
	listView->SetGenerateMargin(paf::math::v2(0.0f, 240.0f));
	listView->SetItemFactory(new DeviceListItemFactory());
	listView->InsertSegment(0, 1);
	listView->SetCellSizeDefault(0, paf::math::v4(0.0f, 90.0f, 0.0f, 0.0f));
	listView->InsertCell(0, 0, m_displayList.count);
	listView->UnblockSync();
}

void CompanionConnectPage::ShowDeviceListView()
{
	paf::ui::Widget *container = m_rootWidget->FindChild(paf::IDParam(kConnectRootPlaneHash), 0);
	paf::Plugin::TemplateOpenParam openParam;
	m_plugin->TemplateOpen(container, paf::IDParam(kTemplateDeviceListHash), openParam);
	paf::ui::Widget *view = container->FindChild(paf::IDParam(kViewDeviceListHash), 0);
	InitDeviceListView(view);

	paf::ui::Text *fallbackText = FindChildOfType<paf::ui::Text>(view, 0xE7FD7903U);
	fallbackText->Hide(0xFF, NULL, NULL, 0.0f);

	paf::ui::Text *headerText = FindChildOfType<paf::ui::Text>(view, 0x6A8F9D14U);
	headerText->AddEventListener(kEventStateReady,
		new paf::ui::EventCBListener(OnHeaderTextLayout, fallbackText), true);
	headerText->Hide(0xFF, NULL, NULL, 0.0f);

	paf::ui::Button *retryBtn = FindChildOfType<paf::ui::Button>(view, kButtonRetryHash);
	retryBtn->Hide(0xFF, NULL, NULL, 0.0f);
	retryBtn->Show(0xFF, new paf::Timer(250.0f), NULL, 0.0f);
	retryBtn->AddEventListener(kEventButtonDecide,
		new paf::ui::EventCBListener(OnButtonEvent, this), false);

	paf::ui::Button *cancelBtn = FindChildOfType<paf::ui::Button>(view, kButtonCancelHash);
	cancelBtn->AddEventListener(kEventButtonDecide,
		new paf::ui::EventCBListener(OnButtonEvent, this), false);

	paf::ui::Widget *footer = view->FindChild(paf::IDParam(0x8EE7BC74U), 0);
	footer->Hide(0xFF, NULL, NULL, 0.0f);
	footer->Show(0xFF, new paf::Timer(250.0f), NULL, 0.0f);

	m_state = 2;
	m_currentViewHash = kViewDeviceListHash;
}

void CompanionConnectPage::ConnectToDevice(SceUInt32 index)
{
	if (index >= m_displayList.count)
		return;

	if (g_dialogManager->IsRemotePlayMode() &&
		m_currentViewHash == kViewDeviceListHash && m_rootWidget != NULL) {
		paf::ui::Widget *panel = m_rootWidget->FindChild(paf::IDParam(0x17F3D329U), 0);
		if (panel != NULL) {
			m_furlStack->Clear();
			m_furlStack->Push(panel);
			m_furlStack->Push(new paf::ui::Group(panel, NULL));
		}
	}

	FadeOutCurrentView(true);
	CompanionOrbisConnectInfo &target = g_dialogManager->TargetInfo();
	sce_paf_memset(&target, 0, sizeof(target));
	target.ipAddr = m_displayList.entries[index].ipAddr;
	target.port = m_displayList.entries[index].port;
	sce_paf_memcpy(target.macHex, m_displayList.entries[index].macHex, 13);
	m_hideWaiting = false;

	if (IsOrbisRegistered(target.macHex) != 0) {
		if (g_dialogManager->ConnectToOrbis(&target) != 0)
			FinishWithStatus(0x8005U);
		else
			m_state = 3;
	} else {
		m_state = 7;
	}
}

void CompanionConnectPage::ShowNoDeviceView()
{
	paf::ui::Widget *container = m_rootWidget->FindChild(paf::IDParam(kConnectRootPlaneHash), 0);
	paf::Plugin::TemplateOpenParam openParam;
	m_plugin->TemplateOpen(container, paf::IDParam(kTemplateNoDeviceHash), openParam);
	paf::ui::Widget *view = container->FindChild(paf::IDParam(kViewNoDeviceHash), 0);

	paf::ui::Button *retryBtn = FindChildOfType<paf::ui::Button>(view, kButtonRetryHash);
	retryBtn->AddEventListener(kEventButtonDecide,
		new paf::ui::EventCBListener(OnButtonEvent, this), false);

	paf::ui::Button *cancelBtn = FindChildOfType<paf::ui::Button>(view, kButtonCancelHash);
	cancelBtn->AddEventListener(kEventButtonDecide,
		new paf::ui::EventCBListener(OnButtonEvent, this), false);

	view->Hide(0xFF, NULL, NULL, 0.0f);
	view->Show(0xFF, new paf::Timer(250.0f), NULL, 0.0f);
	m_state = 16;
	m_currentViewHash = kViewNoDeviceHash;
}

void CompanionConnectPage::OnUpdate()
{
	switch (m_state) {
	case 1: {
		if (g_dialogManager->IsRemotePlayMode()) {
			m_searchTimer.DoTick();
			if (!m_searchTimer.IsFinished())
				break;
		} else if (!m_hasNewDeviceList) {
			break;
		}

		int netState = 0;
		SceInt32 netErr = sceNetCtlInetGetState(&netState);
		if (netErr == 0) {
			if (netState != 3) {
				netErr = kErrCompanionGeneral;
			} else {
				SceNetCtlInfo info;
				netErr = sceNetCtlInetGetInfo(SCE_NET_CTL_INFO_DEVICE, &info);
				if (netErr == 0 && info.device == 2)
					netErr = kErrCompanionGeneral;
			}
		}
		if (netErr != 0) {
			ShowErrorDialog(netErr, 0x8006U);
			m_state = 15;
			break;
		}

		if (m_hasNewDeviceList) {
			m_hasNewDeviceList = false;
			m_displayList = m_incomingList;
		}
		if (m_displayList.count == 0) {
			FadeOutCurrentView(false);
			ShowNoDeviceView();
		} else if (m_displayList.count == 1) {
			ConnectToDevice(0);
		} else {
			FadeOutCurrentView(false);
			ShowDeviceListView();
		}
		break;
	}
	case 2:
		if (!g_dialogManager->IsRemotePlayMode() && m_hasNewDeviceList) {
			m_hasNewDeviceList = false;
			m_displayList = m_incomingList;
			RefreshDeviceListView();
		}
		break;
	case 3:
		if (m_currentViewHash == 0) {
			ShowConnectingView(false);
			m_state = 4;
		}
		break;
	case 4:
	case 12:
		if (m_pendingError != 0) {
			ShowErrorDialog(m_pendingError, 0x8003U);
			m_state = 15;
			break;
		}
		if (m_hideWaiting) {
			m_hideWaiting = false;
			HideWaitingLabel(250.0f);
		}
		if (m_utilEvent == 7) {
			m_state = 5;
		} else if (m_utilEvent == 8) {
			SceUInt16 status = 0x8003U;
			if (m_utilError == 2 || m_utilError == 3 || m_utilError == 4)
				status = 0x8007U;
			ShowErrorDialog(kErrCompanionGeneral, status);
			m_state = 15;
		}
		break;
	case 5:
		if (g_companionConnected)
			FinishWithStatus(m_connectResultType ? 1U : 2U);
		break;
	case 6:
		FadeOutCurrentView(true);
		m_state = 7;
		break;
	case 7:
		if (m_currentViewHash == 0)
			OpenRegistPinPage();
		break;
	case 8:
		if (g_pageManager->m_registPinPage->IsFinished() &&
			g_pageManager->m_registExecPage->IsFinished()) {
			if (g_pageManager->m_registPinPage->WasCancelled() ||
				g_pageManager->m_registExecPage->WasCancelled()) {
				FinishWithStatus(0x8001U);
				break;
			}
			if (g_dialogManager->ConnectToOrbis(&g_dialogManager->TargetInfo()) != 0)
				g_pageManager->m_connectPage->FinishWithStatus(0x8005U);
			ShowConnectingView(true);
			m_state = 12;
		}
		break;
	case 9:
		FadeOutCurrentView(true);
		m_state = 10;
		break;
	case 10:
		if (m_currentViewHash == 0)
			OpenPasscodePage(false);
		break;
	case 11:
		if (g_pageManager->m_passcodePage->IsFinished()) {
			SceInt32 passResult = g_pageManager->m_passcodePage->GetResult();
			if (passResult == 1) {
				if (g_dialogManager->ConnectToOrbis(&g_dialogManager->TargetInfo()) != 0) {
					FinishWithStatus(0x8005U);
				} else {
					ShowConnectingView(false);
					m_state = 12;
				}
			} else if (passResult == 2) {
				FinishWithStatus(0x8001U);
			}
		}
		break;
	case 13:
		FadeOutCurrentView(true);
		m_state = 14;
		break;
	case 14:
		OpenPasscodePage(true);
		break;
	case 17:
		if (m_rootWidget->m_show_alpha < 0.02f) {
			if (m_currentViewHash != 0)
				DestroyCurrentView();
			if (m_needWaitStop) {
				m_state = 18;
			} else {
				sceCompanionUtilSetCallbackHandlerInternal(NULL, 1);
				delete m_furlStack;
				m_furlStack = NULL;
				g_sceneManager->ClosePage(m_plugin, m_pageId);
				g_dialogManager->NotifyFinish();
				m_state = 19;
			}
		}
		break;
	case 18: {
		SceUInt16 utilState = 0;
		SceCompanionUtil_7AB433EC(&utilState);
		if (utilState != 1) {
			sceCompanionUtilSetCallbackHandlerInternal(NULL, 1);
			delete m_furlStack;
			m_furlStack = NULL;
			g_sceneManager->ClosePage(m_plugin, m_pageId);
			g_dialogManager->NotifyFinish();
			m_state = 19;
		}
		break;
	}
	default:
		break;
	}
}

void CompanionConnectPage::OnButtonEvent(SceInt32 type, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(handler);
	CompanionConnectPage *self = static_cast<CompanionConnectPage *>(userData);
	SceUInt32 hash = widget->m_name.GetIDHash();

	if (hash == kButtonDeviceConnectHash) {
		paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(widget);
		self->ConnectToDevice((SceUInt32)item->GetCellIndex());
	} else if (hash == kButtonCancelHash) {
		self->FinishWithStatus(0x8001U);
	} else if (hash == kButtonRetryHash) {
		self->FadeOutCurrentView(false);
		self->ShowSearchingView(true);
		if (g_dialogManager->IsRemotePlayMode())
			self->m_searchTimer.InitTimer(5000.0f, 0, 0, -1, NULL);
		self->m_listFrozen = false;
		self->m_state = 1;
	}
}

void CompanionConnectPage::BindListItem(SceUInt32 index, paf::ui::Widget *itemWidget)
{
	if (index >= m_displayList.count)
		return;
	const CompanionDeviceEntry &entry = m_displayList.entries[index];

	paf::ui::Text *nameText = FindChildOfType<paf::ui::Text>(itemWidget, 0xB8D550C1U);
	paf::string utf8Name(entry.hostName);
	paf::wstring wideName;
	paf::common::Utf8ToUtf16(utf8Name, &wideName, 0);
	nameText->SetString(wideName);

	paf::ui::Text *statusText = FindChildOfType<paf::ui::Text>(itemWidget, 0x1AF9C241U);
	paf::wstring statusLabel;
	if (entry.status == 1)
		statusLabel = m_plugin->GetString(paf::IDParam(0x97FA5C30U));
	else if (entry.status == 2)
		statusLabel = m_plugin->GetString(paf::IDParam(0xB8F37B13U));
	else
		statusLabel = L"";
	statusText->SetString(statusLabel);

	paf::ui::Button *connectBtn = FindChildOfType<paf::ui::Button>(itemWidget, kButtonDeviceConnectHash);
	connectBtn->AddEventListener(kEventButtonDecide,
		new paf::ui::EventCBListener(OnButtonEvent, this), false);
}

void CompanionConnectPage::OnUtilCallback(SceUInt16 event, void *data)
{
	switch (event) {
	case 2:
		if (!m_listFrozen) {
			m_hasNewDeviceList = true;
			m_incomingList = *static_cast<const CompanionDeviceList *>(data);
		}
		break;
	case 3: {
		SceUInt32 code = static_cast<const SceUInt32 *>(data)[1];
		m_hideWaiting = true;
		if (code == 2)
			m_pendingError = kErrCompanionWakeFailed;
		else if (code == 3)
			m_pendingError = kErrCompanionWakeTimeout;
		break;
	}
	case 5:
		switch (*static_cast<const SceUInt32 *>(data)) {
		case 0:
		case 0x14:
		case 0x17:
			return;
		case 6:
			m_pendingError = kErrCompanionReject6;
			break;
		case 7:
			m_pendingError = kErrCompanionBusy;
			break;
		case 8:
			m_pendingError = kErrCompanionReject8;
			break;
		case 0x11:
			m_pendingError = kErrCompanionReject11;
			break;
		case 0x15:
			m_state = 6;
			break;
		case 0x16:
			if (m_state == 3 || m_state == 4)
				m_state = 9;
			break;
		case 0x18:
			if (m_state == 12)
				m_state = 13;
			break;
		case 0x1E:
			m_pendingError = kErrCompanionReject1E;
			break;
		default:
			m_pendingError = kErrCompanionUnknown;
			break;
		}
		break;
	case 6: {
		SceInt32 val = *static_cast<const SceInt32 *>(data);
		m_connectResultType = false;
		if (val == 0 || val == 10 || val == 16)
			m_connectResultType = true;
		break;
	}
	case 7:
		m_utilEvent = event;
		m_utilError = 0;
		break;
	case 8:
		m_utilEvent = event;
		m_utilError = *static_cast<const SceInt32 *>(data);
		break;
	case 18:
		g_companionConnected = true;
		break;
	default:
		break;
	}
}

void CompanionConnectPage::StaticUtilCallback(SceUInt16 event, void *data)
{
	if (g_connectPage != NULL)
		g_connectPage->OnUtilCallback(event, data);
}

void CompanionConnectPage::OnHeaderTextLayout(SceInt32 type, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	paf::ui::Text *shortText = static_cast<paf::ui::Text *>(handler);
	paf::ui::Widget *fallbackText = static_cast<paf::ui::Widget *>(userData);
	paf::math::v2 bounds;
	shortText->GetBounds(bounds);
	paf::ui::Widget *toShow = (shortText->GetSize(0)->extract_x() <= bounds.extract_x())
		? fallbackText
		: static_cast<paf::ui::Widget *>(shortText);
	toShow->Show(0xFF, new paf::Timer(250.0f), NULL, 0.0f);
}

void CompanionConnectPage::OnViewFadeOutDone(paf::Timer *timer, paf::ui::AnimListener *listener,
	void *widget, void *userData, void *unused)
{
	(void)timer;
	(void)listener;
	(void)userData;
	(void)unused;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(widget);
	CompanionConnectPage *self = static_cast<CompanionConnectPage *>(w->m_user_data[1]);
	paf::ui::Widget *target = static_cast<paf::ui::Widget *>(w->m_user_data[0]);
	if (!self->m_fadingOut) {
		target->DestroyWidget();
		return;
	}
	target->m_user_data[0] = target;
	self->m_fadingOut = false;
	self->m_currentViewHash = 0;
	target->m_user_data[1] = self;
	target->Hide(0xFF, new paf::Timer(250.0f), OnViewFadeOutDone, 0.0f);
}

void CompanionConnectPage::OnBusyIconTick(void *userData)
{
	paf::ui::Widget *root = static_cast<paf::ui::Widget *>(userData);
	paf::ui::Widget *icon = root->FindChild(paf::IDParam(0xEC1BC393U), 0);
	if (icon == NULL)
		return;
	paf::math::v4 rot = icon->GetRot(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), 0);
	rot.set_z(rot.extract_z() - 0.104719736f);
	icon->SetRot(rot, 0, NULL, paf::ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
}

/* --- Plugin Lifecycle & Module Entry --- */

static void CompanionMainLoopCallback(void *userData)
{
	(void)userData;
	g_dialogManager->Update();
	if (SceCommonDialogMain_75F10F83(kDialogSlotCompanion) != 0) {
		if (g_dialogManager != NULL) {
			CompanionDialogResult result;
			sce_paf_memset(&result, 0, sizeof(result));
			result.statusCode = 0x8002U;
			g_dialogManager->SetResult(&result);
		}
		SceCommonDialogMain_05EFC635(kDialogSlotCompanion);
	}
}

static paf::Plugin::ModuleInterface s_companionPluginIf;

static void CompanionPluginOnBoot(paf::Plugin::InitParam2 *param)
{
	(void)param;
}

static void CompanionPluginOnLoad(paf::Plugin *plugin)
{
	LoadOrbisRegistry();
	if (g_dialogManager == NULL)
		g_dialogManager = new CompanionDialogManager();
	g_dialogManager->InitUI(plugin);
}

static void CompanionPluginOnStart(paf::Plugin *plugin)
{
	g_dialogManager->Start(plugin);
	paf::common::MainThreadCallList::Register(CompanionMainLoopCallback, plugin);
}

static void CompanionPluginOnStop(paf::Plugin *plugin)
{
	paf::common::MainThreadCallList::Unregister(CompanionMainLoopCallback, plugin);
	if (g_dialogManager != NULL)
		g_dialogManager->Stop(plugin);
}

static void CompanionPluginOnUnload(paf::Plugin *plugin)
{
	(void)plugin;
	if (g_dialogManager != NULL) {
		delete g_dialogManager;
		g_dialogManager = NULL;
	}
}

static __attribute__((noinline)) void CompanionModuleInit(SceSize arglen, const void *argp)
{
	(void)arglen;
	for (void (**fn)(void) = __start__Zinit_array; fn < __stop__Zinit_array; ++fn) {
		if (*fn != NULL)
			(*fn)();
	}
	s_companionPluginIf.set_param_func = CompanionPluginOnBoot;
	s_companionPluginIf.init_func = CompanionPluginOnLoad;
	s_companionPluginIf.start_func = CompanionPluginOnStart;
	s_companionPluginIf.stop_func = CompanionPluginOnStop;
	s_companionPluginIf.exit_func = CompanionPluginOnUnload;
	if (argp != NULL) {
		paf::Module *mod = *(paf::Module *const *)argp;
		if (mod != NULL)
			mod->SetInterface(1, &s_companionPluginIf);
	}
}

static __attribute__((noinline)) void CompanionModuleFini(void)
{
	__cxa_finalize(__dso_handle);
}

extern "C" SceInt32 module_start(SceSize arglen, const void *argp)
{
	CompanionModuleInit(arglen, argp);
	return 0;
}

extern "C" SceInt32 module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	CompanionModuleFini();
	return 0;
}
