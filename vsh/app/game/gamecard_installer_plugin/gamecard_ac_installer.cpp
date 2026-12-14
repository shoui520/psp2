/*
 * SceGameCardInstallerPlugin: the dialogs that install a game card's additional contents.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/processmgr.h>
#include <kernel/iofilemgr.h>
#include <sceerror.h>
#include <appmgr.h>
#include <kernel/appmgr.h>
#include <std/new>
#include <std/string>
#include <thread/thread.h>
#include <common/shared_ptr.h>
#include <common/transition.h>
#include <widget/core/handler.h>
#include <widget/w_box.h>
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

using namespace paf;

#define DIALOG_PRIORITY			36
#define DIALOG_PART_TEXT		1
#define DIALOG_PART_BODY		4
#define DIALOG_PART_TEMPLATE		10
#define DIALOG_PART_PROGRESS		18
#define DIALOG_PART_PROGRESS_NAME	26
#define DIALOG_PART_CONFIRM_ICON	27
#define DIALOG_PART_CONFIRM_TITLE	28
#define DIALOG_BUTTON_OK		2
#define DIALOG_BUTTON_YES		4
#define DIALOG_BUTTON_NO		5
#define PROGRESS_INTERVAL		100.0f

#define STRING_ID_WAIT			0x632B6733u
#define STRING_ID_NO_MEMORY_CARD	0x1AC16F95u
#define STRING_ID_NO_SPACE		0x3BABF33Cu
#define STRING_ID_CARD_REMOVED		0x96F41016u
#define STRING_ID_ERROR			0xC51AA4A4u
#define STRING_ID_INSTALLING		0x2A862367u
#define STRING_ID_END_APP		0xD9B20643u	/* "the application has to end" */
#define STRING_ID_NO_APP		0xBD7DC5C6u	/* no application takes the contents */
#define STRING_ID_CONFIRM		0x2118E71Cu
#define TEXTURE_ID_DEFAULT_ICON		0x264C5084u
#define TEMPLATE_ID_APP			0x676BCD37u	/* the application to end: its icon and name */
#define WIDGET_ID_APP_BASE		0xF984BB59u
#define WIDGET_ID_APP_TITLE		0x19163009u
#define WIDGET_ID_APP_ICON		0xBADCBF60u
#define WIDGET_ID_ICON			0x2A35777Au
#define WIDGET_ID_TITLE			0x34B37956u
#define WIDGET_ID_TEXT			0xD0791765u
#define WIDGET_ID_PROGRESS_BAR		0x8EED7923u
#define WIDGET_ID_PROGRESS_BAR_TEXT	0xEAFA0A2Fu
#define WIDGET_ID_PROGRESS_NAME		0x4F86F4E9u
#define WIDGET_ID_CONFIRM_TEXT2		0x66EA7A2Fu
#define WIDGET_ID_CONFIRM_ICON		0x522F9988u
#define WIDGET_ID_CONFIRM_TITLE		0x63798F15u
#define WIDGET_ID_BUTTON_LEFT		0x5049F5E4u
#define WIDGET_ID_BUTTON_RIGHT		0xBD559A97u

/* a child by its ID's hash, when it is of the type */
#define FIND_WIDGET_BY_HASH(parent, type, id)						\
	((parent)->FindChild(IDParam(id), 0) != NULL &&					\
	 (parent)->FindChild(IDParam(id), 0)->IsInherit(type::TypeName()) ?		\
	 (type *)(parent)->FindChild(IDParam(id), 0) : NULL)

/* a dialog's part, when it is of the type */
#define DIALOG_PART_AS(dialogId, index, type)						\
	(SceCommonGuiDialog_8947FC23(dialogId, index) != NULL &&			\
	 SceCommonGuiDialog_8947FC23(dialogId, index)->IsInherit(type::TypeName()) ?	\
	 (type *)SceCommonGuiDialog_8947FC23(dialogId, index) : NULL)

