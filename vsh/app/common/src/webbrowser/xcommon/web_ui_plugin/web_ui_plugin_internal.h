/*
 * SceWebUIPlugin (vs0:sys/external/web_ui_plugin.suprx) internal declarations.
 */
#ifndef VSH_APP_COMMON_WEBBROWSER_WEB_UI_PLUGIN_INTERNAL_H
#define VSH_APP_COMMON_WEBBROWSER_WEB_UI_PLUGIN_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <std/list>
#include <common/char_encoding.h>
#include <std/map>
#include <std/memory>

/* the texture's operator-> stays out of line where the anim page sizes its target (declared
   before any paf header uses intrusive_ptr<Surface>) */
namespace paf {
namespace graph {
class Surface;
}

template<>
inline __attribute__((noinline)) graph::Surface *intrusive_ptr<graph::Surface>::operator->() const
{
	return m_ptr;
}

/* and its constructor from a pointer (defined once Surface is complete, below) */
template<>
inline __attribute__((noinline)) intrusive_ptr<graph::Surface>::intrusive_ptr(graph::Surface *ptr,
									   bool add_ref);
}

#include <std/new>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include "../../../../../shell/src/livespace_db/lsdb_new_event.h"
#include <common/ref_obj.h>
#include <common/shared_ptr.h>
#include <common/shared_string.h>
#include <common/string_util.h>
#include <common/transition.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <framework.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/drawobj/plane_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/surface/surface.h>
#include <graphics/text/text_layout.h>
#include <graphics/text/text_style.h>
#include <inputdevice/inputdevice.h>
#include <job/job.h>
#include <math/using_vectormath/matrix.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v3.h>
#include <math/using_vectormath/v4.h>
#include <math/rect.h>
#include <allocator/heap_allocator.h>
#include <plugin.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/focus.h>
#include <widget/core/handler.h>
#include <widget/core/layouter.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_camera.h>
#include <widget/w_check_box.h>
#include <widget/w_dialog.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_progress_bar.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

/* ========================================================================= */
/* Error codes                                                               */
/* ========================================================================= */

#define WEB_UI_ERR_GENERIC			((SceInt32)0x80AF0001)
#define WEB_UI_ERR_NOT_LOADED			((SceInt32)0x80AF0003)
#define WEB_UI_ERR_JOB_INIT			((SceInt32)0x80AF0020)
#define WEB_UI_ERR_CANCELED			((SceInt32)0x80AF0083)
#define WEB_UI_ERR_BLOCKED_EXT			((SceInt32)0x80AF0088)
#define WEB_UI_ERR_NO_EXTENSION			((SceInt32)0x80AF008E)
#define WEB_UI_ERR_INVALID_ARG			((SceInt32)0x80AF008F)

#define WEB_DL_ERR_AUTH_REQUIRED		((SceInt32)0x80007801)
#define WEB_DL_ERR_CANCELED			((SceInt32)0x80007802)
#define WEB_DL_ERR_CONTENT_UNSUPPORTED		((SceInt32)0x80007810)
#define WEB_DL_ERR_NO_MEMORY_CARD		((SceInt32)0x80007811)
#define WEB_DL_ERR_NO_SPACE			((SceInt32)0x80007812)
#define WEB_DL_ERR_TYPE_UNSUPPORTED		((SceInt32)0x80007813)
#define WEB_DL_ERR_OVER_3G_LIMIT		((SceInt32)0x80007814)
#define WEB_DL_ERR_3G_NOT_ALLOWED		((SceInt32)0x80007815)
#define WEB_DL_ERR_BGDL_QUEUE_FULL		((SceInt32)0x80007816)

#define WEB_DL_ERR_DIRECT_GENERIC		((SceInt32)0x80107801)
#define WEB_DL_ERR_DIRECT_DISK_FULL		((SceInt32)0x80107802)
#define WEB_DL_ERR_DIRECT_WRITE_FAIL		((SceInt32)0x80107803)
#define WEB_DL_ERR_DIRECT_ABORT			((SceInt32)0x80107804)
#define WEB_DL_ERR_DIRECT_EXPORT_FAIL		((SceInt32)0x80107805)
#define WEB_DL_ERR_DIRECT_SIZE_MISMATCH		((SceInt32)0x80107806)
#define WEB_DL_ERR_DIRECT_UNKNOWN		((SceInt32)0x80107807)

#define WEB_DL_SVC_ERR_ALREADY_INIT		((SceInt32)0x80103B00)
#define WEB_DL_SVC_ERR_GENERAL			((SceInt32)0x80103B01)
#define WEB_DL_SVC_ERR_CONNECT			((SceInt32)0x80103B02)
#define WEB_DL_SVC_ERR_BUSY			((SceInt32)0x80103B04)
#define WEB_DL_SVC_ERR_INVALID_ARG		((SceInt32)0x80103B06)
#define WEB_DL_SVC_ERR_NO_MEM			((SceInt32)0x80103B07)
#define WEB_DL_SVC_ERR_NOT_INIT			((SceInt32)0x80103B08)
#define WEB_DL_SVC_ERR_AUTH_FAIL		((SceInt32)0x80103B21)
#define WEB_DL_SVC_ERR_UNKNOWN			((SceInt32)0x80103B30)

#define WEB_BGDL_ERR_UNKNOWN_0			((SceInt32)0x80103A00)
#define WEB_BGDL_ERR_UNKNOWN_1			((SceInt32)0x80103A01)
#define WEB_BGDL_ERR_UNKNOWN_2			((SceInt32)0x80103A02)
#define WEB_BGDL_ERR_NO_SPACE			((SceInt32)0x80103A18)
#define WEB_BGDL_ERR_NO_MC			((SceInt32)0x80103A19)
#define WEB_BGDL_ERR_NET_1F			((SceInt32)0x80103A1F)
#define WEB_BGDL_ERR_NET_20			((SceInt32)0x80103A20)
#define WEB_BGDL_ERR_NET_21			((SceInt32)0x80103A21)
#define WEB_BGDL_ERR_AUTH			((SceInt32)0x80103A23)
#define WEB_BGDL_ERR_QUEUE_FULL			((SceInt32)0x80103A2A)

/* ========================================================================= */
/* RCO resource hash IDs (programmatically extracted from 3.650.011-CEX binary)   */
/* ========================================================================= */

#define WEB_RCO_PAGE_DL_CONFIRM			0x12C3B282U
#define WEB_RCO_PAGE_SELECT_POPUP		0x2D2B2550U
#define WEB_RCO_PAGE_DL_ANIM			0x50F78D84U
#define WEB_RCO_PAGE_UPLOAD_DIM			0xAE6F021DU

#define WEB_RCO_TMPL_SELECT_ITEM		0xEF135CA5U
#define WEB_RCO_TMPL_MULTI_ITEM			0xDB679E0FU
/* the multi-select list's row and the body opened into it (names ours) */
#define WEB_RCO_TMPL_MULTI_ROW			0x71A62DCFU
#define WEB_RCO_TMPL_MULTI_ROW_BODY		0x8BA40F37U
#define WEB_RCO_TMPL_CUSTOM_ALERT_BOX		0x3F802602U

#define WEB_RCO_WIDGET_SELECT_TEXT		0x633BA65FU
#define WEB_RCO_WIDGET_MULTI_TEXT		0x917EFC08U
#define WEB_RCO_WIDGET_CHECKBOX			0xBAB68135U
/* the button across the multi-select row (name ours) */
#define WEB_RCO_WIDGET_MULTI_BUTTON		0x8C3AA12BU
#define WEB_RCO_WIDGET_ANIM_PLANE		0x99393C85U
#define WEB_RCO_WIDGET_ANIM_ICON		0xD3D65994U
#define WEB_RCO_WIDGET_ANIM_TARGET		0x4A2D3107U
#define WEB_RCO_TEX_ANIM_BG			0xCD43B04FU

