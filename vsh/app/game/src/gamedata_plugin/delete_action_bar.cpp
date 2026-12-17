/*
 * SceGameDataPlugin: Delete action bar & Job_DeleteContents
 * (0x81076638..0x810773ac, COMDAT 0x810d1910..0x810d1c5c).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <job/job.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

#include "gamedata_plugin.h"
#include "default_category_ctrl.h"

extern paf::Plugin *g_plugin;
extern GameDataFurlManager *g_furlMgr;

int32_t gamedataQuitAppAndWait(const char *titleId);
int32_t gamedataRenameAndDelete(const char *path);
void gamedataPlayCommonSE(int32_t id);
void gamedataCancelDeletePath(void);

namespace {

class Job_DeleteContents : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, void *userData);

	Job_DeleteContents(DoneCallback cb, paf::vector<paf::string> targets,
			   const char *baseDir, void *userData)
		: paf::job::JobItem("Job_DeleteContents", NULL),
		  m_cb(cb),
		  m_targets(targets),
		  m_baseDir(baseDir),
		  m_userData(userData)
	{
	}

	virtual ~Job_DeleteContents()
	{
	}

	virtual int32_t Run()
	{
		int32_t ret = 0;
		gamedataQuitAppAndWait("NPXS10026");
		for (paf::vector<paf::string>::iterator it = m_targets.begin();
		     it != m_targets.end(); ++it) {
			if (IsCanceled())
				break;
			paf::string path = paf::string(m_baseDir) + "/" + *it;
			ret |= gamedataRenameAndDelete(path.c_str());
		}
		return ret;
	}

	virtual void Finish(int32_t result)
	{
		if (IsCanceled())
			result = 1;
		if (m_cb != NULL)
			m_cb(result, m_userData);
	}

	DoneCallback m_cb;
	paf::vector<paf::string> m_targets;
	const char *m_baseDir;
	void *m_userData;
};

} /* anonymous namespace */

/* 0x81076638 */
DeleteActionBar::DeleteActionBar(EventCallback cb, void *userData)
	: m_barWidget(NULL),
	  m_callback(cb),
	  m_userData(userData),
	  m_dialogId(-1),
	  m_targetIds()
{
	paf::job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = 0x100000FB;
	opt.stackSize = 0x4000;
	m_jobQueue = new paf::job::JobQueue("SceGameDataContentDeleteJobQueue", &opt);
	m_targetIds.clear();
}

/* 0x81076728 / 0x810767b2 */
DeleteActionBar::~DeleteActionBar()
{
	m_jobQueue->WaitEmpty();
	delete m_jobQueue;
	m_jobQueue = NULL;
	if (m_dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(m_dialogId);
}

/* 0x810767c2 */
void DeleteActionBar::Open()
{
	paf::Plugin::PageOpenParam param;
	param.transition_type = (paf::Plugin::TransitionType)2;

	paf::ui::Widget *page = g_plugin->PageOpen(paf::IDParam(0x491D4F7Bu), param);
	if (page == NULL)
		return;

	paf::ui::Widget *cancelW = page->FindChild(paf::IDParam(0xCD3A32A8u), 0);
	paf::ui::Button *cancelBtn =
		(cancelW != NULL && cancelW->IsInherit(paf::ui::Button::TypeName()))
			? (paf::ui::Button *)cancelW : NULL;
	if (cancelBtn == NULL)
		return;

	cancelBtn->AddEventListener(0x10000008,
				    new paf::ui::EventCBListener(OnCancelBtn, this), false);

	paf::ui::Widget *delW = page->FindChild(paf::IDParam(0x51C70DD3u), 0);
	paf::ui::Button *delBtn =
		(delW != NULL && delW->IsInherit(paf::ui::Button::TypeName()))
			? (paf::ui::Button *)delW : NULL;
	m_barWidget = delBtn;
	if (delBtn == NULL)
		return;

	delBtn->AddEventListener(0x10000008,
				 new paf::ui::EventCBListener(OnDeleteBtn, this), false);
	((paf::ui::ButtonBase *)m_barWidget)->Disable(false);
	g_furlMgr->isPopping = true;
}

/* 0x81076a4e */
void DeleteActionBar::Close()
{
	paf::Plugin::PageCloseParam param;
	param.transition_type = (paf::Plugin::TransitionType)2;
	g_plugin->PageClose(paf::IDParam(0x491D4F7Bu), param);
	m_barWidget = NULL;
	g_furlMgr->isPopping = false;
}

/* 0x81076b0a */
void DeleteActionBar::SetDeleteButtonEnabled(bool enabled)
{
	if (m_barWidget == NULL)
		return;
	if (enabled)
		((paf::ui::ButtonBase *)m_barWidget)->Enable(false);
	else
		((paf::ui::ButtonBase *)m_barWidget)->Disable(false);
}

/* 0x81076b24 */
void DeleteActionBar::StartDelete(const paf::vector<paf::string> &ids, int32_t deleteCategory)
{
	paf::IDParam msgId;
	m_deleteCategory = deleteCategory;
	m_flags = 0;
	m_targetIds = ids;

	if (m_deleteCategory == 0 || m_deleteCategory == 3)
		msgId.SetIDHash(0x386419E9u);
	else
		msgId.SetIDHash(0x75D2699Du);

	paf::wstring msg(g_plugin->GetString(msgId));
	paf::wstring empty;
	m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, empty, msg,
						 &SceCommonGuiDialog_22B17F2B,
						 OnConfirmDialogResult, this);
}