/* a UTF-8 string as the UTF-16 a widget takes */
static inline wstring ToWString(const string &text)
{
	wstring wtext;

	common::Utf8ToUtf16(text, &wtext, 8);
	return wtext;
}

/* held while the power button's callback tells impose */
static thread::RMutex s_closeMutex("SceGameCardInstallerPsBtnLock", 0);

/* the dialog shown while the card is looked at */
static const CommonGuiDialogPage s_checkPage = {{0x9AC337E5, 0x438C7285, 0xE137F40B}};
/* the progress dialog's pages: with the application's icon, and without */
static const CommonGuiDialogPage s_progressIconPage = {{0xE3650494, 0x438C7285, 0x663E4D5C}};
static const CommonGuiDialogPage s_progressPage = {{0xE3650494, 0x438C7285, 0x74B26E4D}};
/* the page that asks whether to install, and its buttons */
static const CommonGuiDialogPage s_confirmIconPage = {{0x3A918C2C, 0x438C7285, 0x763D786E}};
static const CommonGuiDialogButton s_confirmButtons[] = {
	{12, 0xA060AED9, DIALOG_BUTTON_NO, 0xC17D7980},
	{13, 0x18A9DA04, DIALOG_BUTTON_YES, 0x20413274},
	{0, 0, 0, 0},
};
static const CommonGuiDialogPage s_confirmPage = {{0x3A918C2C, 0x438C7285, 0xA9531B63}};
/* the page that tells no application takes the contents */
static const CommonGuiDialogPage s_noAppPage = {{0x3A918C2C, 0x438C7285, 0x60162092}};
static const CommonGuiDialogButton s_noAppButtons[] = {
	{12, 0x805BECA6, DIALOG_BUTTON_OK, 0x20413274},
	{0, 0, 0, 0},
};

GameCardAcInstaller *GameCardAcInstaller::s_instance = NULL;

static ui::Dialog::PartsList s_checkParts[] = {
	{24, IDParam(WIDGET_ID_ICON)},
	{25, IDParam(WIDGET_ID_TITLE)},
	{DIALOG_PART_TEXT, IDParam(WIDGET_ID_TEXT)},
	{0, IDParam()},
};

static ui::Dialog::PartsList s_progressIconParts[] = {
	{24, IDParam(WIDGET_ID_ICON)},
	{25, IDParam(WIDGET_ID_TITLE)},
	{DIALOG_PART_TEXT, IDParam(WIDGET_ID_TEXT)},
	{DIALOG_PART_PROGRESS, IDParam(WIDGET_ID_PROGRESS_BAR)},
	{19, IDParam(WIDGET_ID_PROGRESS_BAR_TEXT)},
	{DIALOG_PART_PROGRESS_NAME, IDParam(WIDGET_ID_PROGRESS_NAME)},
	{0, IDParam()},
};

static ui::Dialog::PartsList s_progressParts[] = {
	{25, IDParam(WIDGET_ID_TITLE)},
	{DIALOG_PART_TEXT, IDParam(WIDGET_ID_TEXT)},
	{DIALOG_PART_PROGRESS, IDParam(WIDGET_ID_PROGRESS_BAR)},
	{19, IDParam(WIDGET_ID_PROGRESS_BAR_TEXT)},
	{DIALOG_PART_PROGRESS_NAME, IDParam(WIDGET_ID_PROGRESS_NAME)},
	{0, IDParam()},
};

static ui::Dialog::PartsList s_confirmIconParts[] = {
	{DIALOG_PART_TEXT, IDParam(WIDGET_ID_TEXT)},
	{2, IDParam(WIDGET_ID_CONFIRM_TEXT2)},
	{DIALOG_PART_CONFIRM_ICON, IDParam(WIDGET_ID_CONFIRM_ICON)},
	{DIALOG_PART_CONFIRM_TITLE, IDParam(WIDGET_ID_CONFIRM_TITLE)},
	{12, IDParam(WIDGET_ID_BUTTON_LEFT)},
	{13, IDParam(WIDGET_ID_BUTTON_RIGHT)},
	{0, IDParam()},
};

