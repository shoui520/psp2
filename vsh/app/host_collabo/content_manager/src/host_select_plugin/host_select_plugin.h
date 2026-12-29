/*
 * host_select_plugin.h: Types, interfaces, and declarations for the
 * SceContentManager host_select_plugin.
 * Sony path:
 *   vsh/app/host_collabo/content_manager/src/host_select_plugin/
 * 3.650.011-TOOL: 0x8101e9ec..0x8102e134
 */
#ifndef HOST_SELECT_PLUGIN_H
#define HOST_SELECT_PLUGIN_H

#include <scetypes.h>
#include <plugin.h>
#include <thread/thread.h>
#include <job/job.h>
#include <allocator/heap_allocator.h>
#include <graphics/surface/surface.h>
#include <versatileparam/idparam.h>
#include <widget/core/handler.h>
#include <common/main_thread_call_list.h>
#include <std/string>
#include <std/vector>

#include "mtp_client/mtp_client_lib.h"

namespace paf {
namespace ui {
class ListView;
class Scene;
class TextBox;
class Widget;
}
}

/* Host select internal error codes (0x81000001..0x81000006, verified in 0x81028f3a) */
#define HS_ERROR_WRONG_PIN		((int)0x81000001u)
#define HS_ERROR_CONNECT_USB		((int)0x81000002u)
#define HS_ERROR_NOT_CONNECTED		((int)0x81000003u)
#define HS_ERROR_FAILED			((int)0x81000004u)
#define HS_ERROR_APP_RUNNING		((int)0x81000005u)
#define HS_ERROR_DEVKIT			((int)0x81000006u)

/* MTP host select error codes (0x8054xxxx / 0x80AFxxxx, verified in 0x81028f3a) */
#define HS_ERROR_NET_UNAVAILABLE	((int)0x80540022u)
#define HS_ERROR_NET_IP_CHANGED		((int)0x805400D0u)
#define HS_ERROR_AUTO_CONNECT_FAILED	((int)0x805400D1u)
#define HS_ERROR_CONNECT_FAILED		((int)0x805400D3u)
#define HS_ERROR_DEVICE_CONNECTED_OTHER	((int)0x805400D4u)
#define HS_ERROR_MAX_DEVICES		((int)0x805400D7u)
#define HS_ERROR_MAX_PS3_SYSTEMS	((int)0x805400D8u)
#define HS_ERROR_REGISTER_FAILED	((int)0x805400D9u)
#define HS_ERROR_REGISTER_WRONG_PIN	((int)0x805400DAu)
#define HS_ERROR_REGISTER_TIMEOUT	((int)0x805400DBu)
#define HS_ERROR_UPDATE_REQUIRED_VITA	((int)0x805400E0u)
#define HS_ERROR_UPDATE_REQUIRED_CMA	((int)0x805400E1u)
#define HS_ERROR_UPDATE_REQUIRED_PS3	((int)0x805400E2u)
#define HS_ERROR_UPDATE_REQUIRED_NASNE	((int)0x805400E3u)
#define HS_ERROR_ALREADY_ASSIGNED	((int)0x80AF0020u)
#define HS_ERROR_BUSY			((int)0x80AF0021u)
#define HS_ERROR_OUT_OF_MEMORY		((int)0x80AF0022u)
#define HS_ERROR_NO_DEVICE		((int)0x80AF0025u)

/* Backward aliases while model/jobs still reference old names */
#define HS_ERROR_HOST_TYPE_MISMATCH	HS_ERROR_CONNECT_USB
#define HS_ERROR_INCOMPATIBLE		HS_ERROR_FAILED
#define HS_ERROR_WAITING_HOST		HS_ERROR_APP_RUNNING
#define HS_ERROR_HOST_BUSY		HS_ERROR_AUTO_CONNECT_FAILED

#define HS_MAX_REGISTERED_HOSTS		8
#define HS_PIN_CODE_MAX_LEN		8

