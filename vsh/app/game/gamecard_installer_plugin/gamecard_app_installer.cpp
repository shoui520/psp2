/*
 * SceGameCardInstallerPlugin: the pages that install an application from a game card.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/processmgr.h>
#include <kernel/iofilemgr.h>
#include <sceerror.h>
#include <std/new>
#include <std/string>
#include <thread/thread.h>
#include <common/shared_ptr.h>
#include <common/transition.h>
#include <widget/core/handler.h>
#include <widget/w_check_box.h>
#include <widget/w_file_list.h>
#include <widget/w_list_item.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <widget/w_progress_bar.h>
#include <widget/w_dialog.h>
#include <common/char_encoding.h>
#include <timer/timer.h>
#include <plugin.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "../../shell/plugins.h"
#include "gamecard_installer_plugin.h"
#include "../../shell/src/livespace_db/lsdb_keys.h"
#include "../../common/src/filecopy/filecopy.h"
#include "gamecard_installer_jobs.h"
#include "appdata_dirname.h"

using namespace paf;

#define TIMER_POWER_TICK	(ui::Handler::CB_INTERVAL | 0x65)
#define TIMER_CARD_WATCH	(ui::Handler::CB_TIMEOUT | 0x66)
#define EVENT_PAGE_CLOSED	0x100002

#define TIMER_ID_POWER_TICK	0x65
#define TIMER_ID_CARD_WATCH	0x66

#define PAGE_ID_BG		0x9573096Eu
#define PAGE_ID_INSTALL		0x8E7551ECu
#define PAGE_PRIORITY_BG	43
#define PAGE_PRIORITY		42
#define WIDGET_ID_CANCEL	0x2D1E0809u
#define WIDGET_ID_LIST_BASE	0xA78E63D8u	/* what the list's template opens under */
#define WIDGET_ID_LIST		0x362F9710u
#define WIDGET_ID_PATCH_CHECK	0x85490300u	/* "install the patch too" */
#define WIDGET_ID_PATCH_LABEL	0x6B9B1E2Bu
#define TEMPLATE_ID_LIST	0x8FC1EE86u
#define TEMPLATE_ID_LIST_PATCH	0xBDCE4EBDu	/* the list with room for the patch check box */
#define EVENT_FOCUS		0x40001
#define EVENT_LIST_READY	0x100004
#define EVENT_LIST_SHOW		0x100008
#define EVENT_DECIDE		0x10000008
#define FADE_TIME		200.0f
#define STRING_ID_WAIT		0x632B6733u
#define STRING_ID_RESULT	0x9D6D3E2Au
#define STRING_ID_NO_MEMORY_CARD	0xF022D7C1u
#define STRING_ID_NO_SPACE	0x3BABF33Cu
#define STRING_ID_CARD_REMOVED	0x96F41016u
#define STRING_ID_ERROR		0xC51AA4A4u
#define DIALOG_PRIORITY		36

extern "C" {
int SceShell_548A3111(int event, void (*callback)(int, int, int, void *), void *arg);
int SceShell_F197032C(int event, void (*callback)(int, int, int, void *), void *arg);
int SceShell_6A6123E3(void);
}

#define WIDGET_ID_ITEM_BUTTON	"imgbtn_item_button"
#define WIDGET_ID_PROGRESS_ICON	0x2A35777Au
#define WIDGET_ID_PROGRESS_TITLE	0x34B37956u
#define WIDGET_ID_PROGRESS_TEXT	0xD0791765u
#define WIDGET_ID_PROGRESS_BAR	0x8EED7923u
#define WIDGET_ID_PROGRESS_BAR_TEXT	0xEAFA0A2Fu
#define TEXTURE_ID_DEFAULT_ICON	0x264C5084u
#define STRING_ID_INSTALLING	0x2A862367u
#define DIALOG_PART_BODY	4
#define DIALOG_PART_PROGRESS	18
#define PROGRESS_INTERVAL	300.0f

/* a child by its ID's hash, when it is of the type */
#define FIND_WIDGET_BY_HASH(parent, type, id)						\
	((parent)->FindChild(IDParam(id), 0) != NULL &&					\
	 (parent)->FindChild(IDParam(id), 0)->IsInherit(type::TypeName()) ?		\
	 (type *)(parent)->FindChild(IDParam(id), 0) : NULL)

static inline ui::Widget *FindWidget(ui::Widget *parent, const char *id)
{
	return parent->FindChild(IDParam(id), 0);
}

/* a UTF-8 string as the UTF-16 a widget takes */
static inline wstring ToWString(const string &text)
{
	wstring wtext;

	common::Utf8ToUtf16(text, &wtext, 8);
	return wtext;
}