static CommonGuiDialogLayout s_confirmIconLayout = {
	&s_confirmIconPage, s_confirmIconParts, s_confirmButtons
};

static ui::Dialog::PartsList s_confirmParts[] = {
	{DIALOG_PART_TEXT, IDParam(WIDGET_ID_TEXT)},
	{2, IDParam(WIDGET_ID_CONFIRM_TEXT2)},
	{DIALOG_PART_CONFIRM_TITLE, IDParam(WIDGET_ID_CONFIRM_TITLE)},
	{12, IDParam(WIDGET_ID_BUTTON_LEFT)},
	{13, IDParam(WIDGET_ID_BUTTON_RIGHT)},
	{0, IDParam()},
};

static ui::Dialog::PartsList s_noAppParts[] = {
	{DIALOG_PART_TEXT, IDParam(WIDGET_ID_TEXT)},
	{2, IDParam(WIDGET_ID_CONFIRM_TEXT2)},
	{DIALOG_PART_CONFIRM_TITLE, IDParam(WIDGET_ID_CONFIRM_TITLE)},
	{12, IDParam(WIDGET_ID_BUTTON_LEFT)},
	{13, IDParam(WIDGET_ID_BUTTON_RIGHT)},
	{0, IDParam()},
};

static CommonGuiDialogLayout s_noAppLayout = {
	&s_noAppPage, s_noAppParts, s_noAppButtons
};

GameCardAcInstaller::GameCardAcInstaller(Plugin *plugin)
	: m_plugin(plugin), m_dialogId(-1), m_size(0)
{
}

GameCardAcInstaller *GameCardAcInstaller::Create(Plugin *plugin)
{
	if (s_instance == NULL)
		s_instance = new GameCardAcInstaller(plugin);
	return s_instance;
}

GameCardAcInstaller::~GameCardAcInstaller()
{
}

void GameCardAcInstaller::Destroy()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

GameCardAcInstaller *GameCardAcInstaller::Get()
{
	return s_instance;
}

void GameCardAcInstaller::SetJobQueue(job::JobQueue *queue)
{
	m_jobQueue = queue;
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

inline void GameCardAcInstaller::RemovePowerCallback()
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

inline void GameCardAcInstaller::CloseDialog()
{
	if (m_dialogId != -1) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
}

/* the install is over: the jobs are given up and the plugin goes */
inline void GameCardAcInstaller::Exit()
{
	RemovePowerCallback();
	m_jobQueue->CancelAllItems();
	m_jobQueue = NULL;
	gameCardInstallerRelease(GAMECARD_INSTALLER_HOLD_ALL);
	Plugin::UnloadAsync("gamecard_installer_plugin", NULL, 0);
}

/* an error dialog's button: the install is over */
class GameCardAcErrorDialogHandler : public CommonGuiDialogHandler {
public:
	GameCardAcErrorDialogHandler(GameCardAcInstaller *owner) : m_owner(owner)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(dialogId);
		if (m_owner != NULL) {
			m_owner->m_dialogId = -1;
			m_owner->Exit();
		}
	}

	GameCardAcInstaller *m_owner;
};

/* an error shown: the plugin's own in its words, any other as the error dialog has it (0x8100342A) */
void GameCardAcInstaller::ShowError(SceInt32 error, SceUInt64 size)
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
		param.handler = new GameCardAcErrorDialogHandler(this);
		m_dialogId = SceCommonGuiDialog_20B141F1(&param);
	} else {
		CommonGuiLayoutDialogParam param;

		param.resourcePlugin = m_plugin;
		param.text = text;
		param.priority = DIALOG_PRIORITY;
		param.handler = new GameCardAcErrorDialogHandler(this);
		m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	}
}

/* a job handed to the queue (0x81003896) */
void GameCardAcInstaller::Enqueue(job::JobItem *job)
{
	if (job != NULL && m_jobQueue != NULL) {
		common::SharedPtr<job::JobItem> item(job);

		m_jobQueue->Enqueue(item);
	}
}