#define WEB_RCO_WIDGET_CONFIRM_BG		0xB8A55B5EU
#define WEB_RCO_WIDGET_CONFIRM_NAME		0xCC73A243U
#define WEB_RCO_WIDGET_CONFIRM_TYPE		0xED5C7D85U
#define WEB_RCO_WIDGET_CONFIRM_SIZE		0x4C8631E2U
#define WEB_RCO_WIDGET_CONFIRM_DEST		0x048C5770U
#define WEB_RCO_WIDGET_CONFIRM_CANCEL		0xA6971682U
#define WEB_RCO_WIDGET_CONFIRM_SAVE		0xFF01CAF3U

#define WEB_RCO_WIDGET_LIST_BOX_1		0x768E69AAU
#define WEB_RCO_WIDGET_LIST_BOX_2		0x918215F3U
#define WEB_RCO_WIDGET_LIST_VIEW		0xD635CD6FU

#define WEB_RCO_MSG_PLEASE_WAIT			0x632B6733U
#define WEB_RCO_MSG_NO_SPACE			0x14CAE26FU
#define WEB_RCO_MSG_NO_MC			0xE5EA6CFCU
#define WEB_RCO_MSG_PHOTO_APP			0x93777E84U
#define WEB_RCO_MSG_MUSIC_APP			0x0B40173FU
#define WEB_RCO_MSG_VIDEO_APP			0xD4DF4C79U
#define WEB_RCO_MSG_SAVING			0x02139F28U
#define WEB_RCO_MSG_OVER_3G_LIMIT		0x996A56F8U
#define WEB_RCO_MSG_OVER_3G_DL			0x162E8F16U
#define WEB_RCO_MSG_3G_DISABLED			0xB7548437U
#define WEB_RCO_MSG_CANNOT_SAVE			0xD86752E2U
#define WEB_RCO_MSG_DL_CONFIRM_FIRST		0xF6F43670U
#define WEB_RCO_MSG_AUTH_HOST			0xC3906886U
#define WEB_RCO_MSG_AUTH_REALM			0xDBF9FEB4U
#define WEB_RCO_MSG_ERR_UNSUPPORTED		0xD09E6F9DU
#define WEB_RCO_MSG_ERR_3G_FORBIDDEN		0xE2A2DDCCU

#define WEB_RCO_DLG_PAGE_BASE			0x3A918C2CU
#define WEB_RCO_DLG_PAGE_STYLE			0x438C7285U
#define WEB_RCO_DLG_PAGE_PROGRESS		0xA9C21C1AU
#define WEB_RCO_DLG_PAGE_LIST			0x355C82C3U
#define WEB_RCO_DLG_PAGE_AUTH			0x6DCE986AU

#define WEB_RCO_DLG_PART_TEXT1			0xD0791765U
#define WEB_RCO_DLG_PART_TEXT2			0x66EA7A2FU
#define WEB_RCO_DLG_PART_BTN1			0x5049F5E4U
#define WEB_RCO_DLG_PART_PROGRESS		0x8EED7923U
#define WEB_RCO_DLG_PART_SIZE			0xA88A81BFU
#define WEB_RCO_DLG_PART_BTN2			0xBD559A97U
#define WEB_RCO_DLG_PART_AUTH_MSG		0x0B6C9BC3U
#define WEB_RCO_DLG_PART_AUTH_USER		0x254E961BU
#define WEB_RCO_DLG_PART_AUTH_PASS		0x837C0D65U
#define WEB_RCO_DLG_PART_AUTH_BTN_CANCEL	0x5049F5E4U
#define WEB_RCO_DLG_PART_AUTH_BTN_OK		0xBD559A97U

#define WEB_RCO_BTN_LABEL_CANCEL		0xADCD9ADFU
#define WEB_RCO_BTN_STYLE_CANCEL		0xC17D7980U
#define WEB_RCO_BTN_LABEL_OK			0x805BECA6U
#define WEB_RCO_BTN_STYLE_OK			0x20413274U

/* ========================================================================= */
/* External system & PAF imports                                             */
/* ========================================================================= */

typedef int (*WebUiNotifyCallback)(int32_t event, void *userdata, int32_t arg);

/*
 * The select element's options as WebMapView hands them over. OpenSelect copies each
 * group and each option by value; their inline virtual destructors give the local
 * vtables (0x8101C2C4, 0x8101C2D4).
 */
class WebMapViewSelectOption {
public:
	virtual ~WebMapViewSelectOption() {}

	paf::string label;
	bool disabled;
	bool selected;
};

class WebMapViewSelectGroup {
public:
	virtual ~WebMapViewSelectGroup() {}

	paf::vector<WebMapViewSelectOption> options;
	paf::string label;
	bool disabled;
};

class WebMapViewSelectParam {
public:
	virtual ~WebMapViewSelectParam() {}

	paf::vector<WebMapViewSelectGroup> groups;
	paf::string title;
	bool isMulti;
	bool isMenu;
};

/* An option label as UTF-16 (out of line in Sony's build: 0x81011480). */
inline __attribute__((noinline)) paf::wstring WebUtf8ToUtf16(const paf::string &src, int flags)
{
	paf::wstring result;

	paf::common::Utf8ToUtf16(src, &result, flags);
	return result;
}

struct WebIoDevctlFreeSize {
	uint64_t maxSize;
	uint64_t freeSize;
	uint32_t clusterSize;
	uint32_t reserved;
};

struct WebSystemSwVersion {
	SceSize size;
	char versionString[28];
	SceUInt32 version;
	SceUInt32 reserved;
};

struct WebPhotoImportDialogParam {
	SceUInt32 sdkVersion;
	SceUInt32 headerPad;
	const SceUInt8 *dimmerColor;
	SceUInt32 titleReserved[16];
	void *selfPtr;
	SceUInt32 mode;
	SceUInt32 visibleCategory;
	SceUInt32 itemCount;
	void *fileData;
	SceUInt32 tailReserved[8];
};

struct WebPhotoImportDialogExtra {
	SceUInt32 size;
	SceUInt32 reserved[8];
};

struct WebPhotoImportDialogResult {
	SceInt32 result;
	SceUInt32 reserved[7];
};

struct WebPhotoImportFileData {
	char filePath[1024];
	char fileName[128];
	SceUInt8 reserved[32];
};

struct WebNetCtlInfo {
	SceUInt32 device;
	SceUInt8 reserved[252];
};

namespace paf {
namespace ui {
struct TextBoxImeParam {
	uint32_t reserved[8];
};
} /* namespace ui */
} /* namespace paf */

