/*
 * SceSettings psn_settings_plugin — Twitter settings & delete account pages
 * (0x81082530..0x8108474c CEX).
 */
#include "psn_settings_internal.h"
#include "../common/app_config_common.h"
#include "../common/appinfo_ipc_client.h"
#include <vsh/app/shell/src/livespace_db/appinfo_sclient_g.h>
#include <common/char_encoding.h>

extern "C" {
void SceSystemSettingsCore_51A8F9FA_SetStr(const char *path, const char *val);
void *SceSystemSettingsCore_51A8F9FA(void);
}

namespace {

static const char kTwitterCellSourceType[] = "twitter_config_cell_source";
static const char kTwitterAppVisualizerType[] = "twitter_config_application_visualizer";
static const char kTwitterDeleteVisualizerType[] = "twitter_config_deletion_visualizer";

static const PsnInitStepFn kTwitterInitSteps[2] = {
	psnAccountManagerInitSession,
	psnAccountManagerFetchTwitterAuth,
};

/* 0x812822c0: TwitterSettingsContext */
class TwitterSettingsContext : public AppConfigContextBase {
public:
	TwitterSettingsContext();
	virtual ~TwitterSettingsContext();
	virtual void loadParentalConfig();

	static void createInstance();
	static TwitterSettingsContext *getInstance()
	{
		return static_cast<TwitterSettingsContext *>(AppConfigContextBase::getInstance());
	}

	bool isTwitterRestricted();
	bool getNeedReload() const;
	void setNeedReload(bool need);

	AppInfoSClientG *m_appInfoClient;
	bool m_needReload;
};

bool TwitterSettingsContext::getNeedReload() const
{
	return m_needReload;
}

void TwitterSettingsContext::setNeedReload(bool need)
{
	m_needReload = need;
}

TwitterSettingsContext::TwitterSettingsContext()
	: AppConfigContextBase(),
	  m_appInfoClient(NULL),
	  m_needReload(false)
{
	m_appInfoClient = new AppInfoSClientG();
	if (m_appInfoClient != NULL)
		m_appInfoClient->Initialize();
}

TwitterSettingsContext::~TwitterSettingsContext()
{
	if (m_appInfoClient != NULL) {
		m_appInfoClient->Terminate();
		delete m_appInfoClient;
		m_appInfoClient = NULL;
	}
}

void TwitterSettingsContext::loadParentalConfig()
{
	AppConfigContextBase::loadParentalConfig();
}

void TwitterSettingsContext::createInstance()
{
	if (AppConfigContextBase::s_instance == NULL)
		AppConfigContextBase::s_instance = new TwitterSettingsContext();
}

bool TwitterSettingsContext::isTwitterRestricted()
{
	return (!psnAccountManagerIsMasterAccount() && psnAccountManagerIsTwitterRestricted());
}

/* 0x812822d4: TwitterAppInfoLoadJob */
class TwitterAppInfoLoadJob : public AppConfigInfoLoadJob {
public:
	TwitterAppInfoLoadJob(AppConfigVisualizer *visualizer, paf::string titleId);
	virtual ~TwitterAppInfoLoadJob() {}
	virtual SceInt32 Run();
};

TwitterAppInfoLoadJob::TwitterAppInfoLoadJob(AppConfigVisualizer *visualizer, paf::string titleId)
	: AppConfigInfoLoadJob(visualizer, paf::string(titleId))
{
}

SceInt32 TwitterAppInfoLoadJob::Run()
{
	paf::string titleId = m_data.titleId;
	AppInfoSClientG client;
	client.Initialize();

	paf::common::SharedPtr<LsdbIcon> icon(new LsdbIcon());
	LsdbValue val;
	SceInt32 ret = client.FindTitleIcon(&titleId, &icon, false);
	if (ret != 0)
		return ret;
	if (IsCanceled())
		return 0;

	ret = client.GetAppInfoValue(&titleId, 0x5142196Bu, &val);
	if (ret != 0)
		return ret;
	if (IsCanceled())
		return 0;

	SceInt32 enabled = 0;
	if (val.type == 0)
		enabled = ((val.integer & 0x80) != 0) ? 1 : 0;
	TwitterSettingsContext *ctx = TwitterSettingsContext::getInstance();
	if (ctx != NULL && ctx->isTwitterRestricted())
		enabled = 0;

	paf::wstring titleName;
	paf::common::Utf8ToUtf16(icon->title, &titleName, 0);
	m_data.titleName = titleName;
	m_data.iconPath = icon->iconPath;
	m_data.value = enabled;
	m_data.restricted = (ctx != NULL) ? ctx->isParentalRestricted(titleId, icon->parentalLockLv) : false;
	return ret;
}

/* 0x812822f0: TwitterAppSaveJob */
class TwitterAppSaveJob : public AppConfigSaveJob {
public:
	TwitterAppSaveJob(AppConfigVisualizer *visualizer, paf::string titleId, SceInt32 value);
	virtual ~TwitterAppSaveJob() {}
	virtual SceInt32 Run();
};

TwitterAppSaveJob::TwitterAppSaveJob(AppConfigVisualizer *visualizer, paf::string titleId, SceInt32 value)
	: AppConfigSaveJob(visualizer, paf::string(titleId), value)
{
}

SceInt32 TwitterAppSaveJob::Run()
{
	paf::string titleId = m_data.titleId;
	LsdbValue val;
	val.type = 0;
	val.integer = (m_data.value == 1) ? 0x80 : 0;
	return appInfoIpcSetAppInfoValue(&titleId, 0x5142196Bu, &val, 0x80);
}

/* 0x8128230c: TwitterAppVisualizer */
class TwitterAppVisualizer : public AppConfigVisualizer {
public:
	TwitterAppVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin, const paf::string &titleId);
	virtual ~TwitterAppVisualizer() {}
	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Start();
	virtual void Stop();
	virtual AppConfigInfoLoadJob *createInfoLoadJob();
	virtual AppConfigSaveJob *createSaveJob();
	virtual void onCheckBoxChanged(bool checked);
};

