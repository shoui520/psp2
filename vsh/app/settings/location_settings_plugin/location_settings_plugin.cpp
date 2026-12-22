/*
 * SceSettings location_settings_plugin (0x8105b232..0x8105d834 CEX/TOOL):
 * Per-application and global location data permission settings.
 */
#include "location_settings_plugin.h"

#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <kernel.h>
#include <common/char_encoding.h>
#include <thread/thread.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <telephony_internal.h>

using namespace paf;

namespace {

const char kLocationCellSourceTypeName[] = "location_config_cell_source";
const char kLocationAppVisualizerTypeName[] = "location_config_application_visualizer";
const char kLocationMainSwitchVisualizerTypeName[] = "location_config_main_switch_visualizer";

const char *s_locationPageIds[] = {
	"location_settings"
};

/* 0x81280904: empty CommonGuiDialogHandler subclass for restriction alert */
class LocationDialogCallback : public CommonGuiDialogHandler {
public:
	virtual ~LocationDialogCallback() {}
	virtual void operator()(int32_t dialogId, int32_t buttonId)
	{
		(void)buttonId;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

/* 0x8105c0a2 */
__attribute__((noinline)) uint32_t parseLocationItemIndex(const string &itemKey)
{
	string sub = itemKey.substr(sce_paf_strlen("@Item@"), string::npos);
	return (uint32_t)sce_paf_atoi(sub.c_str());
}

/* 0x8105b2ec */
void locationOnPageInit(const char *pageId, int32_t type, ui::Scene *page)
{
	AppConfigPageManager *mgr = LocationSettingsContext::getInstance()->getPageManager();
	string id(pageId);
	mgr->setCurrentPageId(id);

	AppConfigPageBase *cur = LocationSettingsContext::getInstance()->getPageManager()->currentPage();
	if (cur != NULL)
		cur->onPageInit(pageId, type, page);
}

/* 0x8105b38a */
void locationOnPageActivate(const char *pageId, int32_t type, ui::Scene *page)
{
	AppConfigPageBase *cur = LocationSettingsContext::getInstance()->getPageManager()->currentPage();
	if (cur != NULL)
		cur->onPageActivate(pageId, type, page);
}

/* 0x8105b3b4 */
void locationOnPageDeactivate(const char *pageId, int32_t type, ui::Scene *page)
{
	AppConfigPageBase *cur = LocationSettingsContext::getInstance()->getPageManager()->currentPage();
	if (cur != NULL)
		cur->onPageDeactivate(pageId, type, page);
}

/* 0x8105b3de */
int32_t locationOnCheckVisible(const char *elementId, bool *visible)
{
	AppConfigPageBase *cur = LocationSettingsContext::getInstance()->getPageManager()->currentPage();
	if (cur != NULL)
		return cur->onCheckVisible(elementId, visible);
	return 0;
}

/* 0x8105b404 */
int32_t locationOnPreCreate(const char *elementId, Element *element)
{
	AppConfigPageBase *cur = LocationSettingsContext::getInstance()->getPageManager()->currentPage();
	if (cur != NULL)
		return cur->onPreCreate(elementId, element);
	return 0;
}

/* 0x8105b42a */
int32_t locationOnPostCreate(const char *elementId, ui::Widget *widget)
{
	AppConfigPageBase *cur = LocationSettingsContext::getInstance()->getPageManager()->currentPage();
	if (cur != NULL)
		return cur->onPostCreate(elementId, widget);
	return 0;
}

/* 0x8105b450 */
int32_t locationOnPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	AppConfigPageBase *cur = LocationSettingsContext::getInstance()->getPageManager()->currentPage();
	if (cur != NULL)
		return cur->onPress(elementId, newValue, widget);
	return 0;
}

/* 0x8105b47e */
void locationOnCustomEvent(SceAppMgrAppEvent *event)
{
	for (int32_t i = 0; i < 1; ++i) {
		AppConfigPageManager *mgr = LocationSettingsContext::getInstance()->getPageManager();
		AppConfigPageBase *page = mgr->findPage(string(s_locationPageIds[i]));
		if (page != NULL)
			page->onCustomEvent(event);
	}
}

/* 0x81294d88 */
struct LocationSettingsPluginInterface {
	void (*onPageInit)(const char *pageId, int32_t type, ui::Scene *page);
	void (*onPageActivate)(const char *pageId, int32_t type, ui::Scene *page);
	void (*onPageDeactivate)(const char *pageId, int32_t type, ui::Scene *page);
	int32_t (*onCheckVisible)(const char *elementId, bool *visible);
	int32_t (*onPreCreate)(const char *elementId, Element *element);
	int32_t (*onPostCreate)(const char *elementId, ui::Widget *widget);
	int32_t (*onPress)(const char *elementId, const char *newValue, ui::Widget *widget);
	void *onPostPress;
	void (*onCustomEvent)(SceAppMgrAppEvent *event);
	void *onTerm;
	void *onGetString;
	void *onGetSurface;
};

LocationSettingsPluginInterface s_locationPluginInterface = {
	locationOnPageInit,
	locationOnPageActivate,
	locationOnPageDeactivate,
	locationOnCheckVisible,
	locationOnPreCreate,
	locationOnPostCreate,
	locationOnPress,
	NULL,
	locationOnCustomEvent,
	NULL,
	NULL,
	NULL
};

} /* namespace */

/* 0x8105b232 */
void locationSettingsPluginInit(Plugin *plugin)
{
	LocationSettingsContext::createInstance();
	AppConfigPageManager *mgr = LocationSettingsContext::getInstance()->getPageManager();
	mgr->registerPage(string("location_settings"), new LocationSettingsPage(plugin));
	plugin->SetInterface(1, &s_locationPluginInterface);
}

/* 0x8105b2d8 */
void locationSettingsPluginExit(Plugin *plugin)
{
	(void)plugin;
	AppConfigPageManager *mgr = LocationSettingsContext::getInstance()->getPageManager();
	mgr->clear();
	AppConfigContextBase::destroyInstance();
}

/* =========================================================================
 * LocationSettingsPage (0x8105b598..0x8105bec6)
 * ========================================================================= */

/* 0x8105b598 */
LocationSettingsPage::LocationSettingsPage(Plugin *plugin)
	: AppConfigPageBase(plugin)
	, m_fileList(NULL)
	, m_focusIndex(-1)
	, m_waitDialogId(-1)
{
}

/* 0x8105b5bc / 0x8105b5dc */
LocationSettingsPage::~LocationSettingsPage()
{
	m_fileList = NULL;
}

/* 0x8105b600 */
void LocationSettingsPage::onPageInit(const char *pageId, int32_t type, ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 0) {
		m_fileList = NULL;
		m_focusIndex = -1;
		m_waitDialogId = -1;
	}
}

