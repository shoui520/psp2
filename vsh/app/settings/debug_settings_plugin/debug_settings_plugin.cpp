/*
 * Debug settings plugin core — entrypoints, flags, DebugSettingsManager,
 * DebugPageBase, dialog/layout helpers, DebugSettingsFormatter
 * (0x8103b44e..0x8103c00c, 0x8103f320..0x8103f5b4, 0x81044b30..0x8104514c CEX).
 */
#include "debug_settings_plugin.h"
#include <telephony_internal.h>

extern void showSystemError(SceInt32 err, SceInt32 mode);
#include <std/string.h>
#include <std/stdlib.h>
#include <std/string>
#include <framework.h>
#include <job/job.h>
#include <thread/thread.h>
#include <common/shared_ptr.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <widget/w_button.h>
#include <graphics/drawobj/text_obj.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <kernel/iofilemgr.h>
#include <kernel/sysmodule.h>
#include <vshbridge.h>

extern "C" {
int sceSblQafMgrIsAllowMinimumDebugMenuDisplay(void);
int sceSblQafMgrIsAllowLimitedDebugMenuDisplay(void);
#if FW_TYPE_TOOL
int vshSysconIsShowMode(void);
#endif
}

/* External helper in dbrecovery_lib */
extern int DbCheckSetCorruptByPath(const char *path, int writeMagic);

#define DEBUG_ERROR_INVALID_ARG    ((SceInt32)0x80100801)
#define DEBUG_MSG_PLEASE_WAIT      0x9F328FA0u
#define DEBUG_MSG_ERROR_DIALOG     0x34551E30u

static Locale s_savedLocale = (Locale)-1;
static bool s_allowMinDebugMenu = false;
static bool s_allowLimDebugMenu = false;
static bool s_is3GModel = false;
#if FW_TYPE_TOOL
static bool s_isDevMode = false;
#endif
static SceInt32 s_progressDialogId = -1;

void debugMenuFlagsInit(void)
{
	s_allowMinDebugMenu = (sceSblQafMgrIsAllowMinimumDebugMenuDisplay() != 0);
	s_allowLimDebugMenu = (sceSblQafMgrIsAllowLimitedDebugMenuDisplay() != 0);
	int is3g = 0;
	if (sceTelephonyInternalIs3GModel(&is3g) == 0 && is3g != 0)
		s_is3GModel = true;
#if FW_TYPE_TOOL
	s_isDevMode = (vshSblSsIsDevelopmentMode() == 0);
#endif
}

bool isDebugMenuAllowed(SceInt32 mode)
{
	bool ret = false;
	if (mode == 1) {
		if (s_allowLimDebugMenu)
			ret = true;
	} else if (mode == 0) {
		if (s_allowLimDebugMenu || s_allowMinDebugMenu)
			ret = true;
	}
	return ret;
}

bool isDebugIduMode(void)
{
	return vshSysconIsIduMode() != 0;
}

bool isDebug3GModel(void)
{
	return s_is3GModel;
}

#if FW_TYPE_TOOL
bool isDebugDevelopmentMode(void)
{
	return s_isDevMode;
}

bool isDebugShowMode(void)
{
	return vshSysconIsShowMode() == 1;
}
#endif

void debugShowError(SceInt32 err)
{
	showSystemError(err, 1);
}

class DebugSettingsManager {
public:
	static DebugSettingsManager *Instance()
	{
		if (s_instance == NULL)
			s_instance = new DebugSettingsManager();
		return s_instance;
	}

	static void Destroy()
	{
		if (s_instance != NULL) {
			delete s_instance;
			s_instance = NULL;
		}
	}