/* the first job: the system language and the name on the card (0x81003936) */
void GameCardAcInstaller::Start()
{
	gameCardInstallerHold(GAMECARD_INSTALLER_HOLD_ALL);

	if (!addPowerCallback(OnPowerEvent, this)) {
		gameCardInstallerRelease(GAMECARD_INSTALLER_HOLD_ALL);
		Plugin::UnloadAsync("gamecard_installer_plugin", NULL, 0);
		return;
	}

	Job_AcInitPrepareInitialize *job =
		new Job_AcInitPrepareInitialize(m_plugin, OnPrepared, &m_info, this);

	if (job != NULL)
		Enqueue(job);
	else
		ShowError(GAMECARD_INSTALLER_ERROR_NO_MEMORY, 0);
}

/* moves the progress dialog's bar as the install job gets on, and names what it copies */
class GameCardAcProgressHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	GameCardAcProgressHandler(SceInt32 dialogId, SceInt64 total)
		: m_dialogId(dialogId),
		  m_progress(0.0f),
		  m_title(static_cast<const char *>(NULL)),
		  m_total(total),
		  m_copied(0),
		  m_wrote(0)
	{
		ui::ProgressBar *bar = static_cast<ui::ProgressBar *>(
			SceCommonGuiDialog_8947FC23(dialogId, DIALOG_PART_PROGRESS));

		if (bar != NULL)
			bar->SetMaxValue(100);
	}

	virtual ~GameCardAcProgressHandler()
	{
	}

	virtual void operator()(SceInt32 dialogId)
	{
		string title;
		float progress = 0.0f;

		g_gameCardAcInstallMutex.Lock();
		title = g_gameCardAcInstallTitle;

		bool done = g_gameCardAcInstallDone;

		g_gameCardAcInstallMutex.Unlock();

		if (sce_paf_strcmp(m_title.c_str(), title.c_str()) != 0) {
			m_title = title;

			ui::Text *name = static_cast<ui::Text *>(
				SceCommonGuiDialog_8947FC23(m_dialogId, DIALOG_PART_PROGRESS_NAME));

			if (name != NULL)
				name->SetString(ToWString(m_title));
		}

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
			progress = (float)copied / (float)m_total * 100.0f;
			if (progress > 100.0f)
				progress = 100.0f;
		}
		if (done)
			progress = 100.0f;

		if (progress > m_progress || done) {
			ui::ProgressBar *bar = static_cast<ui::ProgressBar *>(
				SceCommonGuiDialog_8947FC23(dialogId, DIALOG_PART_PROGRESS));

			if (bar != NULL) {
				bar->SetValue(progress, true);
				m_progress = progress;
			}
			if (done)
				SceCommonGuiDialog_47BEE7F8(dialogId);
		}
	}

	SceInt32 m_dialogId;	/* +0x04 */
	float m_progress;	/* +0x08 */
	string m_title;		/* +0x0C: the content being copied */
	SceInt64 m_total;	/* +0x18 */
	SceInt64 m_copied;	/* +0x20: what the files before this one took */
	SceInt64 m_wrote;	/* +0x28 */
};