/* 0x8105b610 */
void LocationSettingsPage::showWaitDialog(bool transparent)
{
	if (m_waitDialogId < 0) {
		wstring msg(m_plugin->GetString(IDParam(0x632B6733u))); /* msg_wait */
		wstring emptyTitle;
		m_waitDialogId = SceCommonGuiDialog_6CE14F66(
			m_plugin, emptyTitle, msg,
			&SceCommonGuiDialog_2A68B4A4, NULL, NULL);
		if (transparent) {
			math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			SceCommonGuiDialog_206623FF(m_waitDialogId, zero, zero);
		}
	}
}

/* 0x8105b73a */
void LocationSettingsPage::startLoadList()
{
	if (m_fileList == NULL)
		return;
	if (LocationSettingsContext::getInstance()->getPageManager()->currentPage() != this)
		return;

	intrusive_ptr<ui::filelist::SegmentSource> segSrc(m_fileList->m_segment_source);
	intrusive_ptr<ui::filelist::CellSource> cellSrc = segSrc->GetCellSource(0, 0);
	AppConfigCellSource *appCell = static_cast<AppConfigCellSource *>(cellSrc.get());
	if (appCell != NULL)
		appCell->startLoad(loadListCallback, this);
	showWaitDialog(true);
}

/* 0x8105b7cc */
void LocationSettingsPage::onPageActivate(const char *pageId, int32_t type, ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 0)
		m_focusIndex = 0;
	startLoadList();
}