extern "C" {

/* ScePafWebMapView */
int ScePafWebMapView_40B2CB4E(void *view, int32_t index, int32_t selected, int32_t done);
int ScePafWebMapView_55A064F2(void *view, int32_t index);
int ScePafWebMapView_B8CFECAE(void *view, const paf::common::String &path,
			      const paf::common::String &name);
int ScePafWebMapView_DBC34D76(void *view);
int ScePafWebMapView_F2D31841(void *view, uint32_t flags, int64_t progress,
			      uint32_t totalFlags, int32_t extra);

/* SceAppMgrUser */
int sceAppMgrAppDataMount(int32_t id, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);

/* SceLibKernel / SceModulemgr / SceSysmodule */
int sceKernelGetSystemSwVersion(WebSystemSwVersion *param);
/* SceSysmodule load/unload */
int sceSysmoduleLoadModule(uint16_t id);
int sceSysmoduleUnloadModule(uint16_t id);
int sceSysmoduleLoadModuleInternal(uint32_t id);
int sceSysmoduleUnloadModuleInternal(uint32_t id);
int sceSysmoduleIsLoadedInternal(uint32_t id);
int sceSysmoduleIsLoaded(uint16_t id);
void *sceClibMemset(void *dst, int c, SceSize n);

/* SceNetCtl / SceTelephonyUtil */
int SceNetCtl_C33D7374(int32_t code, void *info);
int SceTelephonyUtil_68D0E38D(int32_t mode, int64_t *outLimit);
int SceTelephonyUtil_D7362313(int32_t mode, int32_t *outFlag);

/* SceCommonDialog (PhotoImportDialog) */
int SceCommonDialog_452DA757(const WebPhotoImportDialogParam *param,
			     const WebPhotoImportDialogExtra *extra);
int scePhotoImportDialogGetStatus(void);
int scePhotoImportDialogAbort(void);
int scePhotoImportDialogTerm(void);
int scePhotoImportDialogGetResult(WebPhotoImportDialogResult *result);

/* SceRegMgr / SceRegMgrService */
int sceRegMgrGetKeyInt(const char *category, const char *name, int *buf);
int sceRegMgrSetKeyInt(const char *category, const char *name, int buf);
int sceRegMgrSrvGetRegion(int *region);
int sceRegMgrSrvGetRegionStr(char *buf, SceSize len);

/* ScePafStdc global heap */
paf::memory::HeapAllocator *GetGlobalHeapAllocator(void);

/* ScePafMisc Dir / LocalFile / C++ runtime */
void __cxa_finalize(void *dso);

/* SceWebUIPlugin module init/fini */
void webUiCallInitArray(void);
void webUiCallFiniArray(void);

} /* extern "C" */

/* ========================================================================= */
/* EventDispatcher / EventListener (web_ui_dialog.cpp)                       */
/* ========================================================================= */

class WebEventDispatcher;

typedef void (*WebUpdateCallback)(void *userdata);

int WebUnregisterUpdateCallback(WebUpdateCallback func, void *userdata);

class WebEventListener {
public:
	virtual ~WebEventListener();
	virtual void OnEvent(WebEventDispatcher *sender, int32_t event, void *arg) = 0;
};

class WebEventDispatcher {
public:
	struct TimerEntry {
		int32_t event;
		void *arg;
		float remaining;
	};

	WebEventDispatcher();
	virtual ~WebEventDispatcher();

	void ClearTimers();
	void AddListener(WebEventListener *listener);
	void RemoveListener(WebEventListener *listener);
	void Notify(int32_t event, void *arg);
	void UpdateTimers();
	static void UpdateTimersCB(void *userdata);

	paf::list<WebEventListener *> m_listeners;
	paf::list<TimerEntry> m_timers;
	bool m_registered;
};

/* ========================================================================= */
/* DialogPage (web_ui_dialog.cpp)                                            */
/* ========================================================================= */

#define WEB_PAGE_EVENT_PRESS		0x10000003
#define WEB_PAGE_EVENT_PRESS_OUT	0x10000004
#define WEB_PAGE_EVENT_DECIDE		0x10000008

class WebDialogPage {
public:
	WebDialogPage(paf::Plugin *plugin, const paf::IDParam &id,
		      const paf::Plugin::PageOpenParam &openParam,
		      const paf::Plugin::PageCloseParam &closeParam);

	virtual ~WebDialogPage();
	virtual int OnCreate();
	virtual int OnDestroy();
	virtual int Open();
	virtual int Close();
	virtual int Open(const paf::Plugin::PageOpenParam &openParam);
	virtual int Close(const paf::Plugin::PageCloseParam &closeParam);
	virtual int Activate();
	virtual int Inactivate();
	virtual void FadeIn(float timeMs, float delayMs);
	virtual void FadeOut(float timeMs, float delayMs);
	virtual void Hide(float timeMs);
	virtual bool IsOpen();
	virtual bool IsVisible();