/* Host types (normalized from MtpClientHostInfo) */
enum HostSelectHostType {
	HS_HOST_NONE  = 0,
	HS_HOST_PC    = 1,
	HS_HOST_NASNE = 2,
	HS_HOST_PS3   = 3,
};

/* Selection modes passed via plugin argument "mode" */
enum HostSelectMode {
	HS_MODE_DEFAULT  = 0,
	HS_MODE_USB_ONLY = 1,
	HS_MODE_NET_ONLY = 2,
	HS_MODE_CONNECT  = 3,
};

/* 0xC8-byte raw MTP host record (mirrors MtpNetHost in mtp_internal.h) */
struct HostSelectRawHost {
	char name[0x7E];
	SceUInt8 deviceId[16];
	SceUInt8 alignAfterId[2];
	int deviceType;
	SceUInt16 requestPort;
	SceUInt16 alignAfterPort;
	int mtpProtocolVersion;
	int wirelessProtocolVersion;
	char address[16];
	SceUInt64 timestamp;
	SceUInt8 macAddress[6];
	SceUInt8 alignAfterMac[2];
	SceUInt32 supportedDevice;
	SceUInt32 flags;

	int GetDeviceType() const { return deviceType; }
	const SceUInt8 *GetDeviceId() const { return deviceId; }
	SceUInt64 GetTimestamp() const { return timestamp; }
	const char *GetName() const { return name; }
};

bool sameDeviceId(const HostSelectRawHost *host, const MtpClientNetHost *netHost);

/* 0xE8-byte normalized host entry (0x8102c0d8) */
struct HostDeviceEntry {
	virtual ~HostDeviceEntry() {}

	HostSelectRawHost raw;
	int hostType;
	paf::wstring displayName;
	bool isOnline;
	bool isMarkedForDelete;

	void Assign(const HostSelectRawHost *src);
};

class HostSelectContext;

class HostListBaseCore {
public:
	HostListBaseCore() : m_selectedIndex(-1) {}
	virtual ~HostListBaseCore() {}
	virtual int GetCount() const = 0;
	virtual const wchar_t *GetDisplayName(int index) const = 0;
	virtual SceUInt32 GetIconHash(int index) const = 0;
	virtual void SetSelectedIndex(int index);

	int m_selectedIndex;
};

class HostListBase : public HostListBaseCore {
public:
	HostListBase() {}
	virtual ~HostListBase() {}
	virtual int GetCount() const;
	virtual const wchar_t *GetDisplayName(int index) const;
	virtual SceUInt32 GetIconHash(int index) const;
	virtual void SelectByDeviceId(const HostSelectRawHost *raw);

	void Clear();
	void Add(const HostSelectRawHost *raw);
	void Merge(HostListBase *other);
	void SortByTimestamp();
	void SortByName();
	HostDeviceEntry *GetEntry(int index) const;
	HostDeviceEntry *FindByDeviceId(const HostSelectRawHost *raw) const;

	paf::vector<HostDeviceEntry> m_entries;
};

bool hsIsUsbHostSelected(const HostSelectContext *context);

/* 0x14-byte PIN input helper (0x8102c5cc, mirrors TextInputField) */
struct HostPinInput {
	wchar_t *m_buf;
	int m_maxLen;
	int m_len;
	int m_fieldType;

	HostPinInput(int maxLen, int fieldType);
	virtual ~HostPinInput();
	virtual void SetText(const wchar_t *text);
	void ToUtf8(paf::string *out) const;
	bool IsComplete() const { return m_len == m_maxLen; }
};

/* 0x1C-byte registered host list manager (0x8102c66a) */
class HostRegisteredList {
public:
	HostRegisteredList();
	virtual ~HostRegisteredList() {}

	int Refresh();
	void Select(const HostDeviceEntry *entry);
	bool IsFull() const;

	HostListBase m_list;
};

/* 0x1C-byte unregistered/discovered host list manager (0x8102c70e) */
class HostUnregisteredList {
public:
	HostUnregisteredList();
	virtual ~HostUnregisteredList() {}