/* 0x8105b7dc */
void LocationSettingsPage::onPageDeactivate(const char *pageId, int32_t type, ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 1 && m_fileList != NULL) {
		intrusive_ptr<ui::filelist::SegmentSource> segSrc(m_fileList->m_segment_source);
		intrusive_ptr<ui::filelist::CellSource> cellSrc = segSrc->GetCellSource(0, 0);
		AppConfigCellSource *appCell = static_cast<AppConfigCellSource *>(cellSrc.get());
		if (appCell != NULL)
			appCell->cancelLoad();
		m_fileList = NULL;
		if (m_waitDialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(m_waitDialogId);
			m_waitDialogId = -1;
		}
	}
}

/* 0x8105b860 */
int32_t LocationSettingsPage::onPostCreate(const char *elementId, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "list") == 0) {
		Plugin::TemplateOpenParam openParam;
		m_plugin->TemplateOpen(widget, IDParam(0x3F187491u), openParam); /* template_list */

		ui::Widget *child = widget->FindChild(IDParam(0x38B62BE4u), 0); /* list */
		if (child != NULL && child->IsInherit(ui::FileList::TypeName()))
			m_fileList = static_cast<ui::FileList *>(widget->FindChild(IDParam(0x38B62BE4u), 0));
		else
			m_fileList = NULL;

		filelist::BasicSegmentSource *segSrc = new filelist::BasicSegmentSource();
		m_fileList->SetSegmentSource(intrusive_ptr<ui::filelist::SegmentSource>(segSrc));

		intrusive_ptr<ui::filelist::CellSource> cellSrc(new LocationCellSource(m_plugin));
		ui::filelist::SegmentListAccessor::OptionParam opt(
			(ui::ListView::LayoutType)0, NULL, false, true);
		segSrc->InsertSegment(0, cellSrc, opt);
	}
	return 0;
}

/* 0x8105bb12 */
void LocationSettingsPage::showRestrictionDialog(const IDParam &msgId)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = m_plugin;
	param.text = m_plugin->GetString(msgId);
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new LocationDialogCallback();
	SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x8105bc2c */
int32_t LocationSettingsPage::onPress(const char *elementId, const char *newValue,
				      ui::Widget *widget)
{
	(void)widget;
	if (sce_paf_strcmp(elementId, "main_switch") != 0 || m_fileList == NULL)
		return 0;

	if (sce_paf_strcmp(newValue, "-1") == 0) {
		int32_t reason = LocationSettingsContext::getInstance()->getRestrictionReason();
		uint32_t msgHash = 0;
		if (reason == 1)
			msgHash = 0x5AAF0082u;
		else if (reason == 2)
			msgHash = 0x10601D30u;
		else if (reason == 3)
			msgHash = 0xE1FE3C09u;
		else
			return 0;
		showRestrictionDialog(IDParam(msgHash));
	} else if (m_fileList != NULL) {
		int32_t count = m_fileList->GetGeneratedNum();
		for (int32_t i = 0; i < count; ++i) {
			ui::listview::ListPos pos = m_fileList->GetGeneratedPos(i);
			ui::ListItem *item = m_fileList->GetListItem(pos.m_segment, pos.m_cell);
			if (item != NULL) {
				intrusive_ptr<ui::filelist::Visualizer> vis =
					ui::filelist::GetVisualizer(item);
				if (vis.get() != NULL)
					static_cast<AppConfigVisualizer *>(vis.get())->updateEnabled(true);
			}
		}
	}
	return 0;
}