	/* the events of the page's root and widgets: the slots of the image dialogs' page class
	   built without OnButton (photoreview_dialog's DialogPage), empty here; FadeIn and FadeOut
	   pass no callback, so OnFadeEnd is never reached */
	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnPress(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnPressOut(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnCancel();
	virtual void OnDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnContextMenu();
	virtual void OnSystemEvent();
	virtual void OnKeyEvent();
	virtual void OnTouchEvent();
	virtual void OnFadeEnd(paf::Timer *t, paf::ui::AnimListener *listener, void *argA,
			       void *userdata, void *argC);
	virtual void OnHidden();

	paf::ui::Scene *GetRoot();
	paf::ui::Widget *FindChild(const paf::IDParam &id, int32_t opt = 0);
	void ListenDecide(const paf::IDParam &id);

	static void InitCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
	static void PressCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
	static void PressOutCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
	static void DecideCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
	static void HiddenCB(paf::Timer *t, paf::ui::AnimListener *listener,
			     void *animObj, void *pageUserData, void *extraUserData);

	paf::Plugin *m_plugin;
	paf::IDParam m_id;
	paf::Plugin::PageOpenParam m_openParam;
	paf::Plugin::PageCloseParam m_closeParam;
};

/* ========================================================================= */
/* WebUiManagerBase & CallbackHolder                                         */
/* ========================================================================= */

class WebUiManagerBase {
public:
	WebUiManagerBase();
	virtual ~WebUiManagerBase();

	virtual int OnInit(paf::Plugin *plugin) = 0;
	virtual int OnTerm(paf::Plugin *plugin) = 0;
	virtual int OnSuspend(paf::Plugin *plugin) = 0;
	virtual int OnResume(paf::Plugin *plugin) = 0;
	virtual paf::Plugin *GetPlugin();

	paf::Plugin *m_plugin;
};

class WebCallbackHolder {
public:
	WebCallbackHolder();
	virtual ~WebCallbackHolder();

	void SetCloseCallback(WebUiNotifyCallback cb, void *userdata);
	int InvokeCallback(WebUiNotifyCallback cb, int32_t event, void *userdata, int32_t arg);

	WebUiNotifyCallback m_openCb;
	void *m_openUserdata;
	WebUiNotifyCallback m_closeCb;
	void *m_closeUserdata;
	int32_t m_reserved;
};

/* ========================================================================= */
/* GuiDialog hierarchy (web_ui_dialog.cpp)                                   */
/* ========================================================================= */

struct WebGuiDialogParam {
	WebGuiDialogParam(paf::Plugin *p = NULL, const paf::IDParam &id = paf::IDParam())
		: plugin(p), textId(id), text(), name(), type(0)
	{
	}

	paf::Plugin *plugin;
	paf::IDParam textId;
	paf::wstring text;
	paf::string name;
	int32_t type;
};

struct WebGuiErrorDialogParam : public WebGuiDialogParam {
	WebGuiErrorDialogParam(paf::Plugin *p = NULL, const paf::IDParam &id = paf::IDParam(),
			       uint8_t flags = 0, int32_t optExtra = 0, bool history = false)
		: WebGuiDialogParam(p, id), optionFlags(flags), optionExtra(optExtra),
		  addHistory(history)
	{
	}

	uint8_t optionFlags;
	int32_t optionExtra;
	bool addHistory;
};

struct WebGuiDialogResult {
	WebGuiDialogResult(const paf::string &n = paf::string(), int32_t d = 0)
		: name(n), decided(d)
	{
	}
	__attribute__((noinline)) ~WebGuiDialogResult() {}

	paf::string name;
	int32_t decided;
};

struct WebGuiAuthResult {
	paf::string username;
	paf::string password;
	int32_t decided;
};

struct WebGuiAuthParam : public CommonGuiDialogParam {
	WebGuiAuthParam() : host(), username(), password(), realm() {}

	paf::string host;
	paf::string username;
	paf::string password;
	paf::string realm;
};

class WebGuiDialog : public WebEventDispatcher {
public:
	explicit WebGuiDialog(const CommonGuiDialogLayout *layout);
	virtual ~WebGuiDialog();

	virtual int Open(const WebGuiDialogParam &param);
	virtual int Close();
	virtual bool IsOpen();
	virtual void OnResult(SceInt32 value, SceInt32 button) = 0;

	bool CloseOnResult() const;
	static void ResultCB(SceInt32 value, SceInt32 button, void *arg);

	WebGuiDialogParam m_param;
	const CommonGuiDialogLayout *m_layout;
	bool m_closeOnResult;
	int32_t m_dialogId;
};

class WebGuiWaitDialog : public WebGuiDialog {
public:
	WebGuiWaitDialog();
	virtual void OnResult(SceInt32 value, SceInt32 button);
};

class WebGuiCancelWaitDialog : public WebGuiDialog {
public:
	WebGuiCancelWaitDialog();
	virtual void OnResult(SceInt32 value, SceInt32 button);
};

class WebGuiAlertDialog : public WebGuiDialog {
public:
	WebGuiAlertDialog();
	virtual void OnResult(SceInt32 value, SceInt32 button);
};

class WebGuiConfirmDialog : public WebGuiDialog {
public:
	WebGuiConfirmDialog();
	virtual void OnResult(SceInt32 value, SceInt32 button);
};

class WebGuiProgressDialog : public WebGuiDialog {
public:
	WebGuiProgressDialog();
	virtual int Open(const WebGuiDialogParam &param);
	virtual int Close();
	virtual void OnResult(SceInt32 value, SceInt32 button);

	paf::ui::Widget *GetProgressBar();

	paf::ui::Widget *m_progressBar;
};

class WebGuiErrorDialog : public WebGuiDialog {
public:
	WebGuiErrorDialog();
	int OpenError(const WebGuiErrorDialogParam &param);
	virtual int Close();
	virtual void OnResult(SceInt32 value, SceInt32 button);
};

class WebGuiAuthDialog : public WebGuiDialog {
public:
	WebGuiAuthDialog();
	int OpenAuth(const WebGuiAuthParam &param, const paf::string &name);
	virtual int Close();
	virtual void OnResult(SceInt32 value, SceInt32 button);
};

/* ========================================================================= */
/* Custom CommonGuiDialog subclasses (select_manager.cpp / ext_ui_manager)   */
/* ========================================================================= */

/* its destructor frees the string in place */
#pragma control %push inlinesize=100
struct WebCustomAlertParam : public CommonGuiDialogParam {
	/* out of line in Sony's build (0x81011C48) */
	__attribute__((noinline)) ~WebCustomAlertParam() {}

	paf::wstring text;
};
#pragma control %pop inlinesize

class WebCustomAlertDialog : public WebGuiDialog {
public:
	WebCustomAlertDialog();
	int OpenCustom(const WebCustomAlertParam &param);
	virtual int Close();
	virtual void OnResult(SceInt32 value, SceInt32 button);
};

struct WebDownloadProgressParam : public CommonGuiDialogParam {
	WebDownloadProgressParam() : totalSize(0)
	{
	}

	paf::wstring titleText;
	paf::wstring fileNameText;
	int64_t totalSize;
};

class WebDownloadProgressDialog : public WebGuiDialog {
public:
	WebDownloadProgressDialog();
	int OpenProgress(const WebDownloadProgressParam &param);
	virtual int Close();
	virtual void OnResult(SceInt32 value, SceInt32 button);

	void HideProgress();
	void EnableCancel();
	void DisableCancel();
	void UpdateProgress(int64_t receivedBytes);

	paf::ui::Widget *m_progressBar;
	WebDownloadProgressParam m_progressParam;
};

namespace paf {
template<>
inline __attribute__((noinline)) intrusive_ptr<graph::Surface>::intrusive_ptr(graph::Surface *ptr,
									   bool add_ref)
	: m_ptr(ptr)
{
	if (add_ref && m_ptr != NULL)
		m_ptr->AddRef();
}
}

/* 0 for a texture, -1 without one (name ours) */
inline __attribute__((noinline)) int32_t WebCheckTexture(const paf::intrusive_ptr<paf::graph::Surface> &tex)
{
	return tex.get() != NULL ? 0 : -1;
}

/*
 * The multi-select model's map of selected rows (0x81012D90..0x810134B4). This
 * build's paf tree takes its nodes from a heap: the tree keeps the allocator it
 * was given (paf's global heap by default) and one for its nodes, and its
 * helpers stay out of line. The names of the allocator and of _Inc are ours.
 */
template<class _Ty>
class WebHeapAllocator {
public:
	typedef size_t size_type;

	WebHeapAllocator() : heap(GetGlobalHeapAllocator())
	{
	}

	template<class _Other>
	WebHeapAllocator(const WebHeapAllocator<_Other> &other) : heap(other.heap)
	{
	}

	__attribute__((always_inline)) _Ty *allocate(size_type count)
	{
		return (_Ty *)heap->sce_paf_malloc(count * sizeof(_Ty));
	}

	__attribute__((noinline)) _Ty *allocate(size_type count, const void *)
	{
		return (_Ty *)heap->sce_paf_malloc(count * sizeof(_Ty));
	}

	__attribute__((noinline)) void deallocate(_Ty *ptr, size_type)
	{
		heap->sce_paf_free(ptr);
	}

	__attribute__((noinline)) void destroy(_Ty *ptr)
	{
		ptr->~_Ty();
	}

	paf::memory::HeapAllocator *heap;
};

namespace paf {

template<>
struct less<int64_t> {
	__attribute__((noinline)) ~less()
	{
	}

	__attribute__((noinline)) bool operator()(const int64_t &left, const int64_t &right) const
	{
		return left < right;
	}
};

template<>
class _Tree<_Tmap_traits<int64_t, int32_t, less<int64_t> > > {
public:
	typedef _Tmap_traits<int64_t, int32_t, less<int64_t> > _Traits;
	typedef _Traits::key_type key_type;
	typedef _Traits::value_type value_type;
	typedef _Traits::key_compare key_compare;
	typedef size_t size_type;

	enum _Redbl {
		_Black,
		_Red
	};

	struct _Node {
		_Node(_Node *parent, _Node *left, _Node *right, const value_type &val, char color)
			: parent(parent), left(left), right(right), value(val), color(color), isnil(false)
		{
		}

		_Node *parent;
		_Node *left;
		_Node *right;
		value_type value;
		char color;
		char isnil;
	};

	typedef WebHeapAllocator<value_type> allocator_type;

	/* In order: the leftmost node of the right subtree, else the first ancestor on the left. */
	static __attribute__((noinline)) _Node *_Inc(_Node *node)
	{
		if (!node->right->isnil) {
			node = node->right;
			while (!node->left->isnil)
				node = node->left;
		} else {
			_Node *parent;

			while (!(parent = node->parent)->isnil && parent->left != node)
				node = parent;
			node = parent;
		}
		return node;
	}

	class iterator {
	public:
		iterator(_Node *where) : node(where)
		{
		}

		iterator(const iterator &other) : node(other.node)
		{
		}

		value_type &operator*() const
		{
			return node->value;
		}

		value_type *operator->() const
		{
			return &node->value;
		}

		__attribute__((noinline)) iterator &operator++()
		{
			if (node != NULL)
				node = _Inc(node);
			return *this;
		}

		bool operator==(const iterator &other) const
		{
			return node == other.node;
		}

		bool operator!=(const iterator &other) const
		{
			return !(*this == other);
		}

		_Node *node;
	};

	explicit __attribute__((noinline)) _Tree(const allocator_type &al = allocator_type())
		: count(0), alval(al), alnod(alval)
	{
		_Node *node = alnod.allocate(1);

		head = node;
		if (node != NULL) {
			node->parent = node;
			node->left = node;
			node->right = node;
			node->color = _Black;
			head->isnil = true;
		}
	}

	~_Tree()
	{
		_Tidy();
		if (head != NULL)
			alnod.heap->sce_paf_free(head);
		head = (_Node *)-1;
		count = (size_type)-1;
	}

	iterator begin()
	{
		return iterator(head != NULL ? head->left : NULL);
	}

	/* WEB_SELECT_TREE_NOINLINE_END: end() out of line (select_manager's loop) */
#ifdef WEB_SELECT_TREE_NOINLINE_END
	__attribute__((noinline))
#endif
	iterator end()
	{
		return iterator(head);
	}

	size_type size() const
	{
		return count;
	}

	iterator find(const key_type &key)
	{
		return iterator(_Find(key));
	}

	void clear()
	{
		_Tidy();
	}

	__attribute__((noinline)) void erase(iterator where)
	{
		if (where.node != NULL) {
			_Node *node = _Find(where.node->value.first);

			if (node != NULL && !node->isnil)
				_Erase(node);
		}
	}

	_Node *_Insert(const value_type &val, bool *inserted);
	void _Tidy();

	_Node *head;
	size_type count;
	allocator_type alval;
	WebHeapAllocator<_Node> alnod;

private:
	/* the head's links: the root, the leftmost and the rightmost node */
	__attribute__((noinline)) _Node *&_Root()
	{
		return head->parent;
	}

	__attribute__((noinline)) _Node *&_Lmost()
	{
		return head->left;
	}

	__attribute__((noinline)) _Node *&_Rmost()
	{
		return head->right;
	}

	static __attribute__((noinline)) bool _Isblack(_Node *node)
	{
		return node->color == _Black;
	}

	static __attribute__((noinline)) _Node *_Min(_Node *node)
	{
		while (!node->left->isnil)
			node = node->left;
		return node;
	}

	static __attribute__((noinline)) _Node *_Max(_Node *node)
	{
		while (!node->right->isnil)
			node = node->right;
		return node;
	}

	/* The node of key, else the nil node it ends at; NULL without a head. */
	_Node *_Find(const key_type &key) const
	{
		if (head == NULL)
			return NULL;

		_Node *node = head->parent;

		while (!node->isnil) {
			if (key < node->value.first)
				node = node->left;
			else if (node->value.first < key)
				node = node->right;
			else
				break;
		}
		return node;
	}

	void _Lrotate(_Node *where)
	{
		if (head == NULL)
			return;

		_Node *node = where->right;

		where->right = node->left;
		if (!node->left->isnil)
			node->left->parent = where;
		node->parent = where->parent;
		if (where->parent->isnil)
			head->parent = node;
		else if (where == where->parent->left)
			where->parent->left = node;
		else
			where->parent->right = node;
		node->left = where;
		where->parent = node;
	}

	void _Rrotate(_Node *where)
	{
		if (head == NULL)
			return;

		_Node *node = where->left;

		where->left = node->right;
		if (!node->right->isnil)
			node->right->parent = where;
		node->parent = where->parent;
		if (where->parent->isnil)
			head->parent = node;
		else if (where == where->parent->right)
			where->parent->right = node;
		else
			where->parent->left = node;
		node->right = where;
		where->parent = node;
	}

	void _Rebalance(_Node *node);
	void _EraseFixup(_Node *fixnode, _Node *fixnodeparent);
	void _Erase(_Node *erasednode);
};

}

class WebMultiSelectModel : public paf::common::RefObj {
public:
	WebMultiSelectModel();
	virtual ~WebMultiSelectModel();

	virtual void Enable();
	virtual void Disable();
	virtual bool IsEnabled();
	virtual void Select(int64_t index);
	virtual void Deselect(int64_t index);
	virtual int32_t IsSelected(int64_t index);
	virtual int32_t GetSelectedCount();
	virtual void Clear();

	bool m_enabled;
	paf::map<int64_t, int32_t> m_selected;
};

/* one row of the multi-select list (64 B); both colours start as the common dialog's default
   colour. The dialog reads only label and disabled. */
struct WebMultiSelectItem {
	WebMultiSelectItem()
		: enabled(true), color(SceCommonGuiDialog_EF2C5382), subColor(SceCommonGuiDialog_EF2C5382),
		  value(0), disabled(false)
	{
	}
	__attribute__((noinline)) ~WebMultiSelectItem() {}

	bool enabled;
	paf::math::v4 color;	/* name ours */
	paf::wstring label;
	paf::math::v4 subColor;	/* name ours */
	int32_t value;		/* name ours */
	bool disabled;
};

/* the list copies a row in place, its copy constructor inlined */
#pragma control %push inlinesize=100
template<> inline void paf::allocator<WebMultiSelectItem>::construct(WebMultiSelectItem *ptr,
								      const WebMultiSelectItem &val)
{
	PAF_PLACEMENT_NEW_COPY((void *)ptr, WebMultiSelectItem, val);
}
#pragma control %pop inlinesize

struct WebMultiSelectDialogParam : public CommonGuiDialogParam {
	WebMultiSelectDialogParam() : adjustBox(false), singleSelect(false) {}

	bool adjustBox;
	uint8_t pad[3];
	paf::wstring title;
	paf::vector<WebMultiSelectItem> items;
	bool singleSelect;
	paf::intrusive_ptr<WebMultiSelectModel> model;
};

class WebMultiSelectListDialog : public WebGuiDialog {
public:
	WebMultiSelectListDialog();
	int OpenList(const WebMultiSelectDialogParam &param);
	virtual int Close();
	virtual void OnResult(SceInt32 value, SceInt32 button);
};

/* CommonGuiDialog low-level custom builders (ext_ui_manager.cpp) */
/*
 * The result handler a dialog opener gives CommonGuiDialog: it passes the result to the
 * opener's callback and closes the dialog. Every opener declares its own (Sony's build has
 * one vtable per opener: 0x8101C61C, 0x8101C630, 0x8101C644, 0x8101C798, 0x8101C954).
 */
#define WEB_GUI_DIALOG_RESULT_HANDLER(name)						\
	class name : public CommonGuiDialogHandler {					\
	public:										\
		name(paf::Plugin *plugin, CommonGuiDialogFunction func, void *arg)	\
			: m_plugin(plugin), m_func(func), m_arg(arg)			\
		{									\
		}									\
											\
		virtual void operator()(SceInt32 value, SceInt32 button)		\
		{									\
			if (m_func != NULL)						\
				m_func(value, button, m_arg);				\
			SceCommonGuiDialog_BC311DC0(value);				\
		}									\
											\
		paf::Plugin *m_plugin;							\
		CommonGuiDialogFunction m_func;						\
		void *m_arg;								\
	}

int WebOpenCustomAlertGuiDialog(const WebCustomAlertParam *param,
				CommonGuiDialogFunction cb, void *userdata);
int WebOpenDownloadProgressGuiDialog(const WebDownloadProgressParam *param,
				     CommonGuiDialogFunction cb, void *userdata);
int WebOpenMultiSelectGuiDialog(const WebMultiSelectDialogParam *param,
				CommonGuiDialogFunction cb, void *userdata);
int WebOpenAuthGuiDialog(const WebGuiAuthParam *param,
			 CommonGuiDialogFunction cb, void *userdata);

/* ========================================================================= */
/* PopupListView engine (popup_list_view.cpp)                                */
/* ========================================================================= */
#include "popup_list_view.h"

/* ========================================================================= */
/* PopupListPage & SelectPopupPage                                           */
/* ========================================================================= */

struct WebPopupListOption {
	WebPopupListOption()
		: mode(0), anchorWidget(NULL), anchorRadius(0.0f),
		  bindCb(NULL), bindArg(NULL), initialIndex(-1)
	{
	}

	int32_t mode;
	paf::ui::Widget *anchorWidget;
	float anchorRadius;
	void (*bindCb)(paf::ui::Widget *, int32_t, void *);
	void *bindArg;
	int32_t initialIndex;
};

/* one row handed to WebPopupListPage::ShowLabels: a text id or a literal label (32 B) */
struct WebPopupTempItem {
	/* builds the empty id in place */
#pragma control %push inlinesize=100
	WebPopupTempItem() : id(), label(), disabled(false) {}
#pragma control %pop inlinesize

	paf::IDParam id;
	paf::wstring label;
	bool disabled;
};

class WebPopupListPage : public WebEventDispatcher, public WebDialogPage {
public:
	WebPopupListPage(paf::Plugin *plugin, const paf::IDParam &id,
			 const paf::Plugin::PageOpenParam &openParam);
	virtual ~WebPopupListPage();

	virtual int Open();
	virtual int Close();
	virtual int Open(const paf::Plugin::PageOpenParam &openParam);
	virtual int Close(const paf::Plugin::PageCloseParam &closeParam);
	virtual void NotifyPopup(int32_t event, void *arg);
	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnSelected(int32_t index);
	virtual void ShowItems(int32_t itemCount, const WebPopupListOption &opt);
	virtual void ShowLabels(const paf::vector<WebPopupTempItem> &items,
				const WebPopupListOption &opt);

	int SetupConfig(PopupListViewConfig *cfg, const WebPopupListOption &opt);
	static void CloseCB(int32_t selectedIndex, void *userdata);
};

struct WebSelectItemEntry {
	/* out of line in Sony's build (0x81011F90) */
	__attribute__((noinline)) ~WebSelectItemEntry() {}

	uint8_t isGroupHeader;
	bool disabled;
	paf::wstring text;
};

/* the list copies an entry in place, its copy constructor inlined */
#pragma control %push inlinesize=100
template<> inline void paf::allocator<WebSelectItemEntry>::construct(WebSelectItemEntry *ptr,
								      const WebSelectItemEntry &val)
{
	PAF_PLACEMENT_NEW_COPY((void *)ptr, WebSelectItemEntry, val);
}
#pragma control %pop inlinesize

/* WebSelectPopupPage::OpenWithItems calls the assignment out of line (0x81012650) */
PAF_VECTOR_NOINLINE_ASSIGN(WebSelectItemEntry)

class WebSelectPopupPage : public WebPopupListPage, public WebEventListener {
public:
	WebSelectPopupPage(paf::Plugin *plugin, const paf::IDParam &id,
			   const paf::Plugin::PageOpenParam &openParam);
	virtual ~WebSelectPopupPage();

	int OpenWithItems(const paf::vector<WebSelectItemEntry> &items,
			  const WebPopupListOption &opt);

	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnSelected(int32_t index);
	virtual void OnEvent(WebEventDispatcher *sender, int32_t event, void *arg);
	virtual void OnHidden();

	static void BindOptionRow(paf::ui::Widget *item, int32_t index, void *userdata);
	static void TextLayoutDoneCB(int32_t type, paf::ui::Handler *self,
				     paf::ui::Event *e, void *userdata);

	paf::vector<WebSelectItemEntry> m_items;
	WebPopupListOption m_opt;
	float m_maxTextWidth;
	float m_fontSize;
};

/* ========================================================================= */
/* ExtensionFilterBase / MimeExtensionFilter / UploadFileSizeFilter          */
/* ========================================================================= */

struct WebExtensionRule {
	paf::string extension;
	int32_t category;
	paf::string mimeType;
};

class WebExtensionFilterBase {
public:
	WebExtensionFilterBase();
	virtual ~WebExtensionFilterBase();

	int CheckMimeAndExtension(const paf::string &filename, const paf::string &mimeType);
	int CheckExtension(const paf::string &filename, int32_t *outCategory);

	paf::vector<WebExtensionRule> m_rules;
	paf::vector<WebExtensionRule> m_extraRules;
};

class WebMimeExtensionFilter : public WebExtensionFilterBase {
public:
	WebMimeExtensionFilter();
	virtual ~WebMimeExtensionFilter();

	int CheckSizeUnder3gLimit(int64_t sizeBytes, int32_t netDevice);
	int CheckSizeUnderCurrent3gLimit(int64_t sizeBytes);
	bool Is3gDownloadWarningEnabled();
};

class WebUploadFileSizeFilter : public WebExtensionFilterBase {
public:
	WebUploadFileSizeFilter();
	virtual ~WebUploadFileSizeFilter();

	int GetMountedFileSize(const paf::string &path, int64_t *outSize);
	int CheckUploadAllowed(const paf::string &path);
};

/* ========================================================================= */
/* DownloadContext / Export / LiveArea / AnimPage (ext_ui_manager.cpp)       */
/* ========================================================================= */

struct WebDownloadInfo {
	WebDownloadInfo()
		: url(), fileName(), title(), filePath(), mimeType(),
		  contentSize(0), receivedSize(0), result(0), status(-2), mediaType(-1)
	{
	}
	virtual ~WebDownloadInfo() {}

	paf::string url;
	paf::string fileName;
	paf::string title;
	paf::string filePath;
	paf::string mimeType;
	int64_t contentSize;
	int64_t receivedSize;
	int32_t result;
	int32_t status;
	int32_t mediaType;
};

struct WebStorageInfo {
	WebStorageInfo()
		: maxSize(0), freeSize(0), clusterSize(0), netDevice(-1), reserved(0)
	{
	}
	virtual ~WebStorageInfo() {}

	int64_t maxSize;
	int64_t freeSize;
	uint32_t clusterSize;
	uint32_t reserved;
	int32_t netDevice;
};

class WebDownloadContext {
public:
	WebDownloadContext();
	virtual ~WebDownloadContext();

	int OnInit();
	int OnTerm();
	WebDownloadInfo *GetInfo();
	void SetInfo(const WebDownloadInfo &info);
	void SetResult(int32_t res);
	void SetStatus(int32_t status);
	int32_t GetStatus() const;

	int CloseFile();
	int OpenFile(const paf::string &path);
	bool IsFileOpen() const;
	int WriteChunk(const void *data, SceSize size);
	int CheckFileExists(const paf::string &path);

	WebStorageInfo *GetStorageInfo();
	int QueryStorageAndNet(const paf::string &device, WebStorageInfo *outInfo);
	int UpdateStorageAndNet(const paf::string &device);
	int UpdateStorageFreeSize(const paf::string &device);

	int StripExtension(const paf::string &filename, paf::string *outBase);
	int DetectMediaCategory(const paf::string &filename, const paf::string &mimeType,
				int32_t *outCategory);
	int ExportPhoto(const WebDownloadInfo &info);
	int ExportMusic(const WebDownloadInfo &info, uint64_t *outContentId);
	int ExportVideo(const WebDownloadInfo &info, uint64_t *outContentId);
	int AppendContentIdParam(int32_t unused, uint64_t contentId, paf::string *outUri);
	int NotifyLiveArea(int32_t category, const paf::string &title, int32_t unused,
			   uint64_t contentId);

	WebDownloadInfo m_info;
	paf::wstring m_displayName;
	WebStorageInfo m_storage;
	SceUID m_fd;
};

class WebDownloadAnimPage : public WebEventDispatcher, public WebDialogPage {
public:
	WebDownloadAnimPage(paf::Plugin *plugin, const paf::IDParam &id,
			    const paf::Plugin::PageOpenParam &openParam);
	virtual ~WebDownloadAnimPage();

	void NotifyAnim(int32_t event);
	void AdvanceStep();
	void StartAnim();
	virtual int Open();
	virtual int Close();
	virtual int Open(const paf::Plugin::PageOpenParam &openParam);
	virtual int Close(const paf::Plugin::PageCloseParam &closeParam);
	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);

	static void StepEndCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			      void *userdata);