	HostListBase m_list;
};

/* 0x1C-byte delete-host list manager (0x8102c8a4) */
class HostDeleteList {
public:
	HostDeleteList();
	virtual ~HostDeleteList() {}

	int Refresh();

	HostListBase m_list;
};

/* 0x108-byte currently selected host + PIN buffer (0x8102c782) */
class HostSelectedDevice {
public:
	explicit HostSelectedDevice(const HostDeviceEntry *entry)
		: m_entry(*entry), m_pin(HS_PIN_CODE_MAX_LEN, 0) {}
	virtual ~HostSelectedDevice();

	bool IsPinComplete() const;

	HostDeviceEntry m_entry;
	HostPinInput m_pin;
};

/* 0x0C-byte selection context (0x8102bdb8) */
class HostSelectContext {
public:
	HostSelectContext();
	virtual ~HostSelectContext();

	void SetHostType(int type);
	void Reset();
	int LoadCurrentConnection();
	bool IsPcHost() const { return m_hostType == HS_HOST_PC; }
	bool IsPs3Host() const { return m_hostType == HS_HOST_PS3; }
	bool IsNasneHost() const { return m_hostType == HS_HOST_NASNE; }

	int m_hostType;
	int m_connectionType;
};

/* 0x0C-byte cached connection snapshot (0x8102beb4) */
class HostConnectionInfo {
public:
	HostConnectionInfo();
	virtual ~HostConnectionInfo();

	int Update();
	void SetNetHost(const HostSelectRawHost *raw);

	int m_state;
	HostSelectRawHost *m_netHost;
};

/* Callback interface for async jobs and state machine (0x8102dd44) */
class HostSelectCallback {
public:
	virtual ~HostSelectCallback() {}
	virtual void Invoke(int result) = 0;
};

class HostSelectErrorCallback {
public:
	virtual ~HostSelectErrorCallback() {}
	virtual void Invoke() = 0;
};

void hsPowerTickCallback(void *userData);

class HsPowerTickGuard {
public:
	HsPowerTickGuard();
	virtual ~HsPowerTickGuard();

	void Enable();

	bool m_active;
};

class HostSelectTextCallback {
public:
	virtual ~HostSelectTextCallback() {}
	virtual void Invoke(const wchar_t *text) = 0;
};

template <class T>
class HsPageEventListener : public paf::ui::EventListener {
public:
	typedef void (T::*Method)(paf::ui::EventListener *listener, int eventType,
				  paf::ui::Handler *handler, paf::ui::Event *event, int arg);

	HsPageEventListener(T *target, Method method, int arg)
		: m_target(target), m_method(method), m_arg(arg)
	{
	}

	virtual int32_t Do(int32_t eventType, paf::ui::Handler *handler,
			   paf::ui::Event *event)
	{
		if (m_killed)
			return -1;
		if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(this, eventType, handler, event, m_arg);
		return 0;
	}

	T *m_target;
	Method m_method;
	int m_arg;
};

/* 0x18-byte IME text box wrapper (host_select_ui.cpp 0x8102bd7e..0x8102c138) */
class HsImeTextBox {
public:
	HsImeTextBox();
	virtual ~HsImeTextBox();

	void Init(paf::ui::TextBox *textBox, HostPinInput *input,
		  HostSelectTextCallback *callback);
	void SyncFromField();
	void OnEditBegin(paf::ui::EventListener *listener, int eventType,
			 paf::ui::Handler *handler, paf::ui::Event *event, int arg);
	void OnEnterPressed(paf::ui::EventListener *listener, int eventType,
			    paf::ui::Handler *handler, paf::ui::Event *event, int arg);
	void OnEditEnd(paf::ui::EventListener *listener, int eventType,
		       paf::ui::Handler *handler, paf::ui::Event *event, int arg);

	paf::ui::TextBox *m_textBox;
	HostPinInput *m_input;
	HostSelectTextCallback *m_callback;
	int m_state;
	bool m_flag;
};