TwitterAppVisualizer::TwitterAppVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin, const paf::string &titleId)
	: AppConfigVisualizer(parent, plugin, titleId)
{
	paf::IDParam tmplId(0xAE6947C0u);
	paf::IDParam itemId(0x63678FEEu);
	CreateOrPopCacheItem(reinterpret_cast<SceUInt32>(kTwitterAppVisualizerType), m_parentWidget, tmplId, itemId);
}

bool TwitterAppVisualizer::IsInherit(const char *type) const
{
	if (type == kTwitterAppVisualizerType)
		return true;
	return AppConfigVisualizer::IsInherit(type);
}

const char *TwitterAppVisualizer::GetTypeName() const
{
	return kTwitterAppVisualizerType;
}

void TwitterAppVisualizer::Start()
{
	m_restricted = true;
	ensureAppIconSimple(60.0f);
	paf::ui::AppIconSimple *icon = getAppIconSimple();
	if (icon != NULL && m_plugin != NULL) {
		paf::IDParam texId(0x1DDD0E08u);
		paf::intrusive_ptr<paf::graph::Surface> tex = m_plugin->GetTexture(texId);
		icon->SetTexture(tex, 0, 0);
	}
	initTitle(452.0f);
	bindCheckBox();
	paf::ui::CheckBox *cb = findCheckBox();
	if (cb != NULL)
		cb->SetCheck(false, -0.1f, false);
	enqueueInfoLoad();
	AppConfigVisualizer::Start();
}

void TwitterAppVisualizer::Stop()
{
	cleanupCommon();
	PushCacheItem(reinterpret_cast<SceUInt32>(kTwitterAppVisualizerType));
	AppConfigVisualizer::Stop();
}

AppConfigInfoLoadJob *TwitterAppVisualizer::createInfoLoadJob()
{
	return new TwitterAppInfoLoadJob(this, paf::string(m_titleId));
}

AppConfigSaveJob *TwitterAppVisualizer::createSaveJob()
{
	return new TwitterAppSaveJob(this, paf::string(m_titleId), m_value);
}

void TwitterAppVisualizer::onCheckBoxChanged(bool checked)
{
	paf::string val = checked ? "1" : "0";
	TwitterSettingsContext *ctx = TwitterSettingsContext::getInstance();
	if (checked && ctx != NULL && ctx->isTwitterRestricted()) {
		val = "-1";
		paf::ui::CheckBox *cb = findCheckBox();
		if (cb != NULL)
			cb->SetCheck(false, -0.1f, false);
	} else {
		m_value = checked ? 1 : 0;
		enqueueSave();
	}
	psnPageManagerOnPress("item", val.c_str(), GetListItem());
}