	int32_t m_step;
};

/* ========================================================================= */
/* SceDownload IPMI service client & DlJob (ext_ui_manager.cpp / dl_job.cpp) */
/* ========================================================================= */

struct WebBgdlRequestInfo {
	WebBgdlRequestInfo() : url(), fileName(), contentSize(0), authUser(), authPass(), referer()
	{
	}
	virtual ~WebBgdlRequestInfo() {}

	paf::string url;
	paf::string fileName;
	int64_t contentSize;
	paf::string authUser;
	paf::string authPass;
	paf::string referer;
	struct {
		uint8_t validFlag;
		uint8_t hdrPadding[7];
		int32_t httpStatus;
		int32_t mediaType;
		/* storage figures of the download service (names ours): the space shortfall is
		   requiredSize - (storageTotal - storageUsed) */
		int64_t storageTotal;
		int64_t storageUsed;
		int64_t storageReserved;
		int64_t requiredSize;
		int64_t storageSpare;
		int64_t contentSize;
		char fileName[193];
		char mimeType[96];
		char realm[383];
	} meta;
};

struct WebDownloadServiceStatus {
	virtual ~WebDownloadServiceStatus() {}
};

class WebDownloadServiceClient {
public:
	WebDownloadServiceClient();
	virtual ~WebDownloadServiceClient();