/* the progress dialog, with the application's icon when there is one (0x810039CA) */
void GameCardAcInstaller::ShowProgressDialog()
{
	CommonGuiDialogLayout layout;

	sce_paf_memset(&layout, 0, sizeof(layout));
	if (m_info.icon.get() != NULL) {
		layout.page = &s_progressIconPage;
		layout.parts = s_progressIconParts;
	} else {
		layout.page = &s_progressPage;
		layout.parts = s_progressParts;
	}
	layout.buttons = NULL;

	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = m_plugin;
	param.text = m_plugin->GetString(IDParam(STRING_ID_INSTALLING));
	param.layout = layout;
	param.priority = DIALOG_PRIORITY;
	param.handler = NULL;

	SceInt32 dialogId = SceCommonGuiDialog_CCFCD9A6(&param);

	if (dialogId < 0)
		return;
	m_dialogId = dialogId;

	ui::Widget *body = SceCommonGuiDialog_8947FC23(dialogId, DIALOG_PART_BODY);

	if (body == NULL)
		return;

	{
		ui::Plane *iconPlane = FIND_WIDGET_BY_HASH(body, ui::Plane, WIDGET_ID_ICON);

		if (iconPlane != NULL) {
			iconPlane->Hide(0xff, NULL, NULL, 0.0f);
			if (m_info.icon.get() != NULL)
				static_cast<ui::Widget *>(iconPlane)->SetTexture(m_info.icon);
			else
				static_cast<ui::Widget *>(iconPlane)->SetTexture(
					m_plugin->GetTexture(IDParam(TEXTURE_ID_DEFAULT_ICON)));
			iconPlane->Show(0xff, NULL, NULL, 0.0f);
		}

		ui::Text *titleText = FIND_WIDGET_BY_HASH(body, ui::Text, WIDGET_ID_TITLE);

		if (titleText != NULL)
			titleText->SetString(ToWString(m_info.title));

		if (SceCommonGuiDialog_8947FC23(m_dialogId, DIALOG_PART_PROGRESS) != NULL)
			SceCommonGuiDialog_17091699(m_dialogId,
						    new GameCardAcProgressHandler(m_dialogId, m_size),
						    PROGRESS_INTERVAL);
	}
}

/* the answer to "the application has to end" */
class GameCardAcAppDialogHandler : public CommonGuiDialogHandler {
public:
	GameCardAcAppDialogHandler(GameCardAcInstaller *owner) : m_owner(owner)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(dialogId);
		if (m_owner != NULL) {
			m_owner->m_dialogId = -1;
			if (button == DIALOG_BUTTON_YES)
				m_owner->TerminateApp();
			else if (button == DIALOG_BUTTON_NO)
				m_owner->Exit();
		}
	}

	GameCardAcInstaller *m_owner;
};

/* asks whether the application the contents are of may be ended (0x81004080) */
void GameCardAcInstaller::ShowAppDialog()
{
	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = m_plugin;
	param.text = m_plugin->GetString(IDParam(STRING_ID_END_APP));
	param.priority = DIALOG_PRIORITY;
	param.layout = SceCommonGuiDialog_6CD802FC;
	param.handler = new GameCardAcAppDialogHandler(this);

	SceInt32 dialogId = SceCommonGuiDialog_CCFCD9A6(&param);

	if (dialogId < 0)
		return;
	m_dialogId = dialogId;

	ui::Box *box = DIALOG_PART_AS(m_dialogId, DIALOG_PART_TEMPLATE, ui::Box);

	if (box == NULL)
		return;

	{
		SceInt32 ret = m_plugin->TemplateOpen(box, IDParam(TEMPLATE_ID_APP),
						      Plugin::TemplateOpenParam());

		if (ret < 0)
			return;

		ui::Widget *base = box->FindChild(IDParam(WIDGET_ID_APP_BASE), 0);

		if (base != NULL) {
			ui::Text *title = FIND_WIDGET_BY_HASH(base, ui::Text, WIDGET_ID_APP_TITLE);

			if (title != NULL)
				title->SetString(ToWString(m_app.title));

			ui::Widget *icon = base->FindChild(IDParam(WIDGET_ID_APP_ICON), 0);

			if (icon != NULL) {
				icon->Hide(0xff, NULL, NULL, 0.0f);
				if (m_app.icon.get() != NULL) {
					icon->SetTexture(m_app.icon);
					icon->Show(0xff, NULL, NULL, 0.0f);
				}
			}
		}

		ui::Text *text = DIALOG_PART_AS(m_dialogId, DIALOG_PART_TEXT, ui::Text);

		if (text == NULL)
			return;

		text->SetAdjust(0, text->m_adjust_y, text->m_adjust_z);
		text->SetLayoutAttribute(graph::TextLayoutAttribute_TextAlign, 0);
		text->SetLayoutAttribute(graph::TextLayoutAttribute_AlignX, 0);
	}
}