/* 0x81282370: TwitterDeleteVisualizer */
class TwitterDeleteVisualizer : public AppConfigVisualizer {
public:
	TwitterDeleteVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin, const paf::string &titleId);
	virtual ~TwitterDeleteVisualizer() {}
	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Start();
	virtual void Stop();
	virtual void onButtonPressed();
};

TwitterDeleteVisualizer::TwitterDeleteVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin, const paf::string &titleId)
	: AppConfigVisualizer(parent, plugin, titleId)
{
	paf::IDParam tmplId(0x56E70871u);
	paf::IDParam itemId(0x63678FEEu);
	CreateOrPopCacheItem(reinterpret_cast<SceUInt32>(kTwitterDeleteVisualizerType), m_parentWidget, tmplId, itemId);
}

bool TwitterDeleteVisualizer::IsInherit(const char *type) const
{
	if (type == kTwitterDeleteVisualizerType)
		return true;
	return AppConfigVisualizer::IsInherit(type);
}

const char *TwitterDeleteVisualizer::GetTypeName() const
{
	return kTwitterDeleteVisualizerType;
}

void TwitterDeleteVisualizer::Start()
{
	paf::ui::Plane *plane = findIconPlane();
	if (plane != NULL) {
		plane->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
		paf::math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
		plane->SetColor(white, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
		if (mainPlugin != NULL) {
			paf::IDParam texId(0x68ECC7C3u);
			paf::intrusive_ptr<paf::graph::Surface> tex = mainPlugin->GetTexture(texId);
			plane->SetTexture(tex, 0, 0);
		}
	}
	initTitle(462.0f);
	if (m_plugin != NULL) {
		paf::IDParam msgId(0xAC7ED046u);
		const wchar_t *text = m_plugin->GetString(msgId);
		paf::wstring title(text != NULL ? text : L"");
		setTitleText(title);
	}
	bindButton();
	AppConfigVisualizer::Start();
}

void TwitterDeleteVisualizer::Stop()
{
	cleanupCommon();
	PushCacheItem(reinterpret_cast<SceUInt32>(kTwitterDeleteVisualizerType));
	AppConfigVisualizer::Stop();
}

void TwitterDeleteVisualizer::onButtonPressed()
{
	psnPageManagerOnPress("deletion", "", GetListItem());
}

/* 0x81282244: TwitterVisualizerFactory */
class TwitterVisualizerFactory : public AppConfigVisualizerFactory {
public:
	explicit TwitterVisualizerFactory(paf::Plugin *plugin);
	virtual ~TwitterVisualizerFactory() {}
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> createVisualizer(
		paf::ui::Widget *parent, paf::string titleId);
	virtual paf::math::v4 getVisualSize();
};

TwitterVisualizerFactory::TwitterVisualizerFactory(paf::Plugin *plugin)
	: AppConfigVisualizerFactory(plugin)
{
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> TwitterVisualizerFactory::createVisualizer(
	paf::ui::Widget *parent, paf::string titleId)
{
	paf::ui::filelist::Visualizer *vis = NULL;
	if (paf::string(titleId) == paf::string("@Delete@"))
		vis = new TwitterDeleteVisualizer(parent, m_plugin, paf::string(titleId));
	else
		vis = new TwitterAppVisualizer(parent, m_plugin, paf::string(titleId));
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis);
}

paf::math::v4 TwitterVisualizerFactory::getVisualSize()
{
	return paf::math::v4(960.0f, 84.0f, 0.0f, 0.0f);
}

/* 0x8128225c: TwitterLoadListJob */
class TwitterLoadListJob : public AppConfigLoadListJob {
public:
	explicit TwitterLoadListJob(AppConfigCellSource *source);
	virtual ~TwitterLoadListJob() {}
	virtual SceInt32 Run();
};

TwitterLoadListJob::TwitterLoadListJob(AppConfigCellSource *source)
	: AppConfigLoadListJob(source)
{
}

SceInt32 TwitterLoadListJob::Run()
{
	TwitterSettingsContext *ctx = TwitterSettingsContext::getInstance();
	if (ctx != NULL)
		ctx->loadParentalConfig();

	AppInfoSClientG client;
	LsdbQueryCondition cond;
	cond.key = 0x5142196Bu;
	cond.op = 3;
	cond.mask = 0x60;
	LsdbValue val;
	val.type = 0;
	val.integer = 0x60;
	cond.values.push_back(val);

	paf::vector<paf::string> titleIds;
	client.Initialize();
	SceInt32 ret = client.FindTitles(&cond, &titleIds, 0);
	if (ret != 0)
		return ret;

	m_titleIds.clear();
	for (SceUInt32 i = 0; i < titleIds.size(); ++i)
		m_titleIds.push_back(titleIds[i]);
	m_titleIds.push_back(paf::string("@Delete@"));
	paf::thread::Sleep(200);
	return ret;
}

/* 0x81282278: TwitterCellSource */
class TwitterCellSource : public AppConfigCellSource {
public:
	explicit TwitterCellSource(paf::Plugin *plugin);
	virtual ~TwitterCellSource();
	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual AppConfigLoadListJob *createLoadListJob();
};

TwitterCellSource::TwitterCellSource(paf::Plugin *plugin)
	: AppConfigCellSource(paf::common::SharedPtr<AppConfigVisualizerFactory>(
		new TwitterVisualizerFactory(plugin)))
{
}

TwitterCellSource::~TwitterCellSource()
{
}

bool TwitterCellSource::IsInherit(const char *type) const
{
	if (type == kTwitterCellSourceType)
		return true;
	return AppConfigCellSource::IsInherit(type);
}

const char *TwitterCellSource::GetTypeName() const
{
	return kTwitterCellSourceType;
}

AppConfigLoadListJob *TwitterCellSource::createLoadListJob()
{
	return new TwitterLoadListJob(this);
}

/* 0x812821cc: empty error callback for subaccount restriction */
class TwitterRestrictedDialogCallback : public PsnAsyncCallback {
public:
	virtual ~TwitterRestrictedDialogCallback() {}
	virtual void onComplete(SceInt32) {}
};

} /* anonymous namespace */