class HostSelectJobListener {
public:
	HostSelectJobListener(HostSelectCallback *callback);
	virtual ~HostSelectJobListener();
	virtual void Start() = 0;
	virtual void Abort() = 0;
	virtual void Complete(int result);
	virtual void OnComplete(int result);

	HostSelectCallback *m_callback;
};

/* Base MTP job item (0x28 bytes, 0x8102de0e) */
class HostSelectMtpJob : public HostSelectJobListener, public paf::job::JobItem {
public:
	HostSelectMtpJob(paf::job::JobQueue *queue, HostSelectCallback *callback, const char *name);
	virtual ~HostSelectMtpJob();

	virtual void Start();
	virtual void Abort();
	virtual void Complete(int result);
	virtual void Finish(int result);

	paf::job::JobQueue *m_queue;
};

/* Plugin controller (0x38 bytes, 0x8101ea28) */
class HostSelectController {
public:
	HostSelectController(paf::Plugin *plugin);
	virtual ~HostSelectController();

	void Start();
	static void Cancel();
	void OnStateMachineFinished(int result, int param);

	paf::Plugin *m_plugin;
	paf::Plugin *m_parentPlugin;
	int m_mode;
	int m_region;
	void *m_stateMachine;
	paf::thread::Mutex m_mutex;
};

/* Globals owned by host_select_plugin.cpp */
extern HostSelectController *g_hsController;
extern HostSelectContext *g_hsContext;
extern HostConnectionInfo *g_hsConnInfo;
extern HostRegisteredList *g_hsRegisteredList;
extern HostUnregisteredList *g_hsUnregisteredList;
extern HostDeleteList *g_hsDeleteList;
extern HostSelectedDevice *g_hsSelectedDevice;
extern MtpClient *g_hsMtpClient;
extern paf::memory::HeapAllocator *g_hsHeap;
extern paf::graph::SurfacePool *g_hsSurfacePool;
extern paf::job::JobQueue *g_hsJobQueue;
extern int g_hsTransitionAnim;

/* Plugin entry points wired from cmLoadHostSelectPlugin (0x8101e9ec..0x8101ea20) */
void host_select_plugin_set_param(paf::Plugin::InitParam2 *param);
void host_select_plugin_init(paf::Plugin *plugin);
void host_select_plugin_start(paf::Plugin *plugin);
void host_select_plugin_stop(paf::Plugin *plugin);
void host_select_plugin_exit(paf::Plugin *plugin);

/* Controller query helpers (0x8101ec72..0x8101ece0) */
bool hsIsDefaultMode();
bool hsIsConnectMode();
bool hsIsHostConnectMode();
bool hsIsJapanRegion();
bool hsIsKoreaRegion();
void hsSetTransitionAnim(int anim);

/* Resource helpers (0x8102bbd2..0x8102bd7c) */
const wchar_t *hsGetString(const paf::IDParam &id);
paf::intrusive_ptr<paf::graph::Surface> hsGetTexture(const paf::IDParam &id);
paf::ui::Scene *hsPageOpen(const paf::IDParam &id, int priority);
void hsPageClose(const paf::IDParam &id);
void hsPageCloseAll();
int hsTemplateOpen(paf::ui::Widget *parent, const paf::IDParam &id,
		   const paf::Plugin::TemplateOpenParam &param);

int hsHostTypeTitleId(int hostType);
SceUInt32 hsHostTypeTextureId(int hostType);
int hsGetHostTitleId(const HostSelectContext *context);
SceUInt32 hsGetHostTextureId(const HostSelectContext *context);

/* UI subsystem (host_select_ui.cpp: 0x81027d3c..0x8102bbd2) */
struct HsHeaderConfig {
	const wchar_t *title;
	const wchar_t *footerBack;
	const wchar_t *footerBtn1;
	const wchar_t *footerBtn2;
	bool showBack;
	bool showOption;
	HostSelectCallback *callback;
};

class HsHeaderListener {
public:
	HsHeaderListener();
	virtual ~HsHeaderListener();