/* 0x81076c5e */
void DeleteActionBar::ShowPspGameRunningError()
{
	if (m_dialogId > 0)
		SceCommonGuiDialog_BC311DC0(m_dialogId);
	m_dialogId = -1;

	paf::wstring msg(g_plugin->GetString(paf::IDParam(0x26FCB046u)));
	paf::wstring empty;
	m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, empty, msg,
						 &SceCommonGuiDialog_AF75CA6D,
						 OnEmptyDialogClose, this);
}

/* 0x81076d82 */
void DeleteActionBar::CloseImmediate()
{
	if (m_jobQueue->NumItems() != 0) {
		m_jobQueue->CancelAllItems();
		gamedataCancelDeletePath();
	}
	Close();
}

/* 0x81076da2 */
void DeleteActionBar::AttachFileList(paf::ui::FileList *fileList)
{
	paf::ui::Widget *page = g_plugin->PageRoot(paf::IDParam(0x491D4F7Bu));
	if (page == NULL)
		return;

	paf::ui::Widget *cancelW = page->FindChild(paf::IDParam(0xCD3A32A8u), 0);
	if (cancelW == NULL || !cancelW->IsInherit(paf::ui::Button::TypeName()))
		return;

	cancelW->SetFocusDirectionWidget(3, fileList);
	if (m_barWidget != NULL)
		m_barWidget->SetFocusDirectionWidget(2, fileList);
}

/* 0x81076ed2 */
void DeleteActionBar::OnCancelBtn(int32_t type, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	DeleteActionBar *self = (DeleteActionBar *)userData;
	gamedataPlayCommonSE(1);
	if (self->m_callback != NULL)
		self->m_callback(0, self->m_userData);
}

/* 0x81076eec */
void DeleteActionBar::OnDeleteBtn(int32_t type, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	DeleteActionBar *self = (DeleteActionBar *)userData;
	gamedataPlayCommonSE(0);
	if (self->m_callback != NULL)
		self->m_callback(1, self->m_userData);
}

/* 0x81076f06 */
void DeleteActionBar::OnConfirmDialogResult(int32_t dialogId, int32_t button, void *userData)
{
	DeleteActionBar *self = (DeleteActionBar *)userData;
	SceCommonGuiDialog_BC311DC0(dialogId);
	self->m_dialogId = -1;

	if (button == 2) {
		paf::wstring msg(g_plugin->GetString(paf::IDParam(0x632B6733u)));
		paf::wstring empty;
		self->m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, empty, msg,
							       &SceCommonGuiDialog_2A68B4A4,
							       NULL, self);

		const char *baseDir = "ux0:pspemu/PSP/SAVEDATA";
		switch (self->m_deleteCategory) {
		case 0:
			baseDir = "ux0:pspemu/PSP/SAVEDATA";
			break;
		case 1:
			baseDir = "ux0:pspemu/PSP/GAME";
			break;
		case 2:
			baseDir = "ux0:addcont";
			break;
		default:
			break;
		}

		paf::common::SharedPtr<paf::job::JobItem> job(
			new Job_DeleteContents(OnDeleteJobDone, self->m_targetIds, baseDir, self));
		self->m_jobQueue->Enqueue(job);
	} else if (button == 3) {
		if (self->m_callback != NULL)
			self->m_callback(0, self->m_userData);
	}
}

/* 0x810771b6 */
void DeleteActionBar::OnErrorDialogClose(int32_t dialogId, int32_t button, void *userData)
{
	(void)button;
	DeleteActionBar *self = (DeleteActionBar *)userData;
	SceCommonGuiDialog_BC311DC0(dialogId);
	self->m_dialogId = -1;
	if (self->m_callback != NULL)
		self->m_callback(2, self->m_userData);
}

/* 0x810771d2 */
void DeleteActionBar::OnEmptyDialogClose(int32_t dialogId, int32_t button, void *userData)
{
	(void)button;
	DeleteActionBar *self = (DeleteActionBar *)userData;
	SceCommonGuiDialog_BC311DC0(dialogId);
	self->m_dialogId = -1;
}

/* 0x810771e2 */
void DeleteActionBar::OnDeleteJobDone(int32_t result, void *userData)
{
	DeleteActionBar *self = (DeleteActionBar *)userData;
	SceCommonGuiDialog_BC311DC0(self->m_dialogId);
	self->m_dialogId = -1;

	if (result == 1) {
		if (self->m_callback != NULL)
			self->m_callback(3, self->m_userData);
	} else if (result != 0) {
		paf::IDParam msgId;
		if (self->m_deleteCategory == 0)
			msgId.SetIDHash(0xF8ADC321u);
		else
			msgId.SetIDHash(0xD4FC9291u);

		paf::wstring msg(g_plugin->GetString(msgId));
		paf::wstring empty;
		self->m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, empty, msg,
							       &SceCommonGuiDialog_AF75CA6D,
							       OnErrorDialogClose, self);
	} else {
		if (self->m_callback != NULL)
			self->m_callback(2, self->m_userData);
	}
}