/* 0x8128217c: PsnTwitterPage */
class PsnTwitterPage : public PsnPageHandlerBase {
public:
	PsnTwitterPage();
	virtual ~PsnTwitterPage();
	virtual void onEnter(void);
	virtual void onLeave(void);
	virtual void onPageInit(void);
	virtual void onPreCreate(void);
	virtual void onBack(void);
	virtual void onPageClose(void);
	virtual void onPostCreate(const char *elementId, paf::ui::Widget *w);
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *w);
	virtual void onPostEvent(void);

	void startLoadIfReady(void);
	void onListLoaded(SceInt32 result);
	static void onListLoadedStatic(SceInt32 result, void *userdata);

	paf::ui::FileList *m_fileList;
	SceInt32 m_focusIdx;
};

PsnTwitterPage::PsnTwitterPage()
	: m_fileList(NULL),
	  m_focusIdx(-1)
{
}

PsnTwitterPage::~PsnTwitterPage()
{
}

void PsnTwitterPage::onEnter(void)
{
	TwitterSettingsContext::createInstance();
}

void PsnTwitterPage::onLeave(void)
{
	AppConfigContextBase::destroyInstance();
}

void PsnTwitterPage::onPageInit(void)
{
	m_fileList = NULL;
	m_focusIdx = -1;
	TwitterSettingsContext *ctx = TwitterSettingsContext::getInstance();
	if (ctx != NULL)
		ctx->setNeedReload(false);
	psnPageInitSteps(this, kTwitterInitSteps, 2);
}

void PsnTwitterPage::startLoadIfReady(void)
{
	if (!isInitialized() || m_fileList == NULL)
		return;
	TwitterSettingsContext *ctx = TwitterSettingsContext::getInstance();
	if (ctx == NULL || !ctx->getNeedReload())
		return;
	ctx->setNeedReload(false);
	paf::intrusive_ptr<paf::ui::filelist::SegmentSource> segSrc(m_fileList->m_segment_source);
	if (segSrc.get() != NULL) {
		paf::intrusive_ptr<paf::ui::filelist::CellSource> cellSrc = segSrc->GetCellSource(0, 0);
		if (cellSrc.get() != NULL) {
			AppConfigCellSource *appCell = static_cast<AppConfigCellSource *>(cellSrc.get());
			appCell->startLoad(&PsnTwitterPage::onListLoadedStatic, this);
		}
	}
	psnOpenBusyDialog();
}