/* install, asked when some of the contents are there already: yes installs, with the
   application ended first when there is one, no gives up (0x81004722) */
void GameCardAcInstaller::OnConfirm(SceInt32 dialogId, SceInt32 button, GameCardAcInstaller *self)
{
	if (self == NULL)
		return;

	self->m_dialogId = -1;
	if (button == DIALOG_BUTTON_YES) {
		if (self->m_app.title.length() != 0)
			self->ShowAppDialog();
		else
			self->ExecInstall();
	} else if (button == DIALOG_BUTTON_NO) {
		self->Exit();
	}
}

/* the small waiting dialog (0x8100480E) */
void GameCardAcInstaller::ShowBusyDialog()
{
	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = m_plugin;
	param.text = m_plugin->GetString(IDParam(STRING_ID_WAIT));
	param.priority = DIALOG_PRIORITY;
	param.layout = SceCommonGuiDialog_2A68B4A4;
	param.handler = NULL;
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* the application the contents are of is ended, when it runs (0x81004974) */
void GameCardAcInstaller::TerminateApp()
{
	vector<GameCardAcTermApp> apps;
	SceAppMgrAppStatus status;

	if (sceAppMgrGetStatusByName(m_app.titleId.c_str(), &status) == 0 &&
	    sceAppMgrGetAppIdByAppId(status.appId) != -1) {
		GameCardAcTermApp app;

		app.titleId = m_app.titleId;
		app.processId = status.processId;
		apps.push_back(app);
	}

	Job_AcInstTermProcess *job = new Job_AcInstTermProcess(OnTerminated, this);

	if (job != NULL) {
		ShowBusyDialog();
		job->AddApps(apps);
		Enqueue(job);
	} else {
		ShowError(GAMECARD_INSTALLER_ERROR_NO_MEMORY, 0);
	}
}

/* the dialog shown while the card's contents are looked at (0x81004AB2) */
void GameCardAcInstaller::ShowCheckDialog()
{
	CommonGuiDialogLayout layout;

	sce_paf_memset(&layout, 0, sizeof(layout));
	layout.page = &s_checkPage;
	layout.parts = s_checkParts;
	layout.buttons = NULL;

	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = m_plugin;
	param.text = m_plugin->GetString(IDParam(STRING_ID_WAIT));
	param.layout = layout;
	param.priority = DIALOG_PRIORITY;
	param.handler = NULL;

	SceInt32 dialogId = SceCommonGuiDialog_CCFCD9A6(&param);

	if (dialogId < 0)
		return;
	m_dialogId = dialogId;

	ui::Widget *body = SceCommonGuiDialog_8947FC23(dialogId, DIALOG_PART_BODY);

	if (body == NULL)
		return;

	{
		ui::Plane *iconPlane = FIND_WIDGET_BY_HASH(body, ui::Plane, WIDGET_ID_ICON);

		if (iconPlane != NULL) {
			iconPlane->Hide(0xff, NULL, NULL, 0.0f);
			if (m_info.icon.get() != NULL) {
				static_cast<ui::Widget *>(iconPlane)->SetTexture(m_info.icon);
				iconPlane->Show(0xff, NULL, NULL, 0.0f);
			}
		}

		ui::Text *titleText = FIND_WIDGET_BY_HASH(body, ui::Text, WIDGET_ID_TITLE);

		if (titleText != NULL)
			titleText->SetString(ToWString(m_info.title));
	}
}

/* the card's name is read: its contents are looked for next (0x81005040) */
void GameCardAcInstaller::OnPrepared(int result, void *arg)
{
	GameCardAcInstaller *self = static_cast<GameCardAcInstaller *>(arg);

	if (self == NULL)
		return;

	if (result < 0) {
		self->ShowError(result, 0);
		return;
	}

	Job_AcInstIntialize *job =
		new Job_AcInstIntialize(self->m_plugin, OnInitialized, &self->m_info, self);

	if (job != NULL) {
		self->ShowCheckDialog();
		gameCardInstallerRelease(GAMECARD_INSTALLER_HOLD_POWER |
					 GAMECARD_INSTALLER_HOLD_TOPMENU_GAME);
		self->Enqueue(job);
	} else {
		self->ShowError(GAMECARD_INSTALLER_ERROR_NO_MEMORY, 0);
	}
}

/* which contents are installed already, and whether the rest fit (0x810050A8) */
void GameCardAcInstaller::CheckExist()
{
	Job_AcInstCheckExist *job = new Job_AcInstCheckExist(
		m_plugin, OnCheckExist, vector<string>(m_info.titleIds),
		vector<GameCardAcEntry>(m_info.entries), m_info.clusters, m_info.language, this);

	if (job != NULL)
		Enqueue(job);
	else
		ShowError(GAMECARD_INSTALLER_ERROR_NO_MEMORY, 0);
}

/* the button of "no application takes the contents" */
class GameCardAcNoAppDialogHandler : public CommonGuiDialogHandler {
public:
	GameCardAcNoAppDialogHandler(GameCardAcInstaller *owner) : m_owner(owner)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(dialogId);
		if (m_owner != NULL) {
			m_owner->m_dialogId = -1;
			if (button == DIALOG_BUTTON_OK)
				m_owner->Exit();
		}
	}

	GameCardAcInstaller *m_owner;
};