/* 0x8105bd66 */
void LocationSettingsPage::onCustomEvent(SceAppMgrAppEvent *event)
{
	if (m_fileList != NULL && event->eventId == 0x10000003u)
		startLoadList();
}

/* 0x8105bd7e */
void LocationSettingsPage::onLoadListFinished(int32_t result)
{
	if (m_waitDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_waitDialogId);
		m_waitDialogId = -1;
	}
	if (m_fileList == NULL)
		return;

	if (result != 0) {
		CommonGuiMessageDialogParam param(result);
		param.messageId = 0xC51AA4A4u; /* msg_error_occurred */
		SceCommonGuiDialog_20B141F1(&param);
	} else if (m_focusIndex >= 0) {
		m_fileList->SetFocus(0, m_focusIndex, (ui::ListView::FocusAlignType)0, NULL);
		m_focusIndex = -1;
	}
}

/* 0x8105beb6 */
void LocationSettingsPage::loadListCallback(int32_t result, void *userdata)
{
	LocationSettingsPage *self = static_cast<LocationSettingsPage *>(userdata);
	if (self != NULL)
		self->onLoadListFinished(result);
}

/* =========================================================================
 * LocationVisualizerFactory / LocationCellSource / LocationLoadListJob
 * ========================================================================= */

/* 0x8105bf38 */
intrusive_ptr<ui::filelist::Visualizer> LocationVisualizerFactory::createVisualizer(
	ui::Widget *parent, string titleId)
{
	ui::filelist::Visualizer *vis;
	if (titleId == string("@Main@"))
		vis = new LocationMainSwitchVisualizer(parent, m_plugin, titleId);
	else
		vis = new LocationAppVisualizer(parent, m_plugin, titleId);
	return intrusive_ptr<ui::filelist::Visualizer>(vis);
}

/* 0x8105a114 */
math::v4 LocationVisualizerFactory::getVisualSize()
{
	return math::v4(80.0f, 80.0f, 80.0f, 80.0f);
}

/* 0x8105c0fc */
bool LocationCellSource::IsInherit(const char *type) const
{
	if (type == kLocationCellSourceTypeName)
		return true;
	return AppConfigCellSource::IsInherit(type);
}

/* 0x8105c114 */
const char *LocationCellSource::GetTypeName() const
{
	return kLocationCellSourceTypeName;
}

const char *LocationCellSource::TypeName()
{
	return kLocationCellSourceTypeName;
}

/* 0x8105c120 */
LocationCellSource::LocationCellSource(Plugin *plugin)
	: AppConfigCellSource(common::SharedPtr<AppConfigVisualizerFactory>(
		new LocationVisualizerFactory(plugin)))
{
}

/* 0x8105c26a / 0x8105c286 */
LocationCellSource::~LocationCellSource()
{
}

/* 0x8105c2a6 */
void LocationCellSource::startLoad(AppConfigLoadListCallback cb, void *userdata)
{
	AppConfigCellSource::startLoad(cb, userdata);
}

/* 0x8105c2ae */
AppConfigLoadListJob *LocationCellSource::createLoadListJob()
{
	return new LocationLoadListJob(this);
}

/* 0x8105c2d8 */
int32_t LocationLoadListJob::Run()
{
	LocationSettingsContext::getInstance()->loadParentalConfig();

	uint32_t count = 0;
	int32_t ret = SceLibLocationPermission_35A05111(&count);
	if (ret != 0)
		return ret;

	m_titleIds.clear();
	m_titleIds.push_back(string("@Main@"));

	char buf[16];
	for (uint32_t i = 0; i < count; ++i) {
		sce_paf_snprintf(buf, sizeof(buf), "@Item@%d", i);
		m_titleIds.push_back(string(buf));
	}

	thread::Sleep(200);
	return 0;
}

/* =========================================================================
 * LocationSettingsContext (0x8105c500..0x8105c7b4)
 * ========================================================================= */