void PsnTwitterPage::onPreCreate(void)
{
	m_focusIdx = 0;
	TwitterSettingsContext *ctx = TwitterSettingsContext::getInstance();
	if (ctx != NULL)
		ctx->setNeedReload(true);
	startLoadIfReady();
}

void PsnTwitterPage::onBack(void)
{
	startLoadIfReady();
}

void PsnTwitterPage::onPageClose(void)
{
	if (m_fileList != NULL) {
		paf::intrusive_ptr<paf::ui::filelist::SegmentSource> segSrc(m_fileList->m_segment_source);
		if (segSrc.get() != NULL) {
			paf::intrusive_ptr<paf::ui::filelist::CellSource> cellSrc = segSrc->GetCellSource(0, 0);
			if (cellSrc.get() != NULL) {
				AppConfigCellSource *appCell = static_cast<AppConfigCellSource *>(cellSrc.get());
				appCell->cancelLoad();
			}
		}
		m_fileList = NULL;
		psnCloseBusyDialog();
	}
}

void PsnTwitterPage::onPostCreate(const char *elementId, paf::ui::Widget *w)
{
	if (sce_paf_strcmp(elementId, "list") != 0 || w == NULL)
		return;

	paf::Plugin *plugin = psnGetPlugin();
	if (plugin != NULL) {
		paf::Plugin::TemplateOpenParam openParam;
		paf::IDParam tmplId(0xDF6AE57Du);
		plugin->TemplateOpen(w, tmplId, openParam);
	}
	paf::IDParam listId(0x38B62BE4u);
	paf::ui::Widget *child = w->FindChild(listId, 0);
	if (child != NULL && child->IsInherit(paf::ui::FileList::TypeName()))
		m_fileList = static_cast<paf::ui::FileList *>(child);
	else
		m_fileList = NULL;

	if (m_fileList != NULL) {
		filelist::BasicSegmentSource *segSrc = new filelist::BasicSegmentSource();
		m_fileList->SetSegmentSource(paf::intrusive_ptr<paf::ui::filelist::SegmentSource>(segSrc));
		paf::intrusive_ptr<paf::ui::filelist::CellSource> cellSrc(new TwitterCellSource(plugin));
		paf::ui::filelist::SegmentListAccessor::OptionParam opt(
			static_cast<paf::ui::ListView::LayoutType>(0), NULL, false, true);
		segSrc->InsertSegment(0, cellSrc, opt);
	}
}

SceInt32 PsnTwitterPage::onPress(const char *elementId, const char *value, paf::ui::Widget *)
{
	if (sce_paf_strcmp(elementId, "item") == 0) {
		if (value != NULL && sce_paf_strcmp(value, "-1") == 0) {
			TwitterSettingsContext *ctx = TwitterSettingsContext::getInstance();
			if (ctx != NULL && ctx->isTwitterRestricted()) {
				psnShowErrorDialog(PSN_ERR_SUBACCOUNT_DENIED, new TwitterRestrictedDialogCallback());
				return static_cast<SceInt32>(0x8010084Cu);
			}
		}
	} else if (sce_paf_strcmp(elementId, "deletion") == 0) {
		psnOpenSubPage(this, "twitter_delete_account", 0);
	}
	return 0;
}

void PsnTwitterPage::onPostEvent(void)
{
	TwitterSettingsContext *ctx = TwitterSettingsContext::getInstance();
	if (ctx != NULL)
		ctx->setNeedReload(true);
	startLoadIfReady();
}

void PsnTwitterPage::onListLoaded(SceInt32 result)
{
	psnCloseBusyDialog();
	if (m_fileList == NULL)
		return;
	if (result != 0) {
		CommonGuiMessageDialogParam param(result);
		param.messageId = 0xC51AA4A4u;
		SceCommonGuiDialog_20B141F1(&param);
	} else if (m_focusIdx >= 0) {
		m_fileList->SetFocus(0, m_focusIdx, static_cast<paf::ui::ListView::FocusAlignType>(0), NULL);
		m_focusIdx = -1;
	}
}

void PsnTwitterPage::onListLoadedStatic(SceInt32 result, void *userdata)
{
	PsnTwitterPage *self = static_cast<PsnTwitterPage *>(userdata);
	if (self != NULL)
		self->onListLoaded(result);
}