	void Init(paf::Plugin *plugin)
	{
		m_pages.push_back(new DebugBootParamPage());
		m_pages.push_back(new DebugNetworkPage());
		m_pages.push_back(new DebugNpPage());
		m_pages.push_back(new DebugMobilePage());
		m_pages.push_back(new DebugLocationPage());
		m_pages.push_back(new DebugSystemPage());
		m_pages.push_back(new DebugCoredumpSettingsPage());
		m_pages.push_back(new DebugCoredumpListPage());
#if FW_TYPE_CEX
		m_pages.push_back(new DebugDefaultPage());
#else
		m_pages.push_back(new DebugActivationPage());
#endif
		m_pages.push_back(new DebugUpdatePage());
		m_pages.push_back(new DebugGamePage());
		m_pages.push_back(new DebugVideoPage());
		m_pages.push_back(new DebugLibgxmPage());
		m_pages.push_back(new DebugDtcpipPage());
		m_pages.push_back(new DebugLaunchAppPage());
#if FW_TYPE_CEX
		m_pages.push_back(new DebugIduPage());
#endif

		for (paf::vector<DebugPageBase *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL)
				(*it)->onStart(plugin);
		}
	}

	void Term(paf::Plugin *plugin)
	{
		for (paf::vector<DebugPageBase *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL)
				(*it)->onStop(plugin);
		}
		for (paf::vector<DebugPageBase *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL)
				delete *it;
		}
		m_pages.clear();
	}

	void OnPageInit(const char *pageId, SceInt32 flags, paf::ui::Scene *scene)
	{
		for (paf::vector<DebugPageBase *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL && (*it)->onPageInit(pageId, flags, scene))
				return;
		}
	}

	void OnPageActivate(const char *pageId, SceInt32 flags, paf::ui::Scene *scene)
	{
		for (paf::vector<DebugPageBase *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL && (*it)->onPageActivate(pageId, flags, scene))
				return;
		}
	}

	void OnPageDeactivate(const char *pageId, SceInt32 flags, paf::ui::Scene *scene)
	{
		for (paf::vector<DebugPageBase *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL && (*it)->onPageDeactivate(pageId, flags, scene))
				return;
		}
	}

	SceInt32 OnCheckVisible(const char *elementId, bool *outVisible)
	{
		*outVisible = true;
		SceInt32 err = 0;
		if (debugCheckMenuVisibility(&err, elementId, outVisible) != 0)
			return err;

		for (paf::vector<DebugPageBase *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL) {
				err = 0;
				if ((*it)->onCheckVisible(&err, elementId, outVisible))
					return err;
			}
		}
		return 0;
	}

	SceInt32 OnGetValue(const char *elementId, Element *element)
	{
		for (paf::vector<DebugPageBase *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL) {
				SceInt32 err = 0;
				if ((*it)->onGetValue(&err, elementId, element))
					return err;
			}
		}
		return 0;
	}

	SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget)
	{
		for (paf::vector<DebugPageBase *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL) {
				SceInt32 err = 0;
				if ((*it)->onPostCreate(&err, elementId, widget))
					return err;
			}
		}
		return 0;
	}

	SceInt32 OnSetValue(const char *elementId, const char *value, paf::ui::Widget *widget)
	{
		for (paf::vector<DebugPageBase *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL) {
				SceInt32 err = 0;
				if ((*it)->onSetValue(&err, elementId, value, widget))
					return err;
			}
		}
		return 0;
	}

	SceInt32 OnUpdateValue(const char *elementId, const char *value, paf::ui::Widget *widget)
	{
		for (paf::vector<DebugPageBase *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL) {
				SceInt32 err = 0;
				if ((*it)->onUpdateValue(&err, elementId, value, widget))
					return err;
			}
		}
		return 0;
	}

	void OnPageEnd(const char *pageId)
	{
		for (paf::vector<DebugPageBase *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL && (*it)->onPageEnd(pageId))
				return;
		}
	}

private:
	paf::vector<DebugPageBase *> m_pages;
	static DebugSettingsManager *s_instance;
};

DebugSettingsManager *DebugSettingsManager::s_instance = NULL;

static void onDebugPageInit(const char *pageId, SceInt32 flags, paf::ui::Scene *scene)
{
	DebugSettingsManager::Instance()->OnPageInit(pageId, flags, scene);
}

static void onDebugPageActivate(const char *pageId, SceInt32 flags, paf::ui::Scene *scene)
{
	DebugSettingsManager::Instance()->OnPageActivate(pageId, flags, scene);
}