/* held while the power button's callback looks at the install */
thread::RMutex g_gameCardInstallerCloseMutex("SceGameCardInstallerPsBtnLock", 0);

/* the progress dialog's pages: without a cancel button, and with one */
static const CommonGuiDialogPage s_progressPage = {{0x9AC337E5, 0x438C7285, 0x388D5CD6}};
static const CommonGuiDialogPage s_progressPageCancel = {{0xE3650494, 0x438C7285, 0xA0C5B14F}};

/* the progress dialog's parts */
static ui::Dialog::PartsList s_progressParts[] = {
	{24, IDParam(WIDGET_ID_PROGRESS_ICON)},
	{25, IDParam(WIDGET_ID_PROGRESS_TITLE)},
	{1, IDParam(WIDGET_ID_PROGRESS_TEXT)},
	{DIALOG_PART_PROGRESS, IDParam(WIDGET_ID_PROGRESS_BAR)},
	{19, IDParam(WIDGET_ID_PROGRESS_BAR_TEXT)},
	{0, IDParam()},
};

GameCardAppInstaller *GameCardAppInstaller::s_instance = NULL;

inline GameCardAppInstaller::GameCardAppInstaller(Plugin *plugin)
	: m_jobQueue(NULL),
	  m_titleId(static_cast<const char *>(NULL)),
	  m_plugin(plugin),
	  m_bgPage(NULL),
	  m_page(NULL),
	  m_dialogId(-1),
	  m_showResult(false),
	  m_hasPatch(false),
	  m_noSpaceCheck(false),
	  m_selectedItem(NULL),
	  m_cardState(-1),
	  m_selectable(false),
	  m_busy(false)
{
}

GameCardAppInstaller *GameCardAppInstaller::Create(Plugin *plugin)
{
	if (s_instance == NULL)
		s_instance = new GameCardAppInstaller(plugin);
	return s_instance;
}

GameCardAppInstaller::~GameCardAppInstaller()
{
}

void GameCardAppInstaller::KillPowerTickTimer()
{
	if (m_page != NULL) {
		if (m_page->m_map_t_listener.find(TIMER_POWER_TICK) !=
		    m_page->m_map_t_listener.end())
			m_page->KillTimer(TIMER_POWER_TICK);
	}
}

static inline bool addPowerCallback(void (*callback)(void *), void *arg)
{
	Plugin *powerManage = Plugin::Find("power_manage_plugin");

	if (powerManage != NULL) {
		ShellPluginInterface *iface =
			static_cast<ShellPluginInterface *>(powerManage->GetInterface(1));

		if (iface != NULL) {
			((void (*)(void (*)(void *), void *))
				 iface->func[POWER_MANAGE_PLUGIN_FUNC_ADD_CALLBACK])(callback, arg);
			return true;
		}
	}
	return false;
}

inline void GameCardAppInstaller::RemovePowerCallback()
{
	Plugin *powerManage = Plugin::Find("power_manage_plugin");

	if (powerManage != NULL) {
		ShellPluginInterface *iface =
			static_cast<ShellPluginInterface *>(powerManage->GetInterface(1));

		if (iface != NULL)
			((void (*)(void (*)(void *), void *))
				 iface->func[POWER_MANAGE_PLUGIN_FUNC_REMOVE_CALLBACK])(OnPowerEvent, this);
	}
}

inline void GameCardAppInstaller::CloseDialog()
{
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
}

void GameCardAppInstaller::Close(GameCardAppInstaller *self, bool notifyClosed)
{
	if (s_instance == NULL)
		return;

	s_instance->KillPowerTickTimer();
	s_instance->RemovePowerCallback();

	if (s_instance->m_jobQueue != NULL) {
		s_instance->m_jobQueue->CancelAllItems();
		s_instance->m_jobQueue = NULL;
	}
	s_instance->CloseDialog();
	if (s_instance->m_page != NULL) {
		if (s_instance->m_page->m_map_t_listener.find(TIMER_CARD_WATCH) !=
		    s_instance->m_page->m_map_t_listener.end())
			s_instance->m_page->KillTimer(TIMER_CARD_WATCH);
		if (notifyClosed)
			s_instance->m_page->AddEventListener(
				EVENT_PAGE_CLOSED, new ui::EventCBListener(OnPageClosed, self), true);
		ScePafCommon_B48C9BDC(0.0f, s_instance->m_page,
				      common::transition::Type_SlideFromBottom4, true, false);
		s_instance->m_page = NULL;
	}
	if (s_instance->m_bgPage != NULL) {
		ScePafCommon_B48C9BDC(0.0f, s_instance->m_bgPage,
				      common::transition::Type_SlideFromBottom4, true, false);
		s_instance->m_bgPage = NULL;
	}
}