/* tells that no application on the console takes the contents (0x81005198) */
void GameCardAcInstaller::ShowNoAppDialog()
{
	CommonGuiDialogLayout layout = s_noAppLayout;
	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = m_plugin;
	param.text = m_info.guide.length() != 0 ?
		ToWString(m_info.guide) : wstring(m_plugin->GetString(IDParam(STRING_ID_NO_APP)));
	param.layout = layout;
	param.priority = DIALOG_PRIORITY;
	param.handler = new GameCardAcNoAppDialogHandler(this);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);

	ui::Text *title = DIALOG_PART_AS(m_dialogId, DIALOG_PART_CONFIRM_TITLE, ui::Text);

	if (title != NULL)
		title->SetString(ToWString(m_info.title));
}

/* the contents are found (0x810053EC) */
void GameCardAcInstaller::OnInitialized(int result, bool hasApp, void *arg)
{
	GameCardAcInstaller *self = static_cast<GameCardAcInstaller *>(arg);

	if (self == NULL)
		return;

	if (result < 0)
		self->ShowError(result, 0);
	else if (hasApp)
		self->CheckExist();
	else
		self->ShowNoAppDialog();
}

/* the answer to "install them?" */
class GameCardAcConfirmDialogHandler : public CommonGuiDialogHandler {
public:
	GameCardAcConfirmDialogHandler(GameCardAcInstaller *owner) : m_owner(owner)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(dialogId);
		if (m_owner != NULL)
			GameCardAcInstaller::OnConfirm(dialogId, button, m_owner);
	}

	GameCardAcInstaller *m_owner;
};

/* asks whether to install, under the application's icon and the contents' name (0x81005416) */
void GameCardAcInstaller::ShowConfirmDialog()
{
	CommonGuiDialogLayout layout = s_confirmIconLayout;

	if (m_info.icon.get() == NULL) {
		layout.page = &s_confirmPage;
		layout.parts = s_confirmParts;
	}

	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = m_plugin;
	param.text = m_plugin->GetString(IDParam(STRING_ID_CONFIRM));
	param.layout = layout;
	param.priority = DIALOG_PRIORITY;
	param.handler = new GameCardAcConfirmDialogHandler(this);

	SceInt32 dialogId = SceCommonGuiDialog_CCFCD9A6(&param);

	if (dialogId < 0)
		return;
	m_dialogId = dialogId;

	ui::Plane *icon = DIALOG_PART_AS(m_dialogId, DIALOG_PART_CONFIRM_ICON, ui::Plane);

	if (icon != NULL) {
		if (m_info.icon.get() != NULL)
			static_cast<ui::Widget *>(icon)->SetTexture(m_info.icon);
		else
			static_cast<ui::Widget *>(icon)->SetTexture(
				m_plugin->GetTexture(IDParam(TEXTURE_ID_DEFAULT_ICON)));
	}

	ui::Text *title = DIALOG_PART_AS(m_dialogId, DIALOG_PART_CONFIRM_TITLE, ui::Text);

	if (title != NULL)
		title->SetString(ToWString(m_info.title));
}