	int Initialize();
	int CancelTask();
	int Terminate();
	int QueryMetadata(const WebBgdlRequestInfo *req, WebBgdlRequestInfo *outResp);
	int StartDownload(const WebBgdlRequestInfo *req, WebBgdlRequestInfo *outResp);
	int PauseTask();
	int ResumeTask();

	WebDownloadServiceStatus m_status;
	int32_t m_taskId;
};

class WebDownloadServiceController : public WebEventDispatcher {
public:
	WebDownloadServiceController();
	virtual ~WebDownloadServiceController();

	int DispatchCommand(int32_t cmd, void *reqParam, void *finishCb, void *cbContext);

	WebDownloadServiceClient m_client;
};

struct WebDlJobResponse {
	WebDlJobResponse() : result(0) { sce_paf_memset(&meta, 0, sizeof(meta)); }
	virtual ~WebDlJobResponse() {}

	int32_t result;
	struct {
		uint8_t validFlag;
		uint8_t hdrPadding[7];
		int32_t httpStatus;
		int32_t mediaType;
		/* storage figures of the download service (names ours): the space shortfall is
		   requiredSize - (storageTotal - storageUsed) */
		int64_t storageTotal;
		int64_t storageUsed;
		int64_t storageReserved;
		int64_t requiredSize;
		int64_t storageSpare;
		int64_t contentSize;
		char fileName[193];
		char mimeType[96];
		char realm[383];
	} meta;
};