void GameCardAppInstaller::Destroy()
{
	if (s_instance != NULL) {
		Close(s_instance, false);
		delete s_instance;
		s_instance = NULL;
	}
}

GameCardAppInstaller *GameCardAppInstaller::Get()
{
	return s_instance;
}

void GameCardAppInstaller::SetJobQueue(job::JobQueue *queue)
{
	m_jobQueue = queue;
}

void GameCardAppInstaller::Start()
{
	gameCardInstallerHold(GAMECARD_INSTALLER_HOLD_ALL);

	if (!addPowerCallback(OnPowerEvent, this)) {
		gameCardInstallerRelease(GAMECARD_INSTALLER_HOLD_ALL);
		Plugin::UnloadAsync("gamecard_installer_plugin", NULL, 0);
		return;
	}
	if (SceShell_548A3111(SHELL_MEDIA_EVENT_GAMECARD, OnMediaEvent, this) < 0) {
		RemovePowerCallback();
		gameCardInstallerRelease(GAMECARD_INSTALLER_HOLD_ALL);
		Plugin::UnloadAsync("gamecard_installer_plugin", NULL, 0);
		return;
	}

	m_cardState = SceShell_6A6123E3() != 0 ? GAMECARD_STATE_INSERTED : GAMECARD_STATE_REMOVED;

	common::SharedPtr<job::JobItem> item(
		new Job_AppInstInitialize(&m_hasPatch, &m_noSpaceCheck, &m_apps, OnInitialized, this));
	m_jobQueue->Enqueue(item);
}

void GameCardAppInstaller::ShowBusyDialog()
{
	CommonGuiLayoutDialogParam param;

	param.text = m_plugin->GetString(IDParam(STRING_ID_WAIT));
	param.priority = DIALOG_PRIORITY;
	param.layout = SceCommonGuiDialog_95087497;
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

void GameCardAppInstaller::Finish(bool installed)
{
	CloseDialog();
	ShowBusyDialog();

	g_gameCardInstallerCloseMutex.Lock();
	m_busy = true;
	g_gameCardInstallerCloseMutex.Unlock();
	m_selectable = false;

	SceShell_F197032C(SHELL_MEDIA_EVENT_GAMECARD, OnMediaEvent, this);
	m_jobQueue->CancelAllItems();

	bool checked = false;

	if (m_page != NULL) {
		if (m_page->m_map_t_listener.find(TIMER_CARD_WATCH) !=
		    m_page->m_map_t_listener.end())
			m_page->KillTimer(TIMER_CARD_WATCH);

		ui::CheckBox *check =
			static_cast<ui::CheckBox *>(m_page->FindChild(IDParam(0x85490300u), 0));

		checked = false;
		if (check != NULL)
			checked = check->IsChecked();
	}

	if (installed)
		m_showResult = !m_noSpaceCheck && checked;
	else
		m_showResult = false;

	common::SharedPtr<job::JobItem> item(new Job_AppInstFinalize(
		m_titleId.c_str(), checked, installed, m_showResult, OnFinalized, this));
	m_jobQueue->Enqueue(item);
}

/* the list's one segment: the cells, under a header that goes with them */
static inline void InsertListSegment(filelist::BasicSegmentSource *segments,
				     intrusive_ptr<ui::filelist::CellSource> cells)
{
	ui::filelist::SegmentListAccessor::OptionParam option;

	option.m_layout_type = ui::ListView::LAYOUT_TYPE_LIST;
	option.m_header = NULL;
	option.m_header_size = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	option.m_header_floating = false;
	option.m_header_disappearance = true;
	option.m_column_num = 0;
	option.m_min_size = math::v2(0.0f, 0.0f);
	option.m_joined = false;
	segments->InsertSegment(0, cells, option);
}

/* the page's widgets set up: the cancel button, the list of the card's applications and, with a
   patch on the card, the check box that installs it too (0x81000A36) */
void GameCardAppInstaller::SetupPage(ui::Widget *page, bool resumed)
{
	if (page == NULL)
		return;

	if (ui::Widget *cancel = page->FindChild(IDParam(WIDGET_ID_CANCEL), 0))
		cancel->AddEventListener(EVENT_DECIDE, new ui::EventCBListener(OnCancel, this), true);

	if (ui::Widget *listBase = page->FindChild(IDParam(WIDGET_ID_LIST_BASE), 0)) {
		IDParam templateId(TEMPLATE_ID_LIST);

		if (m_hasPatch)
			templateId.SetIDHash(TEMPLATE_ID_LIST_PATCH);
		m_plugin->TemplateOpen(listBase, templateId, Plugin::TemplateOpenParam());
	}

	intrusive_ptr<filelist::BasicSegmentSource> segments(new filelist::BasicSegmentSource());
	AppdataDirnameVisualizerParam param(m_plugin, m_jobQueue, OnCreateListItem, this, NULL, this);
	common::SharedPtr<AppdataDirnameVisualizerFactory> factory(
		new AppdataDirnameItemVisualizerFactory(param));
	intrusive_ptr<AppdataDirnameCellSource> cells(
		new AppdataDirnameCellSource(factory, string("gro0:appinst"), m_apps));

	InsertListSegment(segments.get(), cells.get());

	if (ui::FileList *list =
		    static_cast<ui::FileList *>(page->FindChild(IDParam(WIDGET_ID_LIST), 0))) {
		list->AddEventListener(EVENT_FOCUS, new ui::EventCBListener(OnFocus, this), false);
		list->AddEventListener(EVENT_LIST_READY, new ui::EventCBListener(OnListReady, this),
				       true);
		list->AddEventListener(EVENT_LIST_SHOW, new ui::EventCBListener(OnListShow, this),
				       false);
		list->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f));
		list->SetVerticalBarMargin(math::v4(6.0f, 24.0f, 9.0f, 0.0f));
		list->SetSegmentSource(intrusive_ptr<ui::filelist::SegmentSource>(segments.get()));
		list->Hide(0xff, NULL, NULL, 0.0f);
	}

	{
		ui::CheckBox *check =
			static_cast<ui::CheckBox *>(page->FindChild(IDParam(WIDGET_ID_PATCH_CHECK), 0));
		ui::Widget *label = page->FindChild(IDParam(WIDGET_ID_PATCH_LABEL), 0);

		if (check != NULL && label != NULL) {
			if (m_hasPatch) {
				check->Hide(0xff, NULL, NULL, 0.0f);
				check->SetCheck((resumed | m_noSpaceCheck) != 0, -0.1f, false);
				check->AddEventListener(EVENT_FOCUS, new ui::EventCBListener(OnFocus, this),
							false);
				check->Show(0xff, new Timer(FADE_TIME), NULL, 0.0f);
				label->Show(0xff, new Timer(FADE_TIME), NULL, 0.0f);
			} else {
				check->Hide(0xff, new Timer(FADE_TIME), NULL, 0.0f);
				label->Hide(0xff, new Timer(FADE_TIME), NULL, 0.0f);
			}
		}
	}

	page->SetTimeoutEvent(TIMER_ID_CARD_WATCH, 0.0f, OnCardWatch, this);
	m_selectable = true;
}

