/* SceSettings psn_settings_plugin — Twitter settings & delete account pages */
#include "psn_twitter_internal.h"

namespace {

static const PsnInitStepFn kTwitterInitSteps[2] = {
	psnAccountManagerInitSession,
	psnAccountManagerFetchTwitterAuth,
};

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

	void onDeleteDone(void);
};

namespace {

class TwitterDeleteCallback : public PsnAsyncCallback {
public:
	explicit TwitterDeleteCallback(PsnTwitterDeletePage *page) : m_page(page) {}
	virtual ~TwitterDeleteCallback() {}
	virtual void onComplete(SceInt32)
	{
		if (m_page != NULL)
			m_page->onDeleteDone();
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

void PsnTwitterDeletePage::onDeleteDone(void)
{
	psnCloseBusyDialog();
	psnForceSignin(this);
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