/* 0x8105c500 */
LocationSettingsContext::LocationSettingsContext()
	: AppConfigContextBase()
	, m_appInfoClient(NULL)
	, m_pageManager(NULL)
	, m_mainEnabled(false)
	, m_parentalAllowed(false)
	, m_globalAllowed(false)
	, m_appSettingAllowed(false)
	, m_is3GModel(false)
	, m_libLocPermModId(-1)
{
	m_appInfoClient = new AppInfoSClientG();
	m_appInfoClient->Initialize();
	m_pageManager = new AppConfigPageManager();
	int32_t status = 0;
	m_libLocPermModId = sceKernelLoadStartModule(
		"vs0:vsh/shell/liblocation_permission.suprx",
		0, NULL, 0, NULL, &status);
}

/* 0x8105c58e */
void LocationSettingsContext::createInstance()
{
	if (s_instance == NULL)
		s_instance = new LocationSettingsContext();
}

/* 0x8105c5bc */
LocationSettingsContext *LocationSettingsContext::getInstance()
{
	return static_cast<LocationSettingsContext *>(s_instance);
}

/* 0x8105c5c8 */
void LocationSettingsContext::loadParentalConfig()
{
	AppConfigContextBase::loadParentalConfig();

	int32_t val = 0;
	if (SceLibLocationPermission_3B8D755E(&val) != 0)
		val = 0;
	m_mainEnabled = (val == 1);

	if (SceLibLocationPermission_861AB52D(&val) != 0)
		val = 0;
	m_globalAllowed = (val == 1);

	if (SceLibLocationPermission_EAC9023C(&val) != 0)
		val = 0;
	m_appSettingAllowed = (val == 1);

	if (SceLibLocationPermission_810F3D2A(&val) != 0)
		val = 0;
	m_parentalAllowed = (val == 1);

	int32_t is3G = 0;
	if (sceTelephonyInternalIs3GModel(&is3G) != 0)
		is3G = 0;
	m_is3GModel = (is3G != 0);
}

/* 0x8105c682 */
int32_t LocationSettingsContext::getRestrictionReason() const
{
	if (!m_globalAllowed)
		return 1;
	if (!m_appSettingAllowed)
		return 2;
	if (!m_parentalAllowed)
		return 3;
	return 0;
}

/* 0x8105c69e */
bool LocationSettingsContext::isMainSwitchEnabled() const
{
	if (m_globalAllowed && m_appSettingAllowed && m_parentalAllowed)
		return m_mainEnabled;
	return false;
}

/* 0x8105c6b2 */
int32_t LocationSettingsContext::setMainSwitchEnabled(bool enabled)
{
	int32_t ret = SceLibLocationPermission_7899CA29(enabled ? 1 : 0);
	if (ret == 0)
		m_mainEnabled = enabled;
	return ret;
}

/* 0x8105c6cc */
bool LocationSettingsContext::is3GModel() const
{
	return m_is3GModel;
}

/* 0x8105c6d0 / 0x8105c740 */
LocationSettingsContext::~LocationSettingsContext()
{
	if (m_libLocPermModId >= 0) {
		int32_t status = 0;
		sceKernelStopUnloadModule(m_libLocPermModId, 0, NULL, 0, NULL, &status);
	}
	if (m_pageManager != NULL)
		delete m_pageManager;
	m_appInfoClient->Terminate();
	if (m_appInfoClient != NULL)
		delete m_appInfoClient;
}

/* =========================================================================
 * LocationAppVisualizer & Jobs (0x8105c824..0x8105d250)
 * ========================================================================= */

/* 0x8105c824 */
bool LocationAppVisualizer::IsInherit(const char *type) const
{
	if (type == kLocationAppVisualizerTypeName)
		return true;
	return AppConfigVisualizer::IsInherit(type);
}

/* 0x8105c83c */
const char *LocationAppVisualizer::GetTypeName() const
{
	return kLocationAppVisualizerTypeName;
}

const char *LocationAppVisualizer::TypeName()
{
	return kLocationAppVisualizerTypeName;
}