/* the page behind and the page opened, the page filled and slid in (0x810014A4) */
void GameCardAppInstaller::OpenPages(bool resumed)
{
	Plugin::PageOpenParam param;

	param.overwrite_draw_priority = PAGE_PRIORITY_BG;
	m_bgPage = m_plugin->PageOpen(IDParam(PAGE_ID_BG), param);
	param.overwrite_draw_priority = PAGE_PRIORITY;
	m_page = m_plugin->PageOpen(IDParam(PAGE_ID_INSTALL), param);
	if (m_page != NULL) {
		SetupPage(m_page, resumed);
		ScePafCommon_6CF3A3C8(0.0f, m_page, common::transition::Type_SlideFromBottom4, false,
				      false);
	}
}

/* the list is ready: topmenu's game hold and the power lock are let go (0x810015DA) */
void GameCardAppInstaller::OnListReady(SceInt32 type, ui::Handler *handler, ui::Event *event,
				       void *arg)
{
	if (arg != NULL)
		gameCardInstallerRelease(GAMECARD_INSTALLER_HOLD_POWER |
					 GAMECARD_INSTALLER_HOLD_TOPMENU_GAME);
}

/* the cancel button (0x810015E6) */
void GameCardAppInstaller::OnCancel(SceInt32 type, ui::Handler *handler, ui::Event *event, void *arg)
{
	GameCardAppInstaller *self = static_cast<GameCardAppInstaller *>(arg);

	if (self != NULL)
		self->Finish(true);
}

/* the dialog shown after the pages close: its button unloads the plugin */
class GameCardResultDialogHandler : public CommonGuiDialogHandler {
public:
	GameCardResultDialogHandler(GameCardAppInstaller *owner) : m_owner(owner)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(dialogId);
		if (m_owner != NULL) {
			m_owner->m_dialogId = -1;
			Plugin::UnloadAsync("gamecard_installer_plugin", NULL, 0);
		}
	}

	GameCardAppInstaller *m_owner;
};

