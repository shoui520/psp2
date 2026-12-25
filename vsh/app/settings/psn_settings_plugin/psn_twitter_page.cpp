/* SceSettings psn_settings_plugin — Twitter settings & delete account pages */
#include "psn_twitter_internal.h"

namespace {

static const PsnInitStepFn kTwitterInitSteps[2] = {
	psnAccountManagerInitSession,
	psnAccountManagerFetchTwitterAuth,
};

class TwitterRestrictedDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32, SceInt32) {}
};

} /* anonymous namespace */

/* 0x8128217c: PsnTwitterPage */
class PsnTwitterPage : public PsnPageHandlerBase {
public:
	PsnTwitterPage();
	virtual ~PsnTwitterPage();
	virtual void onPageInit(void);
	virtual SceInt32 onPreCreate(void);
	virtual void onBack(void);
	virtual void onPageClose(void);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *w);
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

void psnTwitterInit(void)
{
	TwitterSettingsContext::createInstance();
}

void psnTwitterExit(void)
{
	AppConfigContextBase::destroyInstance();
}

void PsnTwitterPage::onPageInit(void)
{
	m_fileList = NULL;
	m_focusIdx = -1;
	TwitterSettingsContext::getInstance()->setNeedReload(false);
	initSteps(kTwitterInitSteps, 2);
}

void PsnTwitterPage::startLoadIfReady(void)
{
	if (!isInitialized() || m_fileList == NULL)
		return;
	if (!TwitterSettingsContext::getInstance()->getNeedReload())
		return;
	TwitterSettingsContext::getInstance()->setNeedReload(false);
	AppConfigCellSource *cellSource = static_cast<AppConfigCellSource *>(
		paf::intrusive_ptr<paf::ui::filelist::SegmentSource>(
			m_fileList->m_segment_source)->GetCellSource(0, 0).get());
	if (cellSource != NULL)
		cellSource->startLoad(&PsnTwitterPage::onListLoadedStatic, this);
	psnOpenBusyDialog();
}

SceInt32 PsnTwitterPage::onPreCreate(void)
{
	m_focusIdx = 0;
	TwitterSettingsContext::getInstance()->setNeedReload(true);
	startLoadIfReady();
	return 0;
}

void PsnTwitterPage::onBack(void)
{
	startLoadIfReady();
}

void PsnTwitterPage::onPageClose(void)
{
	if (m_fileList != NULL) {
		AppConfigCellSource *appCell = static_cast<AppConfigCellSource *>(
			paf::intrusive_ptr<paf::ui::filelist::SegmentSource>(m_fileList->m_segment_source)->GetCellSource(0, 0).get());
		if (appCell != NULL)
			appCell->cancelLoad();
		m_fileList = NULL;
		psnCloseBusyDialog();
	}
}

SceInt32 PsnTwitterPage::onPostCreate(const char *elementId, paf::ui::Widget *w)
{
	if (sce_paf_strcmp(elementId, "list") == 0) {
		g_psnPlugin->TemplateOpen(w, paf::IDParam(0xDF6AE57Du), /* template_twitter_list */
					  paf::Plugin::TemplateOpenParam());
		m_fileList = SETTINGS_WIDGET_CAST(paf::ui::FileList,
			w->FindChild(paf::IDParam(0x38B62BE4u), 0)); /* list */

		filelist::BasicSegmentSource *segmentSource = new filelist::BasicSegmentSource();
		m_fileList->SetSegmentSource(segmentSource);
		segmentSource->InsertSegment(0, new TwitterCellSource(g_psnPlugin),
			paf::ui::filelist::SegmentListAccessor::OptionParam(
				static_cast<paf::ui::ListView::LayoutType>(0), NULL, false, true));
	}
	return 0;
}

SceInt32 PsnTwitterPage::onPress(const char *elementId, const char *value, paf::ui::Widget *)
{
	if (sce_paf_strcmp(elementId, "item") == 0) {
		if (sce_paf_strcmp(value, "-1") == 0) {
			if (TwitterSettingsContext::getInstance()->isTwitterRestricted() == true) {
				psnShowErrorDialog(PSN_ERR_SUBACCOUNT_DENIED, new TwitterRestrictedDialogHandler());
				return static_cast<SceInt32>(0x8010084Cu);
			}
		}
	} else if (sce_paf_strcmp(elementId, "deletion") == 0) {
		openSubPage("psn_settings.xml", "twitter_delete_account");
	}
	return 0;
}

void PsnTwitterPage::onPostEvent(void)
{
	TwitterSettingsContext::getInstance()->setNeedReload(true);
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
	virtual void onPageInit(void) {}
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *w);
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *w);
	virtual void onPostEvent(void);

	void onDeleteDone(SceInt32 result);
};

PsnTwitterDeletePage::PsnTwitterDeletePage()
{
}

PsnTwitterDeletePage::~PsnTwitterDeletePage()
{
}

SceInt32 PsnTwitterDeletePage::onPostCreate(const char *elementId, paf::ui::Widget *w)
{
	if (sce_paf_strcmp(elementId, "twitter_delete_account_desc") == 0) {
		setStaticText(w, 0xE8B4E3BCu, 350.0f, false);
	} else if (sce_paf_strcmp(elementId, "cancel") == 0) {
		w->SetString(g_psnPlugin->GetString(paf::IDParam(0xADCD9ADFu)));
		psnSetButtonSound(w, 0xC17D7980u);
	} else if (sce_paf_strcmp(elementId, "delete") == 0) {
		w->SetString(g_psnPlugin->GetString(paf::IDParam(0xF1811D32u)));
		psnSetButtonSound(w, 0x20413274u);
	}
	return 0;
}

SceInt32 PsnTwitterDeletePage::onPress(const char *elementId, const char *, paf::ui::Widget *)
{
	if (sce_paf_strcmp(elementId, "delete") != 0)
		return 0;
	PsnAsyncCallback *cb = new PsnMemberCallback<PsnTwitterDeletePage>(this,
		&PsnTwitterDeletePage::onDeleteDone);
	psnOpenBusyDialog();
	psnAccountManagerDeleteTwitterAccount(cb);
	return static_cast<SceInt32>(0x8010084Cu);
}

void PsnTwitterDeletePage::onPostEvent(void)
{
	TwitterSettingsContext::getInstance()->setNeedReload(true);
}

void PsnTwitterDeletePage::onDeleteDone(SceInt32)
{
	psnCloseBusyDialog();
	backToMainPage();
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
	{
		LsdbValue value;
		value.integer = 0xE0;
		cond.values.push_back(value);
	}

	paf::vector<paf::string> titleIds;
	client.Initialize();
	SceInt32 ret = client.FindTitles(&cond, &titleIds, 0);
	if (ret != 0)
		return ret;

	for (paf::vector<paf::string>::iterator it = titleIds.begin(); it != titleIds.end(); ++it) {
		paf::string titleId(*it);
		LsdbValue value;
		appInfoIpcSetAppInfoValue(&titleId, 0x5142196Bu, &value, 0x80);
	}

	paf::string empty(NULL);
	SceSystemSettingsCore_51A8F9FA()->setString("/CONFIG/NP2/TWITTER/access_token", empty.c_str());
	SceSystemSettingsCore_51A8F9FA()->setString("/CONFIG/NP2/TWITTER/access_token_secret", empty.c_str());
	return 0;
}