/* 0x812821e0: PsnTwitterDeletePage */
class PsnTwitterDeletePage : public PsnPageHandlerBase {
public:
	PsnTwitterDeletePage();
	virtual ~PsnTwitterDeletePage();
	virtual void onPostCreate(const char *elementId, paf::ui::Widget *w);
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *w);
	virtual void onPostEvent(void);

	void onDeleteComplete(SceInt32 result);
};

namespace {

class TwitterDeleteCallback : public PsnAsyncCallback {
public:
	explicit TwitterDeleteCallback(PsnTwitterDeletePage *page) : m_page(page) {}
	virtual ~TwitterDeleteCallback() {}
	virtual void onComplete(SceInt32 result)
	{
		if (m_page != NULL)
			m_page->onDeleteComplete(result);
	}
	PsnTwitterDeletePage *m_page;
};

} /* anonymous namespace */

PsnTwitterDeletePage::PsnTwitterDeletePage()
{
}

PsnTwitterDeletePage::~PsnTwitterDeletePage()
{
}

void PsnTwitterDeletePage::onPostCreate(const char *elementId, paf::ui::Widget *w)
{
	if (w == NULL)
		return;
	if (sce_paf_strcmp(elementId, "twitter_delete_account_desc") == 0) {
		psnSetStaticText(this, w, 0xE8B4E3BCu, 0);
	} else if (sce_paf_strcmp(elementId, "cancel") == 0) {
		paf::Plugin *plugin = psnGetPlugin();
		if (plugin != NULL) {
			paf::IDParam msgId(0xADCD9ADFu);
			const wchar_t *text = plugin->GetString(msgId);
			paf::wstring label(text != NULL ? text : L"");
			w->SetString(label);
		}
		psnSetButtonSound(w, 0xC17D7980u);
	} else if (sce_paf_strcmp(elementId, "delete") == 0) {
		paf::Plugin *plugin = psnGetPlugin();
		if (plugin != NULL) {
			paf::IDParam msgId(0xF1811D32u);
			const wchar_t *text = plugin->GetString(msgId);
			paf::wstring label(text != NULL ? text : L"");
			w->SetString(label);
		}
		psnSetButtonSound(w, 0x20413274u);
	}
}

SceInt32 PsnTwitterDeletePage::onPress(const char *elementId, const char *, paf::ui::Widget *)
{
	if (sce_paf_strcmp(elementId, "delete") != 0)
		return 0;
	psnOpenBusyDialog();
	psnAccountManagerDeleteTwitterAccount(new TwitterDeleteCallback(this));
	return static_cast<SceInt32>(0x8010084Cu);
}

void PsnTwitterDeletePage::onPostEvent(void)
{
	TwitterSettingsContext *ctx = TwitterSettingsContext::getInstance();
	if (ctx != NULL)
		ctx->setNeedReload(true);
}

void PsnTwitterDeletePage::onDeleteComplete(SceInt32 result)
{
	psnCloseBusyDialog();
	if (result == 0) {
		TwitterSettingsContext *ctx = TwitterSettingsContext::getInstance();
		if (ctx != NULL)
			psnClearTwitterAppData();
		psnPopPage(this);
	} else {
		psnShowErrorDialog(result, NULL);
	}
}

PsnPageHandlerBase *psnCreateTwitterPage(void)
{
	return new PsnTwitterPage();
}

PsnPageHandlerBase *psnCreateTwitterDeletePage(void)
{
	return new PsnTwitterDeletePage();
}

SceInt32 psnClearTwitterAppData(void)
{
	AppInfoSClientG client;
	LsdbQueryCondition cond;
	cond.key = 0x5142196Bu;
	cond.op = 3;
	cond.mask = 0xE0;
	LsdbValue val;
	val.type = 0;
	val.integer = 0xE0;
	cond.values.push_back(val);

	paf::vector<paf::string> titleIds;
	client.Initialize();
	SceInt32 ret = client.FindTitles(&cond, &titleIds, 0);
	if (ret != 0)
		return ret;

	for (SceUInt32 i = 0; i < titleIds.size(); ++i) {
		LsdbValue zeroVal;
		zeroVal.type = 0;
		zeroVal.integer = 0;
		appInfoIpcSetAppInfoValue(&titleIds[i], 0x5142196Bu, &zeroVal, 0x80);
	}
	return 0;
}