void GameCardAppInstaller::ShowResultDialog(GameCardAppInstaller *owner)
{
	CommonGuiLayoutDialogParam param;

	param.text = m_plugin->GetString(IDParam(STRING_ID_RESULT));
	param.priority = DIALOG_PRIORITY;
	param.handler = new GameCardResultDialogHandler(owner);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* the page has slid out (0x8100176A) */
void GameCardAppInstaller::OnPageClosed(SceInt32 type, ui::Handler *handler, ui::Event *event,
					void *arg)
{
	GameCardAppInstaller *self = static_cast<GameCardAppInstaller *>(arg);

	gameCardInstallerRelease(GAMECARD_INSTALLER_HOLD_ALL);
	if (handler != NULL)
		handler->DeleteEventCallback(EVENT_PAGE_CLOSED, NULL, NULL);

	if (self != NULL) {
		bool showResult = self->m_showResult;

		self->m_plugin->PageCloseAll();
		if (showResult) {
			self->ShowResultDialog(self);
			return;
		}
	}
	Plugin::UnloadAsync("gamecard_installer_plugin", NULL, 0);
}

/* the console kept awake while the page works (0x81001940) */
void GameCardAppInstaller::StartPowerTickTimer()
{
	if (m_page != NULL) {
		if (m_page->m_map_t_listener.find(TIMER_POWER_TICK) ==
		    m_page->m_map_t_listener.end())
			m_page->SetIntervalEvent(TIMER_ID_POWER_TICK, 500.0f, OnPowerTick, NULL);
	}
}

/* an error dialog's button: the install ends, or the list is usable again */
class GameCardErrorDialogHandler : public CommonGuiDialogHandler {
public:
	GameCardErrorDialogHandler(GameCardAppInstaller *owner, bool finish)
		: m_owner(owner), m_finish(finish)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(dialogId);
		if (m_owner != NULL) {
			m_owner->m_dialogId = -1;
			if (m_finish)
				m_owner->Finish(false);
			else
				m_owner->m_selectable = true;
		}
	}

	GameCardAppInstaller *m_owner;
	bool m_finish;
};

/* an error shown: the plugin's own in its words, any other as the error dialog has it (0x810019DC) */
void GameCardAppInstaller::ShowError(SceInt32 error, SceUInt64 size, bool finish)
{
	wstring text;
	bool ownText = true;

	switch (error) {
	case GAMECARD_INSTALLER_ERROR_NO_MEMORY_CARD:
		text = m_plugin->GetString(IDParam(STRING_ID_NO_MEMORY_CARD));
		break;
	case GAMECARD_INSTALLER_ERROR_NO_SPACE: {
		wstring sizeText;

		shellSizeText(&sizeText, size);
		text = shellFormatText(m_plugin->GetString(IDParam(STRING_ID_NO_SPACE)),
				       sizeText.c_str());
		break;
	}
	case GAMECARD_INSTALLER_ERROR_CARD_REMOVED:
		text = m_plugin->GetString(IDParam(STRING_ID_CARD_REMOVED));
		m_cardState = GAMECARD_STATE_REMOVE_SHOWN;
		finish = true;
		break;
	default:
		text = m_plugin->GetString(IDParam(STRING_ID_ERROR));
		ownText = false;
		break;
	}

	if (!ownText) {
		CommonGuiMessageDialogParam param;

		param.resourcePlugin = m_plugin;
		param.type = error;
		param.priority = DIALOG_PRIORITY;
		param.handler = new GameCardErrorDialogHandler(this, finish);
		m_dialogId = SceCommonGuiDialog_20B141F1(&param);
	} else {
		CommonGuiLayoutDialogParam param;

		param.text = text;
		param.priority = DIALOG_PRIORITY;
		param.handler = new GameCardErrorDialogHandler(this, finish);
		m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	}
}

void GameCardAppInstaller::OnInitialized(int result, const char *titleId, bool resumed, void *arg)
{
	GameCardAppInstaller *self = static_cast<GameCardAppInstaller *>(arg);

	if (self == NULL)
		return;

	if (result >= 0) {
		self->m_titleId = string(titleId);
		self->OpenPages(resumed);
	} else {
		self->RemovePowerCallback();
		SceShell_F197032C(SHELL_MEDIA_EVENT_GAMECARD, OnMediaEvent, self);
		gameCardInstallerRelease(GAMECARD_INSTALLER_HOLD_ALL);
		Plugin::UnloadAsync("gamecard_installer_plugin", NULL, 0);
	}
}

void GameCardAppInstaller::OnFinalized(int result, void *arg)
{
	GameCardAppInstaller *self = static_cast<GameCardAppInstaller *>(arg);

	if (self != NULL) {
		self->CloseDialog();
		Close(self, true);
	}
}