class WebDlJob : public paf::job::JobItem {
public:
	WebDlJob(WebDownloadServiceClient *client, int32_t cmd,
		 void *reqParam, void *finishCb, void *cbContext);
	virtual ~WebDlJob();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	WebDownloadServiceClient *m_client;
	int32_t m_cmd;
	void *m_reqParam;
	void *m_finishCb;
	void *m_cbContext;
	WebDlJobResponse m_response;
};

/* SceDownload IPMI low-level C++ API (job/dl_job.cpp) */
int WebDlIpmiInitialize(const void *connectParam);
int WebDlIpmiTerminate(int32_t unused);
int WebDlIpmiCancel(int32_t taskId);
int WebDlIpmiResume(int32_t taskId);
int WebDlIpmiPause(int32_t taskId);
int WebDlIpmiQueryInfo(const void *req, const void *auth, void *outInfo);
int WebDlIpmiStartTask(const void *req, const void *auth, const void *meta, int32_t *outTaskId);

/* a LiveArea new event, posted through SceShellSvc's LiveSpace DB service (job/dl_job.cpp) */
int WebLsdbSendNewEvent(LsdbNewEvent *event, bool popup);

/* ========================================================================= */
/* DownloadConfirmPage (download_manager.cpp)                                */
/* ========================================================================= */

class WebDownloadConfirmPage : public WebEventDispatcher, public WebDialogPage {
public:
	WebDownloadConfirmPage(paf::Plugin *plugin, const paf::IDParam &id,
			       const paf::Plugin::PageOpenParam &openParam);
	virtual ~WebDownloadConfirmPage();

	int OpenWithUrl(paf::string url, int64_t contentSize, paf::wstring destApp);
	int OpenWithFile(const paf::string &url, const paf::string &fileName,
			 int64_t contentSize, const paf::wstring &destApp);

	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);

	/* gives the page's widget the focus (names ours) */
	void FocusChild(const paf::IDParam &id)
	{
		paf::ui::Widget *widget = FindChild(id, 0);

		if (widget != NULL)
			widget->SetFocus(static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
	}

	/* binds the keys of the mask to the page's widget */
	void SetChildKeycode(const paf::IDParam &id, uint32_t keycode)
	{
		paf::ui::Widget *widget = FindChild(id, 0);

		if (widget != NULL)
			ScePafWidget_21125870(widget, keycode);
	}
};

/* ========================================================================= */
/* Four UI Managers + PhotoImportDialog                                      */
/* ========================================================================= */

class WebPhotoImportDialog : public WebEventDispatcher {
public:
	WebPhotoImportDialog();
	virtual ~WebPhotoImportDialog();

	void NotifyDialog(int32_t event, void *arg);
	int Init();
	int Open(int32_t mode, const float *dimmerRgba);
	int Abort();
	int Term();
	void ResetResult(void *outArg);
	static void UpdatePolling();
};

class WebDownloadManager : public WebEventListener,
			   public WebUiManagerBase,
			   public WebCallbackHolder {
public:
	explicit WebDownloadManager(paf::Plugin *plugin);
	virtual ~WebDownloadManager();

	virtual void OnEvent(WebEventDispatcher *sender, int32_t event, void *arg);
	virtual int OnInit(paf::Plugin *plugin);
	virtual int OnSuspend(paf::Plugin *plugin);
	virtual int OnResume(paf::Plugin *plugin);
	virtual int OnTerm(paf::Plugin *plugin);

	int CloseAll();
	int ShowError(int32_t errCode, const WebDownloadInfo *info, const WebStorageInfo *storage);
	int OpenWaitDialog(const paf::IDParam &msgId);
	int ResolveDestAppName(int32_t category, paf::wstring *outName);
	int ResolveImageExtension(int32_t imgType, paf::string *outExt);

	int StartDirectDownload(const paf::string &url, int32_t sizeLow, int32_t sizeHigh,
				int32_t mode, const paf::string &mimeType, int32_t imgType,
				void *webMapView);
	int OnDownloadResponse(const paf::string &header, int64_t contentLen,
			       const paf::string &mimeType);
	int MarkCanceled();
	int EnqueueWriteChunk(int32_t mode, const void *data, SceSize size);
	int UpdateProgressUi(int64_t receivedBytes);
	int OnReceiveChunk(int32_t unused, const void *data, SceSize size);
	int OnDownloadFinish(int32_t status);
	void OnErrorDialogEvent(int32_t event);
	void OnProgressDialogEvent(int32_t event);
	void OnWaitDialogEvent(int32_t event);
	int SelectWriteMode(int32_t mediaType, int64_t contentSize, int32_t *outMode);
	void OnConfirmPageEvent(int32_t event);
	void OnPrepareJobDone(void *job);
	void OnWriteJobDone(void *job);
	void OnExportJobDone(void *job);

	static void JobCallback(void *job, void *userdata);

	WebGuiWaitDialog m_waitDialog;
	WebDownloadProgressDialog m_progressDialog;
	WebGuiErrorDialog m_errorDialog;
	WebDownloadConfirmPage m_confirmPage;
	void *m_webMapView;
	int32_t m_state;
	paf::wstring m_destAppName;
	WebDownloadContext m_context;
	WebMimeExtensionFilter m_mimeFilter;
};