inline void GameCardAcInstaller::ExecInstall()
{
	Job_AcInstExecInstall *job =
		new Job_AcInstExecInstall(OnInstalled, vector<GameCardAcEntry>(m_info.entries), this);

	if (job != NULL) {
		ShowProgressDialog();
		Enqueue(job);
	} else {
		ShowError(GAMECARD_INSTALLER_ERROR_NO_MEMORY, 0);
	}
}

/* what is installed is known: the install starts, or is asked about first (0x81005744) */
void GameCardAcInstaller::OnCheckExist(int result, vector<GameCardAcEntry> entries, GameCardAcApp app,
				       bool allInstalled, SceInt64 size, void *arg)
{
	GameCardAcInstaller *self = static_cast<GameCardAcInstaller *>(arg);

	if (self == NULL)
		return;

	self->m_info.entries.swap(entries);
	self->CloseDialog();

	if (result < 0) {
		self->ShowError(result, size);
		return;
	}

	self->m_size = size;
	self->m_app.titleId = app.titleId;
	self->m_app.title = app.title;
	self->m_app.icon = app.icon;

	if (!allInstalled) {
		if (self->m_app.title.length() != 0)
			self->ShowAppDialog();
		else
			self->ExecInstall();
	} else {
		self->ShowConfirmDialog();
	}
}

/* the application is ended, or is not: the install starts, or the error shows (0x8100587E) */
void GameCardAcInstaller::OnTerminated(int result, void *arg, vector<GameCardAcTermApp> apps)
{
	GameCardAcInstaller *self = static_cast<GameCardAcInstaller *>(arg);

	if (self == NULL)
		return;

	self->CloseDialog();

	if (result < 0) {
		self->ShowError(result, 0);
		return;
	}

	for (SceUInt32 i = 0; i < apps.size(); i++) {
		if (apps[i].state != GAMECARD_AC_TERM_DONE) {
			self->ShowError(GAMECARD_INSTALLER_ERROR_APP_ALIVE, 0);
			return;
		}
	}
	self->ExecInstall();
}

/* the button of what the card tells once its contents are installed */
class GameCardAcGuideDialogHandler : public CommonGuiDialogHandler {
public:
	GameCardAcGuideDialogHandler(GameCardAcInstaller *owner) : m_owner(owner)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(dialogId);
		if (m_owner != NULL) {
			m_owner->m_dialogId = -1;
			if (button == DIALOG_BUTTON_OK)
				m_owner->Exit();
		}
	}

	GameCardAcInstaller *m_owner;
};

/* what the card tells once its contents are installed (0x81005954) */
void GameCardAcInstaller::ShowGuideDialog()
{
	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = m_plugin;
	param.text = ToWString(m_info.guide);
	param.priority = DIALOG_PRIORITY;
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new GameCardAcGuideDialogHandler(this);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* the install job is done (0x81005A96) */
void GameCardAcInstaller::OnInstalled(int result, void *arg)
{
	GameCardAcInstaller *self = static_cast<GameCardAcInstaller *>(arg);

	if (self == NULL)
		return;

	self->CloseDialog();

	if (result < 0)
		self->ShowError(result, 0);
	else if (self->m_info.guide.length() != 0)
		self->ShowGuideDialog();
	else
		self->Exit();
}

/* the power button: impose is told (0x81005B1C) */
void GameCardAcInstaller::OnPowerEvent(void *arg)
{
	GameCardAcInstaller *self = static_cast<GameCardAcInstaller *>(arg);

	if (self != NULL) {
		s_closeMutex.Lock();
		gameCardInstallerNotifyImpose(self->m_plugin);
		s_closeMutex.Unlock();
	}
}