/* an application's size is known: the install starts, or the error shows (0x81002D46) */
void GameCardAppInstaller::OnCalcSize(int result, SceInt64 size, void *arg)
{
	GameCardAppInstaller *self = static_cast<GameCardAppInstaller *>(arg);

	if (self == NULL)
		return;

	if (result >= 0) {
		self->StartInstall(size);
	} else {
		self->CloseDialog();
		self->KillPowerTickTimer();
		self->ShowError(result, size, result == (int)GAMECARD_INSTALLER_ERROR_CARD_REMOVED);
	}
}

/* the install job is done: the list is usable again, or the error shows (0x81002E9A) */
void GameCardAppInstaller::OnInstalled(int result, void *arg)
{
	GameCardAppInstaller *self = static_cast<GameCardAppInstaller *>(arg);

	if (self == NULL)
		return;

	self->CloseDialog();
	self->KillPowerTickTimer();

	g_gameCardInstallerCloseMutex.Lock();
	self->m_busy = false;
	g_gameCardInstallerCloseMutex.Unlock();

	if (result >= 0) {
		self->ResetList();
		self->m_selectable = true;
	} else {
		self->ShowError(result, 0, false);
	}
}

void GameCardAppInstaller::OnPowerTick(SceInt32 type, ui::Handler *handler, ui::Event *event,
				       void *arg)
{
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND |
			   SCE_KERNEL_POWER_TICK_DISABLE_OLED_OFF);
}

void GameCardAppInstaller::OnMediaEvent(int event, int unused1, int unused2, void *arg)
{
	GameCardAppInstaller *self = static_cast<GameCardAppInstaller *>(arg);

	if (event == SHELL_MEDIA_EVENT_GAMECARD && self != NULL)
		self->m_cardState = GAMECARD_STATE_REMOVED;
}

/* every frame: the card taken out while its applications are listed ends the install (0x81002F12) */
void GameCardAppInstaller::OnCardWatch(SceInt32 type, ui::Handler *handler, ui::Event *event,
				       void *arg)
{
	GameCardAppInstaller *self = static_cast<GameCardAppInstaller *>(arg);

	if (handler == NULL)
		return;

	if (self != NULL && self->m_cardState == GAMECARD_STATE_REMOVED && self->m_selectable) {
		self->ShowError(GAMECARD_INSTALLER_ERROR_CARD_REMOVED, 0, true);
		self->m_cardState = GAMECARD_STATE_REMOVE_SHOWN;
	}
	handler->SetTimeoutEvent(TIMER_ID_CARD_WATCH, 16.0f, OnCardWatch, self);
}

/* the list or the check box takes the focus: the cancel button's way back leads to it (0x81002F9C) */
void GameCardAppInstaller::OnFocus(SceInt32 type, ui::Handler *handler, ui::Event *event, void *arg)
{
	GameCardAppInstaller *self = static_cast<GameCardAppInstaller *>(arg);

	if (self != NULL) {
		if (self->m_page != NULL) {
			ui::Widget *cancel = self->m_page->FindChild(IDParam(WIDGET_ID_CANCEL), 0);

			if (cancel != NULL && handler != NULL)
				cancel->SetFocusDirectionWidget(3, static_cast<ui::Widget *>(handler));
		}
	}
}

void GameCardAppInstaller::OnListShow(SceInt32 type, ui::Handler *handler, ui::Event *event,
				      void *arg)
{
	if (handler != NULL)
		static_cast<ui::Widget *>(handler)->Show(0xff, NULL, NULL, 0.0f);
}

/* the power button: the install is given up, or impose told when it already is (0x8100308A) */
void GameCardAppInstaller::OnPowerEvent(void *arg)
{
	GameCardAppInstaller *self = static_cast<GameCardAppInstaller *>(arg);

	if (self != NULL) {
		g_gameCardInstallerCloseMutex.Lock();
		if (self->m_busy)
			gameCardInstallerNotifyImpose(self->m_plugin);
		else
			self->Finish(true);
		g_gameCardInstallerCloseMutex.Unlock();
	}
}