/* 0x8105c848 */
LocationAppVisualizer::LocationAppVisualizer(ui::Widget *parent, Plugin *plugin, string titleId)
	: AppConfigVisualizer(parent, plugin, titleId)
{
	CreateOrPopCacheItem((SceUInt32)(uintptr_t)kLocationAppVisualizerTypeName,
			     m_parentWidget,
			     IDParam(0xE80C8623u),
			     IDParam(0x63678FEEu)); /* list_item */
}

/* 0x8105c97c */
void LocationAppVisualizer::Start()
{
	m_restricted = true;
	ensureAppIconSimple(60.0f);
	ui::AppIconSimple *icon = getAppIconSimple();
	static_cast<ui::Widget *>(icon)->SetTexture(m_plugin->GetTexture(IDParam(0x1DDD0E08u))); /* tex_app_icon */
	initTitle(398.0f);
	bindCheckBox();
	findCheckBox()->SetCheck(false, -0.1f, false);
	enqueueInfoLoad();
	AppConfigVisualizer::Start();
}

/* 0x8105ca84 */
void LocationAppVisualizer::Stop()
{
	cleanupCommon();
	PushCacheItem((SceUInt32)(uintptr_t)kLocationAppVisualizerTypeName);
	DetachListItem();
}

/* 0x8105caa2 */
void LocationAppVisualizer::updateEnabled(bool animate)
{
	bool mainOn = LocationSettingsContext::getInstance()->isMainSwitchEnabled();
	m_enabled = mainOn;
	bool itemEnabled = (mainOn && !m_restricted);
	applyEnabledState(itemEnabled, animate);
}

/* 0x8105cad0 */
void LocationAppVisualizer::onInfoLoaded(int32_t result, const AppConfigItemData &data)
{
	if (result == 0) {
		m_restricted = data.restricted;
		m_value = data.value;
		setTitleText(data.titleName);
		if (m_restricted) {
			ui::AppIconSimple *icon = getAppIconSimple();
			static_cast<ui::Widget *>(icon)->SetTexture(m_plugin->GetTexture(IDParam(0x6F57E251u))); /* tex_parental_lock_icon */
		} else if (!data.iconPath.empty()) {
			enqueueIconLoad(data.iconPath);
		}
		findCheckBox()->SetCheck(m_value == 1, -0.1f, false);
	}
	AppConfigVisualizer::onInfoLoaded(result, data);
}

/* 0x8106017c */
void LocationAppVisualizer::applyEnabledState(bool enabled, bool animate)
{
	setWidgetsEnabled(enabled, animate);
}

/* 0x8105cbee */
AppConfigInfoLoadJob *LocationAppVisualizer::createInfoLoadJob()
{
	return new LocationAppInfoLoadJob(this, m_titleId);
}

/* 0x8105cc92 */
AppConfigSaveJob *LocationAppVisualizer::createSaveJob()
{
	return new LocationAppSaveJob(this, m_titleId, m_value);
}

/* 0x8105cd3c */
void LocationAppVisualizer::onCheckBoxChanged(bool checked)
{
	m_value = checked ? 1 : 0;
	enqueueSave();
}

/* 0x8105cd52 */
int32_t LocationAppInfoLoadJob::Run()
{
	LocationPermissionAppInfo info;
	sce_paf_memset(&info, 0, sizeof(info));

	uint32_t idx = parseLocationItemIndex(m_data.titleId);
	int32_t ret = sceLocationPermissionGetInfo(idx, &info);
	if (ret != 0)
		return ret;
	if (IsCanceled())
		return 0;

	string titleId(info.titleId);
	AppInfoSClientG client;
	client.Initialize();
	common::SharedPtr<LsdbIcon> icon(new LsdbIcon());
	ret = client.FindTitleIcon(&titleId, &icon, 0);
	if (ret != 0)
		return ret;
	if (IsCanceled())
		return 0;

	wstring titleW;
	common::Utf8ToUtf16(info.title, &titleW, 0);
	m_data.titleName = titleW;
	m_data.iconPath = info.iconPath;
	m_data.value = (info.status == 3) ? 1 : 0;
	m_data.restricted = LocationSettingsContext::getInstance()->isParentalRestricted(
		titleId, icon->parentalLockLv);
	return 0;
}