	void SetButtonText(int buttonId, const wchar_t *text);
	void SetButtonEnabled(int buttonId, bool enable, bool immediate);
	void Apply(const HsHeaderConfig *cfg);
	paf::ui::Widget *GetButton(int buttonId);
	void SetButtonKeycode(int buttonId, SceUInt32 keycode);

	HostSelectCallback *m_callback;
};

class HsHeaderBarCallback {
public:
	virtual ~HsHeaderBarCallback() {}
	virtual void OnButton(int buttonId) = 0;
};

void hsUiInit();
void hsUiTerm();
void hsCloseStepUi();
void hsImeEndEdit();
void hsBgInit();
void hsBgTerm();
void hsBgShow();
void hsBgHide();
void hsSetConnectImages(paf::ui::Widget *root, const paf::IDParam &leftId,
			const paf::IDParam &rightId);

void hsHeaderFooterInit();
void hsHeaderFooterTerm();
void hsHeaderShow(int mode);
void hsHeaderHide(int mode);
void hsHeaderSetVisible(bool visible);
paf::ui::Widget *hsHeaderGetButton(int buttonId);
void hsHeaderSetTitle(paf::ui::Widget *widget, const wchar_t *title, float extraWidth);

void hsBusyDialogInit();
void hsBusyDialogTerm();
int hsBusyDialogOpen(unsigned int mode, const paf::wstring &message, HostSelectCallback *cb);
void hsBusyDialogClose(int result);

void hsErrorDialogInit();
void hsErrorDialogTerm();
int hsErrorDialogOpen(int errorCode, HostSelectErrorCallback *cb);
void hsErrorDialogClose(int result);

struct PopupListItemData;

void hsImeInit();
void hsImeTerm();
void hsPopupInit();
int hsPopupOpen(const paf::vector<PopupListItemData> &items, HostSelectCallback *cb);
void hsPopupClose();
void hsPopupTerm();

/* State machine & step base (host_select_controller.cpp) */
class HostSelectStep {
public:
	HostSelectStep();
	virtual ~HostSelectStep();
	virtual void Enter(HostSelectCallback *callback);
	virtual void Exit();
	virtual void Cancel();

	void Finish(int result)
	{
		m_result = result;
		Exit();
	}

	HostSelectCallback *m_callback;
	int m_result;
};

class HostSelectPageBase : public HostSelectStep {
public:
	explicit HostSelectPageBase(const paf::IDParam &pageId);
	virtual ~HostSelectPageBase();

	virtual void Enter(HostSelectCallback *callback);
	virtual void Exit();
	virtual void Cancel();
	void ShowTransition();
	void OnHideComplete(int eventId, paf::ui::Handler *widget, paf::ui::Event *event);

	class HideTimerListener;

	void HideTransition();
	virtual void OnOpen();
	virtual void CloseWithResult(int result);
	virtual void OnSetup() = 0;

	void ApplyHeader(HsHeaderListener &header, const wchar_t *title,
			 const wchar_t *footerBack, const wchar_t *footerBtn1,
			 const wchar_t *footerBtn2, bool showBack, bool showOption,
			 HostSelectCallback *cb)
	{
		HsHeaderConfig cfg;
		cfg.title = title;
		cfg.footerBack = footerBack;
		cfg.footerBtn1 = footerBtn1;
		cfg.footerBtn2 = footerBtn2;
		cfg.showBack = showBack;
		cfg.showOption = showOption;
		cfg.callback = cb;
		header.Apply(&cfg);
	}

	virtual void UpdateTransition();
	virtual void OnHeaderButton(int buttonId, int param = 0);

	paf::IDParam m_pageId;
	paf::ui::Scene *m_scene;
};

class HsPinInputPage : public HostSelectPageBase {
public:
	explicit HsPinInputPage(int mode);
	virtual void Exit();
	virtual void OnSetup();
	virtual void UpdateTransition();
	virtual void OnHeaderButton(int buttonId, int param = 0);