/* a list item is made: its button starts the install of its application (0x810017BC) */
void GameCardAppInstaller::OnCreateListItem(AppdataDirnameItemVisualizer *visualizer, void *arg)
{
	ui::Widget *item = visualizer->GetListItem();

	if (item != NULL) {
		ui::Widget *button = FindWidget(item, WIDGET_ID_ITEM_BUTTON);

		if (button != NULL) {
			ui::HandlerCB callback = OnItemDecide;

			button->AddEventListener(EVENT_DECIDE, new ui::EventCBListener(callback, arg), true);
			button->SetHitBox(1, math::v4(300.0f, 0.0f, 0.0f, 0.0f),
					  math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		}
	}
}

/* an application is chosen: what it takes is added up first (0x81001E60) */
void GameCardAppInstaller::OnItemDecide(SceInt32 type, ui::Handler *handler, ui::Event *event,
					void *arg)
{
	GameCardAppInstaller *self = static_cast<GameCardAppInstaller *>(arg);

	if (self == NULL)
		return;

	SceIoStat stat;

	self->m_selectable = false;

	int ret = sceIoGetstat("ux0:", &stat);

	if (ret == SCE_ERROR_ERRNO_ENODEV) {
		self->ShowError(GAMECARD_INSTALLER_ERROR_NO_MEMORY_CARD, 0, false);
	} else if (ret < 0) {
		self->ShowError(ret, 0, false);
	} else {
		self->StartPowerTickTimer();
		self->ShowBusyDialog();

		SceInt32 index = 0;
		string titleId;

		{
			intrusive_ptr<ui::filelist::Visualizer> visualizer = ui::filelist::GetVisualizer(
				ui::ListItem::GetListItem(static_cast<ui::Widget *>(handler)));
			AppdataDirnameItemVisualizer *appVisualizer =
				static_cast<AppdataDirnameItemVisualizer *>(visualizer.get());

			if (appVisualizer != NULL) {
				self->m_selectedItem = static_cast<ui::Widget *>(handler);
				titleId = appVisualizer->m_name.c_str();
				index = appVisualizer->m_info.index;
			}
		}

		common::SharedPtr<job::JobItem> item(
			new Job_CalcSize(titleId.c_str(), index, OnCalcSize, self));
		self->m_jobQueue->Enqueue(item);
	}
}

/* the progress dialog's icon, title and text set, each faded in anew (0x810020D0) */
void GameCardAppInstaller::SetProgressContents(SceInt32 dialogId, const char *title,
					       const intrusive_ptr<graph::Surface> &icon,
					       const IDParam &messageId)
{
	ui::Widget *body = SceCommonGuiDialog_8947FC23(dialogId, DIALOG_PART_BODY);

	if (body == NULL)
		return;

	if (ui::Plane *iconPlane = FIND_WIDGET_BY_HASH(body, ui::Plane, WIDGET_ID_PROGRESS_ICON)) {
		iconPlane->Hide(0xff, NULL, NULL, 0.0f);
		if (icon.get() != NULL)
			static_cast<ui::Widget *>(iconPlane)->SetTexture(icon);
		else
			static_cast<ui::Widget *>(iconPlane)->SetTexture(
				m_plugin->GetTexture(IDParam(TEXTURE_ID_DEFAULT_ICON)));
		iconPlane->Show(0xff, new Timer(FADE_TIME), NULL, 0.0f);
	}

	if (ui::Text *titleText = FIND_WIDGET_BY_HASH(body, ui::Text, WIDGET_ID_PROGRESS_TITLE)) {
		titleText->Hide(0xff, NULL, NULL, 0.0f);
		titleText->SetString(ToWString(title));
		titleText->Show(0xff, new Timer(FADE_TIME), NULL, 0.0f);
	}

	if (ui::Text *text = FIND_WIDGET_BY_HASH(body, ui::Text, WIDGET_ID_PROGRESS_TEXT)) {
		text->Hide(0xff, NULL, NULL, 0.0f);
		text->SetString(m_plugin->GetString(messageId));
		text->Show(0xff, new Timer(FADE_TIME), NULL, 0.0f);
	}
}

/* moves the progress dialog's bar as the install job gets on */
class GameCardProgressHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	GameCardProgressHandler(SceInt32 dialogId, SceInt64 total)
		: m_progress(0.0f), m_total(total), m_copied(0), m_wrote(0)
	{
		ui::ProgressBar *bar = static_cast<ui::ProgressBar *>(
			SceCommonGuiDialog_8947FC23(dialogId, DIALOG_PART_PROGRESS));

		if (bar != NULL)
			bar->SetMaxValue(100);
	}

	virtual void operator()(SceInt32 dialogId)
	{
		float progress = 0.0f;

		switch (gameCardInstallGetPhase()) {
		case GAMECARD_INSTALL_PHASE_COPY:
			if (m_total > 0) {
				SceInt64 wrote = fileCopyGetWroteSize();
				SceInt64 copied;

				if (wrote < 0) {
					/* a file is done with: the next one counts from 0 */
					m_copied += m_wrote;
					copied = m_copied;
					m_wrote = 0;
				} else {
					m_wrote = wrote;
					copied = m_copied + wrote;
				}
				progress = (float)copied / (float)m_total * 85.0f;
				if (progress > 90.0f)
					progress = 90.0f;
			}
			break;
		case GAMECARD_INSTALL_PHASE_COPIED:
			progress = 85.0f;
			break;
		case GAMECARD_INSTALL_PHASE_PROMOTE: {
			float promoted = 0.0f;

			if (gameCardInstallerPromoteResult(&promoted) == 0)
				progress = progress + (promoted / 10.0f + 90.0f);
			break;
		}
		case GAMECARD_INSTALL_PHASE_DONE:
			progress = 100.0f;
			break;
		}

		if (progress <= m_progress)
			return;

		ui::ProgressBar *bar = static_cast<ui::ProgressBar *>(
			SceCommonGuiDialog_8947FC23(dialogId, DIALOG_PART_PROGRESS));

		if (bar != NULL) {
			bar->SetValue(progress, true);
			m_progress = progress;
		}
		if (m_progress >= 100.0f)
			SceCommonGuiDialog_47BEE7F8(dialogId);
	}

	float m_progress;	/* +0x04 */
	SceInt64 m_total;	/* +0x08 */
	SceInt64 m_copied;	/* +0x10: what the files before this one took */
	SceInt64 m_wrote;	/* +0x18 */
};