static void onDebugPageDeactivate(const char *pageId, SceInt32 flags, paf::ui::Scene *scene)
{
	DebugSettingsManager::Instance()->OnPageDeactivate(pageId, flags, scene);
}

static SceInt32 onDebugCheckVisible(const char *elementId, bool *outVisible)
{
	if (elementId == NULL || outVisible == NULL)
		return DEBUG_ERROR_INVALID_ARG;
	*outVisible = true;
	return DebugSettingsManager::Instance()->OnCheckVisible(elementId, outVisible);
}

static SceInt32 onDebugGetValue(const char *elementId, Element *element)
{
	if (elementId == NULL || element == NULL)
		return DEBUG_ERROR_INVALID_ARG;
	return DebugSettingsManager::Instance()->OnGetValue(elementId, element);
}

static SceInt32 onDebugPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return DEBUG_ERROR_INVALID_ARG;
	return DebugSettingsManager::Instance()->OnPostCreate(elementId, widget);
}

static SceInt32 onDebugSetValue(const char *elementId, const char *value, paf::ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return DEBUG_ERROR_INVALID_ARG;
	return DebugSettingsManager::Instance()->OnSetValue(elementId, value, widget);
}

static SceInt32 onDebugUpdateValue(const char *elementId, const char *value, paf::ui::Widget *widget)
{
	return DebugSettingsManager::Instance()->OnUpdateValue(elementId, value, widget);
}

static void onDebugPageEnd(const char *pageId)
{
	DebugSettingsManager::Instance()->OnPageEnd(pageId);
}

static UIManagerCallbacks s_debugCallbacks = {
	onDebugPageInit,
	onDebugPageActivate,
	onDebugPageDeactivate,
	onDebugCheckVisible,
	onDebugGetValue,
	onDebugPostCreate,
	onDebugSetValue,
	onDebugUpdateValue,
	onDebugPageEnd,
	NULL,
	NULL,
	NULL
};

void debugSettingsPluginInit(paf::Plugin *plugin)
{
	plugin->SetInterface(1, &s_debugCallbacks);
	debugMenuFlagsInit();
	DebugSettingsManager::Instance()->Init(plugin);
#if FW_TYPE_TOOL
	sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
#endif
}

void debugSettingsPluginStart(paf::Plugin *plugin)
{
	plugin->SetLocale(Locale_EN);
	s_savedLocale = (Locale)paf::Framework::Instance()->GetCommonResourceLocale();
	paf::Framework::Instance()->SetCommonResourceLocale(Locale_EN);
}

void debugSettingsPluginStop(paf::Plugin *)
{
	paf::Framework::Instance()->SetCommonResourceLocale(s_savedLocale);
}

void debugSettingsPluginExit(paf::Plugin *plugin)
{
	DebugSettingsManager::Instance()->Term(plugin);
	DebugSettingsManager::Destroy();
#if FW_TYPE_TOOL
	if (sceSysmoduleIsLoadedInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL) == 0)
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
#endif
}

/* ---- DebugPageBase & DebugDefaultPage (0x81044b30..0x81044ba6 CEX) ---- */

DebugPageBase::DebugPageBase() {}
DebugPageBase::~DebugPageBase() {}

#if FW_TYPE_CEX
DebugDefaultPage::DebugDefaultPage() {}
DebugDefaultPage::~DebugDefaultPage() {}

bool DebugDefaultPage::onGetValue(SceInt32 *outErr, const char *, Element *)
{
	*outErr = 0;
	return false;
}

bool DebugDefaultPage::onSetValue(SceInt32 *outErr, const char *, const char *, paf::ui::Widget *)
{
	*outErr = 0;
	return false;
}
#endif