/* 0x8105d1e4 */
int32_t LocationAppSaveJob::Run()
{
	uint32_t idx = parseLocationItemIndex(m_data.titleId);
	int32_t status = (m_data.value == 1) ? 3 : 2;
	return SceLibLocationPermission_6ACFB882(idx, status);
}

/* =========================================================================
 * LocationMainSwitchVisualizer (0x8105d250..0x8105d7c2)
 * ========================================================================= */

/* 0x8105d250 */
bool LocationMainSwitchVisualizer::IsInherit(const char *type) const
{
	if (type == kLocationMainSwitchVisualizerTypeName)
		return true;
	return AppConfigVisualizer::IsInherit(type);
}

/* 0x8105d268 */
const char *LocationMainSwitchVisualizer::GetTypeName() const
{
	return kLocationMainSwitchVisualizerTypeName;
}

const char *LocationMainSwitchVisualizer::TypeName()
{
	return kLocationMainSwitchVisualizerTypeName;
}

/* 0x8105d274 */
LocationMainSwitchVisualizer::LocationMainSwitchVisualizer(ui::Widget *parent,
							   Plugin *plugin,
							   string titleId)
	: AppConfigVisualizer(parent, plugin, titleId)
{
	CreateOrPopCacheItem((SceUInt32)(uintptr_t)kLocationMainSwitchVisualizerTypeName,
			     m_parentWidget,
			     IDParam(0xAF37FB60u),
			     IDParam(0x63678FEEu)); /* list_item */
}

/* 0x8105d3a8 */
void LocationMainSwitchVisualizer::Start()
{
	ui::Plane *iconPlane = findIconPlane();
	iconPlane->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	iconPlane->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);

	Plugin *mainPlugin = Plugin::Find("system_settings_main");
	static_cast<ui::Widget *>(iconPlane)->SetTexture(mainPlugin->GetTexture(IDParam(0x68ECC7C3u))); /* tex_spanner */

	initTitle(399.0f);
	setTitleText(wstring(m_plugin->GetString(IDParam(0x1FC673C7u)))); /* msg_use_location_data */
	bindCheckBox();

	bool checked = LocationSettingsContext::getInstance()->isMainSwitchEnabled();
	findCheckBox()->SetCheck(checked, -0.1f, false);

	uint32_t infoMsgHash = LocationSettingsContext::getInstance()->is3GModel()
		? 0x28FF34C4u  /* msg_location_data_info */
		: 0x8F688CC6u; /* msg_location_data_info_wifi */
	setHintText(wstring(m_plugin->GetString(IDParam(infoMsgHash))));

	AppConfigVisualizer::Start();
}

/* 0x8105d666 */
void LocationMainSwitchVisualizer::Stop()
{
	cleanupCommon();
	PushCacheItem((SceUInt32)(uintptr_t)kLocationMainSwitchVisualizerTypeName);
	DetachListItem();
}

/* 0x8105d684 */
void LocationMainSwitchVisualizer::onCheckBoxChanged(bool checked)
{
	string value(checked ? "1" : "0");
	if (checked && LocationSettingsContext::getInstance()->getRestrictionReason() != 0) {
		value = "-1";
		findCheckBox()->SetCheck(false, -0.1f, false);
	} else {
		LocationSettingsContext::getInstance()->setMainSwitchEnabled(checked);
	}

	AppConfigPageManager *mgr = LocationSettingsContext::getInstance()->getPageManager();
	AppConfigPageBase *page = mgr->findPage(string("location_settings"));
	if (page != NULL)
		page->onPress("main_switch", value.c_str(), GetListItem());
}