/* the progress dialog opened in place of the one shown (0x810028F6) */
SceInt32 GameCardAppInstaller::ShowProgressDialog(const char *title,
						  const intrusive_ptr<graph::Surface> &icon,
						  SceInt64 size, bool cancel)
{
	CommonGuiDialogLayout layout;

	sce_paf_memset(&layout, 0, sizeof(layout));
	layout.page = cancel ? &s_progressPageCancel : &s_progressPage;
	layout.parts = s_progressParts;

	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = m_plugin;
	param.text = m_plugin->GetString(IDParam(STRING_ID_INSTALLING));
	param.layout = layout;
	*(math::v4 *)param.dimmerColor = math::v4(0.0f, 0.0f, 0.0f, 0.3f);
	param.priority = DIALOG_PRIORITY;
	CloseDialog();

	SceInt32 dialogId = SceCommonGuiDialog_CCFCD9A6(&param);

	if (dialogId >= 0) {
		SetProgressContents(dialogId, title, icon, IDParam(STRING_ID_INSTALLING));
		if (SceCommonGuiDialog_8947FC23(dialogId, DIALOG_PART_PROGRESS) != NULL)
			SceCommonGuiDialog_17091699(dialogId,
						    new GameCardProgressHandler(dialogId, size),
						    PROGRESS_INTERVAL);
	}
	return dialogId;
}

/* the chosen application's install starts under the progress dialog (0x81002B90) */
void GameCardAppInstaller::StartInstall(SceInt64 size)
{
	g_gameCardInstallerCloseMutex.Lock();
	m_busy = true;
	g_gameCardInstallerCloseMutex.Unlock();

	AppdataDirnameItemVisualizer *visualizer = NULL;
	ui::ListItem *item = ui::ListItem::GetListItem(m_selectedItem);

	if (item != NULL)
		visualizer = static_cast<AppdataDirnameItemVisualizer *>(
			ui::filelist::GetVisualizer(item).get());
	m_selectedItem = NULL;

	string titleId;
	SceInt32 appIndex = 0;
	SceInt32 dialogId;

	{
		string title;
		intrusive_ptr<graph::Surface> icon;

		if (visualizer != NULL) {
			title = visualizer->m_info.title;
			appIndex = visualizer->m_info.index;
			visualizer->GetIcon(&icon);
			titleId = visualizer->m_name.c_str();
		}
		dialogId = ShowProgressDialog(title.c_str(), icon, size, false);
	}

	if (dialogId >= 0) {
		m_dialogId = dialogId;

		common::SharedPtr<job::JobItem> job(
			new Job_InstallFromGameCard(titleId.c_str(), appIndex, OnInstalled, m_plugin, this));
		m_jobQueue->Enqueue(job);
	}
}

/* the list's applications read from the card again (0x81002DA4) */
void GameCardAppInstaller::ResetList()
{
	if (m_page == NULL)
		return;

	ui::FileList *list = static_cast<ui::FileList *>(m_page->FindChild(IDParam(WIDGET_ID_LIST), 0));

	if (list != NULL) {
		AppdataDirnameCellSource *cells =
			list->GetCellSource(0).get() != NULL &&
			list->GetCellSource(0)->IsInherit(AppdataDirnameCellSource::TypeName()) ?
			static_cast<AppdataDirnameCellSource *>(list->GetCellSource(0).get()) : NULL;

		if (cells != NULL)
			cells->Query();
	}
}