SceInt32 debugCheckMenuVisibility(SceInt32 *outErr, const char *elementId, bool *outVisible)
{
	*outErr = 0;
	bool modelOk = true;
	*outVisible = true;
	if (sce_paf_strncmp(elementId, "id_", 3) == 0) {
		modelOk = debugIsModelSupported(elementId + 3);
		*outVisible = debugIsMenuVisible(elementId + 3) && modelOk;
	}
	if (!(*outVisible) && vshSblUtMgrHasComTestFlag() != 0 &&
	    sce_paf_strncmp(elementId, "id_", 3) == 0) {
		*outVisible = debugIsComTestMenu(elementId + 3) && modelOk;
	}
	if (!(*outVisible) && vshSblUtMgrHasStoreFlag() != 0 &&
	    sce_paf_strncmp(elementId, "id_", 3) == 0) {
		const char *key = elementId + 3;
		if (sce_paf_strncmp(key, "psnow", 5) != 0 &&
		    sce_paf_strncmp(key, "psnow_app_cached_url", 20) != 0) {
			*outVisible = debugIsStoreMenu(key) && modelOk;
		} else {
#if FW_TYPE_TOOL
			if (vshSblSsIsDevelopmentMode() == 1)
				*outVisible = debugIsStoreMenu(key) && modelOk;
			else
				*outVisible = false;
#else
			*outVisible = false;
#endif
		}
	}
	return 0;
}

static void debugCloseDialogCb(SceInt32 dialogId, SceInt32, void *)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
}

void debugShowProgressDialog(bool blockInput)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	paf::wstring msg(plugin->GetString(paf::IDParam(DEBUG_MSG_PLEASE_WAIT)));
	paf::wstring title;
	s_progressDialogId = SceCommonGuiDialog_6CE14F66(plugin, title, msg,
							 &SceCommonGuiDialog_2A68B4A4,
							 NULL, NULL);
	if (blockInput) {
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		SceCommonGuiDialog_206623FF(s_progressDialogId, zero, zero);
	}
}

void debugCloseProgressDialog(void)
{
	if (s_progressDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_progressDialogId);
		s_progressDialogId = -1;
	}
}

void debugShowMessageDialog(SceUInt32 msgHash)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	paf::wstring msg(plugin->GetString(paf::IDParam(msgHash)));
	paf::wstring title;
	SceCommonGuiDialog_6CE14F66(plugin, title, msg,
				    &SceCommonGuiDialog_AF75CA6D,
				    debugCloseDialogCb, NULL);
}

void debugShowErrorDialog(SceInt32 errCode)
{
	CommonGuiMessageDialogParam param(errCode);
	param.resourcePlugin = paf::Plugin::Find("debug_settings_plugin");
	param.buttonType = 0;
	param.buttonCount = 2;
	param.defaultButton = 2;
	param.messageId = DEBUG_MSG_ERROR_DIALOG;
	SceCommonGuiDialog_20B141F1(&param);
}

SceInt32 debugIpAddressTextFilter(wchar_t *outBuf, SceUInt32 *outLen,
				  const wchar_t *inBuf, SceUInt32 inLen)
{
	SceUInt32 written = 0;
	if (*outLen < inLen)
		return 0;

	SceInt32 filtered = 0;
	for (SceUInt32 i = 0; i < inLen; i++) {
		wchar_t ch = inBuf[i];
		if ((ch >= L'0' && ch <= L'9') || ch == L'.') {
			*outBuf++ = ch;
			written++;
		} else {
			filtered = 1;
		}
	}
	if (filtered != 0)
		*outLen = written;
	return filtered;
}

#if FW_TYPE_TOOL
SceInt32 debugHexTextFilter(wchar_t *outBuf, SceUInt32 *outLen,
			    const wchar_t *inBuf, SceUInt32 inLen)
{
	SceUInt32 written = 0;
	if (*outLen < inLen)
		return 0;

	SceInt32 filtered = 0;
	for (SceUInt32 i = 0; i < inLen; i++) {
		wchar_t ch = inBuf[i];
		if ((ch >= L'0' && ch <= L'9') ||
		    (ch >= L'A' && ch <= L'F') ||
		    (ch >= L'a' && ch <= L'f')) {
			*outBuf++ = ch;
			written++;
		} else {
			filtered = 1;
		}
	}
	if (filtered != 0)
		*outLen = written;
	return filtered;
}
#endif