	void OnRegistered(int result, int param);
	void OnPinSubmitted(int result, int param);
	void OnErrorClosed(int result);
	void OnRegisterStopped(int result, int param);
	void OnTextChanged(const wchar_t *text, int param);

	int m_mode;
	HsHeaderListener m_header;
	HsImeTextBox m_ime;
	HostSelectedDevice *m_device;
	int m_retryCount;
	bool m_registering;
};

class CmaUrlPage : public HostSelectPageBase {
public:
	CmaUrlPage();
	virtual void OnSetup();

	HsHeaderListener m_header;
};

class HsConnectGuidePage : public HostSelectPageBase {
public:
	HsConnectGuidePage();
	virtual void Exit();
	virtual void OnSetup();
	virtual void UpdateTransition();
	void OnConnectClick(paf::ui::EventListener *listener, int eventType,
			    paf::ui::Handler *handler, paf::ui::Event *event,
			    int arg);
	void OnStopDiscoveryDone(int result, int param);

	HsHeaderListener m_header;
	bool m_needStopDiscovery;
};

class HsDeleteListPage : public HostSelectPageBase {
public:
	HsDeleteListPage();
	virtual void OnSetup();
	virtual void OnHeaderButton(int buttonId, int param = 0);
	virtual void OnDeleteConfirm(int result, int param);

	void UpdateSelectAllButton(bool immediate);
	void SetupListWidget(paf::ui::ListView *listWidget, HostListBase *listSource);
	void SetupItemWidget(paf::ui::Widget *widget, int index, int param);
	void OnItemClicked(int index, int param);
	void OnDeleted(int result, int param);

	HsHeaderListener m_header;
	paf::ui::ListView *m_listWidget;
	HostListBase *m_listSource;
	bool m_allSelected;
	bool m_noneSelected;
};

class HostSelectState {
public:
	HostSelectState() : m_step(NULL) {}
	virtual ~HostSelectState() {}
	virtual void CreatePage() = 0;
	virtual HostSelectState *Next(int *result) = 0;

	HostSelectStep *m_step;
};

class HostSelectStateMachine {
public:
	HostSelectStateMachine();
	virtual ~HostSelectStateMachine();

	void Start(HostSelectCallback *callback);
	void Cancel();
	void Finish();
	void OnStateFinished(int result, int param);

	HostSelectCallback *m_callback;
	HostSelectState *m_state;
	int m_result;
};

/* Model singleton helpers (0x8102bdb8..0x8102c8fa) */
void hsInitHostSelect();
void hsCreateContext();
void hsDestroyContext();
void hsCreateConnInfo();
void hsDestroyConnInfo();
void hsCreateRegisteredList();
void hsDestroyRegisteredList();
void hsCreateUnregisteredList();
void hsDestroyUnregisteredList();
void hsCreateSelectedDevice(const HostDeviceEntry *entry);
void hsDestroySelectedDevice();
void hsCreateDeleteList();
void hsDestroyDeleteList();
void hsCleanupSingletons();

/* Host classification & MTP query helpers (0x8102bfdc..0x8102cc62) */
int hsClassifyHostStatus(const MtpClientStatus *status);
int hsClassifyRawHostType(const HostSelectRawHost *raw);
int hsMtpInit(MtpClient *client);
void hsMtpTerm();
int hsUpdateConnInfo();
int hsCheckConnection(int expectedHostType);
int hsGetConnectedHost(int *outHostType, int *outMode);
int hsGetMaxRegisteredHosts();

/* Job queue lifecycle (0x8102e040..0x8102e126) */
int hsJobQueueInit(MtpClient *client);
void hsJobQueueFini();
paf::job::JobQueue *hsGetJobQueue();

/* Job launch helpers (0x8102cc68..0x8102d788) */
void hsPlayCommonSE(int seId, float vol);
bool hsHasActiveJob();
void hsCancelActiveJob();
#endif /* HOST_SELECT_PLUGIN_H */