class WebBgdlDownloadManager : public WebEventListener,
			       public WebUiManagerBase,
			       public WebCallbackHolder {
public:
	explicit WebBgdlDownloadManager(paf::Plugin *plugin);
	virtual ~WebBgdlDownloadManager();

	virtual void OnEvent(WebEventDispatcher *sender, int32_t event, void *arg);
	virtual int OnInit(paf::Plugin *plugin);
	virtual int OnSuspend(paf::Plugin *plugin);
	virtual int OnResume(paf::Plugin *plugin);
	virtual int OnTerm(paf::Plugin *plugin);

	int CloseAll();
	int OpenWaitReqDialog();
	int StartDownloadRequest(const paf::string &url, int32_t mode);
	int IsActive();
	void OnCustomAlertEvent(int32_t event);
	void OnAuthDialogEvent(int32_t event, void *arg);
	void OnAlertDialog1Event(int32_t event);
	void OnErrorDialogEvent(int32_t event);
	void OnConfirmPageEvent(int32_t event);
	void OnAlertDialog2Event(int32_t event);
	void OnConfirmDialogEvent(int32_t event);
	void OnAnimPageEvent(int32_t event);
	void OnWaitDialogEvent(int32_t event);
	void OnCancelWaitDialogEvent(int32_t event);
	int ShowError(int32_t errCode, const WebDlJobResponse *resp);
	int ResolveDestAppName(int32_t mediaType, paf::wstring *outName);
	int ValidateMetadata(const WebDlJobResponse *resp);
	void OnMetadataReceived(const WebDlJobResponse *resp);
	int OnStartTaskReceived(const WebDlJobResponse *resp);

	static void DlJobCallback(WebDlJob *job, void *userdata);

	WebGuiCancelWaitDialog m_cancelWaitDialog;
	WebGuiWaitDialog m_waitDialog;
	WebDownloadConfirmPage m_confirmPage;
	WebDownloadAnimPage m_animPage;
	WebGuiErrorDialog m_errorDialog;
	WebGuiAlertDialog m_alertDialog1;
	WebGuiConfirmDialog m_confirmDialog;
	WebGuiAlertDialog m_alertDialog2;
	WebGuiAuthDialog m_authDialog;
	WebCustomAlertDialog m_customAlertDialog;
	WebDownloadServiceController m_serviceCtrl;
	WebMimeExtensionFilter m_mimeFilter;
	WebBgdlRequestInfo m_requestInfo;
	paf::wstring m_destAppName;
	int32_t m_active;
};

class WebSelectUiManager : public WebEventListener, public WebUiManagerBase {
public:
	explicit WebSelectUiManager(paf::Plugin *plugin);
	virtual ~WebSelectUiManager();

	virtual void OnEvent(WebEventDispatcher *sender, int32_t event, void *arg);
	virtual int OnInit(paf::Plugin *plugin);
	virtual int OnSuspend(paf::Plugin *plugin);
	virtual int OnResume(paf::Plugin *plugin);
	virtual int OnTerm(paf::Plugin *plugin);

	int CloseAll();
	int OpenSelect(int32_t kind, const WebMapViewSelectParam *param, void *webMapView);
	void NotifySingleSelection(void *webMapView, int32_t index, uint8_t done);
	void OnMultiListEvent(int32_t event, void *arg);
	void OnPopupEvent(int32_t event, int32_t *indexPtr);

	WebSelectPopupPage m_popupPage;
	WebMultiSelectListDialog m_multiDialog;
	paf::intrusive_ptr<WebMultiSelectModel> m_model;
	int32_t m_itemCount;
	bool m_isMulti;
	paf::wstring m_title;
	void *m_webMapView;
};

class WebUploadUiManager : public WebEventListener,
			   public WebUiManagerBase,
			   public WebCallbackHolder {
public:
	WebUploadUiManager();
	virtual ~WebUploadUiManager();

	virtual void OnEvent(WebEventDispatcher *sender, int32_t event, void *arg);
	virtual int OnInit(paf::Plugin *plugin);
	virtual int OnSuspend(paf::Plugin *plugin);
	virtual int OnResume(paf::Plugin *plugin);
	virtual int OnTerm(paf::Plugin *plugin);

	int CloseAll(int32_t keepWait);
	int OpenDialog(int32_t kind, void *webMapView);
	int UpdateProgress(int32_t action, int32_t value);
	void OnCancelWaitEvent(int32_t event);
	int ShowUploadSizeLimitAlert(const paf::IDParam &msgId);
	int ExtractBaseFileName(const paf::string &path, paf::string *outName);
	void OnPhotoImportEvent(int32_t event, const paf::string *selectedPath);

	WebGuiAlertDialog m_alertDialog;
	WebGuiErrorDialog m_errorDialog;
	WebGuiWaitDialog m_waitDialog;
	WebGuiCancelWaitDialog m_cancelWaitDialog;
	WebGuiProgressDialog m_progressDialog;
	WebPhotoImportDialog m_photoImportDialog;
	WebUploadFileSizeFilter m_sizeFilter;
	void *m_webMapView;
	WebUiNotifyCallback m_onOpenCb;
	void *m_onOpenArg;
	WebUiNotifyCallback m_onCloseCb;
	void *m_onCloseArg;
};

/* ========================================================================= */
/* Utilities & Locale formatting (web_ui_utils.cpp / web_ui_locale.cpp)      */
/* ========================================================================= */

int WebGetNetDeviceType(int32_t *outType);
void WebFormat3gLimitSize(paf::string *outText);

paf::wstring WebFormatMessage(const wchar_t *fmt,
			      const wchar_t *subA = NULL, const wchar_t *subB = NULL,
			      const wchar_t *subC = NULL, const wchar_t *subD = NULL,
			      const wchar_t *subE = NULL, const wchar_t *subF = NULL,
			      const wchar_t *subG = NULL, const wchar_t *subH = NULL,
			      const wchar_t *subI = NULL, const wchar_t *subJ = NULL,
			      const wchar_t *subK = NULL);

/* its destructor frees the string in place */
#pragma control %push inlinesize=100
struct WebJobManagerOption {
	WebJobManagerOption() : queueCount(1), name() {}
	WebJobManagerOption(int32_t count, const paf::string &n) : queueCount(count), name(n) {}
	__attribute__((noinline)) ~WebJobManagerOption() {}

	int32_t queueCount;
	paf::string name;
};
#pragma control %pop inlinesize

int WebExtractBetween(const paf::string &src, const paf::string &startDelim,
		      const paf::string &endDelim, paf::string *out);
int WebExtractUrlFilename(const paf::string &url, paf::string *outName);
void WebFormatByteSize(paf::string *outText, int64_t bytes);
int WebEnsureDirExists(const char *path);
int WebRemoveDirIfExists(const char *path);

int WebJobManagerInit(const WebJobManagerOption &opt);
int WebJobManagerTerm();
paf::job::JobQueue *WebJobManagerGetQueue(uint32_t index);

int WebRegGetDownloadConfirmed(int32_t *outVal);
int WebRegSetDownloadConfirmed(int32_t val);
int WebGetRegionString(paf::string *outRegion);
void WebFitTextWidgetFontSize(int32_t eventType, paf::ui::Handler *self,
			      paf::ui::Event *e, void *userdata);

/* Shared global MIME filter used by exported entrypoints */
extern WebMimeExtensionFilter g_webUiMimeFilter;

#endif /* VSH_APP_COMMON_WEBBROWSER_WEB_UI_PLUGIN_INTERNAL_H */