void debugAdjustButtonLayout(paf::ui::Widget *widget)
{
	if (widget == NULL || !widget->IsInherit(paf::ui::Button::TypeName()))
		return;

	widget->SetAdjust(0, widget->m_adjust_y, widget->m_adjust_z);
	paf::math::v4 size = *widget->GetSize(0);
	size.set_x(800.0f);
	widget->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);

	paf::graph::DrawObj *drawObj = widget->GetDrawObj(1);
	if (drawObj != NULL && drawObj->IsInherit(paf::graph::TextObj::DrawObjType())) {
		paf::graph::TextObj *textObj = static_cast<paf::graph::TextObj *>(drawObj);
		textObj->SetLayoutAttribute((paf::graph::TextLayoutAttribute)0, (SceInt32)0);
		textObj->SetLayoutAttribute((paf::graph::TextLayoutAttribute)9, false);
	}
}

/* ---- DebugSettingsFormatter (0x8103f320..0x8103f5b4 CEX) ---- */

static SceInt32 debugRemoveAvContentDb(SceInt32 type)
{
	const char *path = NULL;
	switch (type) {
	case 3:
		path = "ux0:/mms/photo/AVContent.db";
		break;
	case 4:
		path = "ux0:/mms/music/AVContent.db";
		break;
	case 5:
		path = "ux0:/mms/video/AVContent.db";
		break;
	default:
		return 0;
	}

	SceInt32 res = 0;
	if (paf::LocalFile::Exists(path)) {
		paf::LocalFile::RemoveFile(path);
		res = DbCheckSetCorruptByPath(path, 1);
		if (res == 0) {
			sceIoSync("ux0:", 0);
			return sceIoSync("ur0:", 0);
		}
	}
	return res;
}

static SceInt32 debugRemoveShellDb(SceInt32 type)
{
	SceInt32 res = paf::Dir::RemoveRecursive("ur0:shell/db");
	paf::Dir::Create("ur0:shell/db", 6);
	if (type == 1) {
		SceUInt32 magic = 0xCAFE0211u;
		paf::LocalFile file;
		paf::LocalFile::OpenArg arg;
		arg.file_type = 1;
		arg.filename = "ur0:shell/db/dbr.db-err";
		arg.flag = 0x603;
		arg.mode = 0x106;
		SceInt32 openRes = file.Open(&arg);
		if (openRes != 0) {
			res = openRes;
		} else {
			SceInt32 wr = file.Write(&magic, sizeof(magic));
			if (wr < 0)
				res = wr;
			file.Close();
		}
		if (res != 0)
			return res;
	}
	return sceIoSync("ur0:", 0);
}

SceInt32 debugFormatExecute(SceInt32 type)
{
	switch (type) {
	case 0:
		paf::Dir::RemoveRecursive("tm0:nphome");
		return paf::Dir::RemoveRecursive("vd0:drm/nphome");
	case 1:
	case 2:
		return debugRemoveShellDb(type);
	case 3:
	case 4:
	case 5:
		return debugRemoveAvContentDb(type);
	case 6:
		return paf::Dir::RemoveRecursive("tm0:teleport");
	default:
		return 0;
	}
}

class DebugSettingsFormatter : public paf::job::JobItem {
public:
	DebugSettingsFormatter(SceInt32 type, void (*callback)(SceInt32))
		: paf::job::JobItem("DebugSettingsFormatter", NULL)
		, m_type(type)
		, m_callback(callback)
	{
	}

	virtual ~DebugSettingsFormatter() {}

	virtual SceInt32 Run()
	{
		SceInt32 res = debugFormatExecute(m_type);
		paf::thread::Sleep(500);
		return res;
	}

	virtual void Finish(SceInt32)
	{
		if (m_callback != NULL)
			m_callback(m_type);
	}

private:
	SceInt32 m_type;
	void (*m_callback)(SceInt32);
};

void debugFormatStart(SceInt32 type, void (*callback)(SceInt32))
{
	paf::common::SharedPtr<paf::job::JobItem> job(new DebugSettingsFormatter(type, callback));
	paf::job::JobQueue::default_queue->Enqueue(job);
}
