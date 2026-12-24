/*
 * Extended common dialogs implementation for ScePsnMail:
 *   CalendarReviewDialog, CameraImportDialog, ProgressDialog,
 *   NetCheckDialog, PhotoImportDialog, PhotoReviewDialog, ProfileDialog.
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/sysmem.h>
#include <kernel/libkernel.h>
#include <gxm/memory.h>
#include <photo_export.h>
#include <cameraimport_dialog.h>
#include <netcheck_dialog.h>
#include <np_profile_dialog.h>
#include <photoimport_dialog.h>
#include <photoreview_dialog.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <common/main_thread_call_list.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <rtc/rtc.h>
#include <thread/thread.h>
#include <widget/w_button.h>
#include <widget/w_progress_bar.h>
#include <widget/core/handler.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/cdlg/src/cdlg_mgr/common_dialog_init.h>
#include "common/include/mail_dialogs_ext.h"
#include "controller/include/mail_tasks.h"
#include "view/include/root_view.h"
#include "common/include/mail_types.h"
#include "common/include/util.h"
#include "manager/include/address_map.h"

using namespace paf;
using namespace paf::common;

extern "C" {
int32_t SceCommonDialog_76A52CDE(const CalendarReviewDialogParam *param);
SceCommonDialogStatus SceCommonDialog_E7F645AE(void);
int32_t SceCommonDialog_460FDFF7(void);
int32_t SceCommonDialog_EFABDD6F(void);
int32_t SceCommonDialog_A785D111(CalendarReviewDialogResult *result);

int32_t SceCommonDialog_FEBF87EB(void *param, void *arg);
int32_t SceCommonDialog_243D6A36(SceNetCheckDialogParam *param, NetCheckDialogInitArg *arg);
int32_t SceCommonDialog_452DA757(void *param, void *arg);
int32_t SceCommonDialog_AC20DAF9(void *param, void *arg);
int32_t SceCommonDialog_3D3F9AD6(const SceNpProfileDialogParam *param);
}

namespace mail {

static const SceCommonDialogColor s_calendarReviewBgColor = { 0x28, 0x27, 0x37, 0xFF };

/* ============================================================================
 * CalendarReviewDialog (0x8105394C..0x81053C8C)
 * ============================================================================ */

int32_t CalendarReviewDialog::Show(const paf::string &filePath, bool readOnly)
{
	CalendarReviewDialog *dlg = new CalendarReviewDialog(filePath, readOnly);
	if (dlg == NULL)
		return MAIL_ERROR_GENERIC;
	return MailDialogBase::ShowDialog(intrusive_ptr<MailDialogBase>(dlg));
}

int32_t CalendarReviewDialog::OpenImpl(MailView *view)
{
	m_view = view;
	m_memBlockId = sceKernelAllocMemBlock("SceGrpMsgCalendarReviewMem",
					      0x0C20D060u, 0x200000u, NULL);
	if (m_memBlockId < 0)
		return m_memBlockId;

	int32_t ret = sceKernelGetMemBlockBase(m_memBlockId, &m_memBase);
	if (ret < 0)
		return ret;

	CalendarReviewDialogParam param;
	sceClibMemset(&param, 0, sizeof(param));
	_sceCommonDialogSetMagicNumber(&param.commonParam);
	param.sdkVersion = 0x03650011;
	param.commonParam.bgColor = const_cast<SceCommonDialogColor *>(&s_calendarReviewBgColor);

	SceCommonDialogInfobarParam infobarParam;
	SceCommonDialogColor bgColor;
	SceCommonDialogColor dimmerColor;
	sceClibMemset(&infobarParam, 0, sizeof(infobarParam));
	sce_paf_memset(&bgColor, 0, sizeof(bgColor));
	sce_paf_memset(&dimmerColor, 0, sizeof(dimmerColor));

	param.readOnly = 0;
	if (m_readOnly == true)
		param.readOnly = 1;
	param.workMemory = m_memBase;
	sce_paf_strncpy(param.fileName, m_filePath.c_str(), sizeof(param.fileName));

	ret = SceCommonDialog_76A52CDE(&param);
	if (ret != 0) {
		if (m_memBlockId >= 0) {
			sceKernelFreeMemBlock(m_memBlockId);
			m_memBlockId = -1;
			m_memBase = NULL;
		}
	} else {
		AddRef();
		MainThreadCallList::Register(OnUpdateCb, this);
		m_isRegistered = true;
	}
	return ret;
}

int32_t CalendarReviewDialog::CloseImpl()
{
	if (SceCommonDialog_E7F645AE() == 1) {
		SceCommonDialog_460FDFF7();
		return 0;
	}
	if (m_isRegistered) {
		m_isRegistered = false;
		MainThreadCallList::Unregister(OnUpdateCb, this);
		SceCommonDialog_EFABDD6F();
		if (m_memBlockId >= 0) {
			sceKernelFreeMemBlock(m_memBlockId);
			m_memBlockId = -1;
			m_memBase = NULL;
		}
		Release();
	}
	return 0;
}

void CalendarReviewDialog::OnUpdate()
{
	if (SceCommonDialog_E7F645AE() != 2)
		return;

	CalendarReviewDialogResult result;
	sce_paf_memset(&result, 0, sizeof(result));
	int32_t ret = SceCommonDialog_A785D111(&result);
	if (ret == 0)
		ret = result.result;
	m_result = ret;

	if (m_result != 2) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			50, m_result, 0, intrusive_ptr<RefObj>(this));
	}
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		7, 0, 0, intrusive_ptr<RefObj>(this));
	Close();
}

void CalendarReviewDialog::OnUpdateCb(void *arg)
{
	if (arg != NULL)
		static_cast<CalendarReviewDialog *>(arg)->OnUpdate();
}

/* ============================================================================
 * CameraImportDialog (0x81053C8C..0x8105452C)
 * ============================================================================ */

CameraImportDialog::CameraImportDialog()
	: MailDialogBase()
	, Thread(0x100000FBu, 0x4000, "McUIDialogCameraImport", NULL)
	, m_isOpen(false)
	, m_result(MAIL_ERROR_GENERIC)
	, m_filePath("")
	, m_workMemId(-1)
	, m_outMemId(-1)
	, m_workBase(NULL)
	, m_outBase(NULL)
{
}

int32_t CameraImportDialog::Show()
{
	CameraImportDialog *dlg = new CameraImportDialog();
	if (dlg == NULL)
		return MAIL_ERROR_GENERIC;
	return MailDialogBase::ShowDialog(intrusive_ptr<MailDialogBase>(dlg));
}

int32_t CameraImportDialog::GetImportedFilePath(
	intrusive_ptr<RefObj> obj, paf::string *outPath)
{
	intrusive_ptr<CameraImportDialog> dlg = static_pointer_cast<CameraImportDialog>(obj);
	if (dlg.get() == NULL)
		return MAIL_ERROR_GENERIC;

	if (dlg->GetResult() == MAIL_ERROR_ABORTED)
		return MAIL_ERROR_ABORTED;

	if (dlg->GetResult() != 0) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			10, MAIL_ERROR_SAVE_IMAGE, 0, intrusive_ptr<RefObj>(NULL));
		return MAIL_ERROR_GENERIC;
	}

	paf::string path = dlg->m_filePath;
	int32_t ret = CheckAttachFileSize(path);
	if (ret != 0) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			10, ret, 0, intrusive_ptr<RefObj>(NULL));
		return ret;
	}

	*outPath = path;
	return 0;
}

CameraImportDialog::~CameraImportDialog()
{
	if (m_workMemId >= 0) {
		sceGxmUnmapMemory(m_workBase);
		sceKernelFreeMemBlock(m_workMemId);
		m_workMemId = -1;
		m_workBase = NULL;
	}
	if (m_outMemId >= 0) {
		sceGxmUnmapMemory(m_outBase);
		sceKernelFreeMemBlock(m_outMemId);
		m_outBase = NULL;
		m_outMemId = -1;
	}
}

void CameraImportDialog::EntryFunction()
{
	for (;;) {
		paf::thread::Sleep(500);
		if (IsCanceled())
			break;

		if (sceCameraImportDialogGetStatus() == 2) {
			m_result = MAIL_ERROR_GENERIC;
			SceCameraImportDialogResult res = { 0 };
			if (sceCameraImportDialogGetResult(&res) == 0) {
				if (res.result != 0) {
					m_result = MAIL_ERROR_ABORTED;
				} else if (LocalFile::Exists("ux0:")) {
					intrusive_ptr<RootView> view =
						static_pointer_cast<RootView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(RootView::VIEW_ID));
					view->ShowSavingDialog(true);

					ScePhotoExportParam exportParam;
					sce_paf_memset(&exportParam, 0, sizeof(exportParam));
					exportParam.version = 0x03650011u;
					SceChar8 outPath[0x400];
					if (scePhotoExportFromData(m_outBase, (SceInt32)res.output.size,
								   &exportParam, NULL, NULL, NULL,
								   outPath, sizeof(outPath)) == 0) {
						m_result = 0;
						m_filePath = reinterpret_cast<const char *>(outPath);
					}
					view->ShowSavingDialog(false);
				} else {
					paf::string dir = GetAttachDirPath();
					dir += "/camera_work";
					if (Dir::IsExist(dir.c_str()))
						Dir::RemoveRecursive(dir.c_str());
					Dir::Create(dir.c_str());

					uint64_t utcTick = 0;
					uint64_t localTick = 0;
					rtc::DateTime dt;
					rtc::GetCurrentTick(&utcTick);
					rtc::ConvertUtcToLocalTime(&utcTick, &localTick);
					rtc::ConvertTickToDateTime(&localTick, &dt, NULL);

					char fname[32];
					sce_paf_memset(fname, 0, sizeof(fname));
					sce_paf_snprintf(fname, sizeof(fname),
							 "/%04d-%02d-%02d-%02d%02d%02d.jpg",
							 dt.year, dt.month, dt.day,
							 dt.hour, dt.minute, dt.second);

					m_filePath = dir;
					m_filePath += fname;

					LocalFile file;
					LocalFile::OpenArg arg;
					arg.filename = m_filePath.c_str();
					arg.flag = 0x603;
					arg.mode = 0x186;
					if (file.Open(&arg) == 0) {
						if ((uint32_t)file.Write(m_outBase, res.output.size) == res.output.size)
							m_result = 0;
						file.Close();
					}
				}
			}

			{
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					51, m_result, 0, intrusive_ptr<RefObj>(this));
			}
			{
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					7, 0, 0, intrusive_ptr<RefObj>(this));
			}
			Close();
			break;
		}
	}
}

int32_t CameraImportDialog::OpenImpl(MailView *view)
{
	m_view = view;

	SceCameraImportDialogParam param;
	sceCameraImportDialogParamInit(&param);

	CameraImportDialogInitArg initArg;
	sceClibMemset(&initArg, 0, sizeof(initArg));
	initArg.priority = 120;

	SceCameraImportDialogMemoryJpegParam jpegParam;
	sce_paf_memset(&jpegParam, 0, sizeof(jpegParam));

	m_workMemId = sceKernelAllocMemBlock("SceGrpMsgCameraImportWorkMem",
					     0x0D808060u, 0x200000u, NULL);
	if (m_workMemId < 0)
		return MAIL_ERROR_GENERIC;

	m_outMemId = sceKernelAllocMemBlock("SceGrpMsgCameraImportOutputMem",
					    0x0C20D060u, 0x144000u, NULL);
	if (m_outMemId < 0)
		return MAIL_ERROR_GENERIC;

	if (sceKernelGetMemBlockBase(m_workMemId, &m_workBase) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceKernelGetMemBlockBase(m_outMemId, &m_outBase) < 0)
		return MAIL_ERROR_GENERIC;

	if (sceGxmMapMemory(m_workBase, 0x200000u,
			    SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE) < 0)
		return MAIL_ERROR_GENERIC;
	if (sceGxmMapMemory(m_outBase, 0x144000u,
			    SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE) < 0)
		return MAIL_ERROR_GENERIC;

	param.outputMode = 1;
	param.memJpegParam = &jpegParam;
	param.workingBuffer = m_workBase;
	param.workingBufferSize = 0x200000;
	param.availableResolution = 7;
	param.initialResolution = 2;
	param.availableDevice = 3;
	param.initialDevice = 2;
	param.rotationMode = 1;
	jpegParam.buffer = m_outBase;
	jpegParam.bufferSize = 0x144000;

	if (SceCommonDialog_FEBF87EB(&param, &initArg) != 0) {
		if (m_workMemId >= 0) {
			sceGxmUnmapMemory(m_workBase);
			sceKernelFreeMemBlock(m_workMemId);
			m_workMemId = -1;
			m_workBase = NULL;
		}
		if (m_outMemId >= 0) {
			sceGxmUnmapMemory(m_outBase);
			sceKernelFreeMemBlock(m_outMemId);
			m_outBase = NULL;
			m_outMemId = -1;
		}
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			7, 0, 0, intrusive_ptr<RefObj>(this));
		return MAIL_ERROR_GENERIC;
	}

	AddRef();
	Start();
	m_isOpen = true;
	return 0;
}

int32_t CameraImportDialog::CloseImpl()
{
	if (sceCameraImportDialogGetStatus() == 1) {
		sceCameraImportDialogAbort();
		return 0;
	}

	Cancel();
	Join();
	if (m_isOpen) {
		m_isOpen = false;
		sceCameraImportDialogTerm();
		if (m_workMemId >= 0) {
			sceGxmUnmapMemory(m_workBase);
			sceKernelFreeMemBlock(m_workMemId);
			m_workMemId = -1;
			m_workBase = NULL;
		}
		if (m_outMemId >= 0) {
			sceGxmUnmapMemory(m_outBase);
			sceKernelFreeMemBlock(m_outMemId);
			m_outBase = NULL;
			m_outMemId = -1;
		}
		Release();
	}
	return 0;
}

/* ============================================================================
 * ProgressDialog (0x8105590E..0x81055F44)
 * ============================================================================ */

int32_t ProgressDialog::Show(CommonGuiDialogLayout layout,
			     uint32_t msgId, uint32_t btnId,
			     int32_t okEventId, int32_t cancelEventId,
			     uint32_t delaySec, bool flag, int32_t requestId,
			     int32_t maxValue, int32_t labelMode)
{
	ProgressDialog *dlg = new ProgressDialog(layout,
						 msgId, btnId, okEventId, cancelEventId,
						 delaySec, maxValue, labelMode);
	if (dlg == NULL)
		return MAIL_ERROR_GENERIC;

	intrusive_ptr<ProgressDialog> guard(dlg);
	dlg->SetFlag(flag);
	dlg->m_requestId = requestId;
	return MailDialogBase::ShowDialog(intrusive_ptr<MailDialogBase>(dlg));
}

void ProgressDialog::UpdateProgress(const IDParam &requestId, int32_t value,
				    bool anim, bool closeOnDone)
{
	DialogManager *dlgMgr = PsnMailPlugin::GetInstance()->m_dialogMgr;
	intrusive_ptr<MailDialogBase> cur =
		(dlgMgr->m_overlayDialog.get() != NULL) ? dlgMgr->m_overlayDialog
							: dlgMgr->m_currentDialog;
	if (cur.get() == NULL)
		return;

	if (cur->m_requestId != (int32_t)requestId.GetIDHash())
		return;

	intrusive_ptr<ProgressDialog> pd = static_pointer_cast<ProgressDialog>(cur);
	if (pd->m_dialogId != -1) {
		ui::Widget *w = SceCommonGuiDialog_8947FC23(pd->m_dialogId, 18);
		if (w != NULL && w->IsInherit(ui::ProgressBar::TypeName())) {
			ui::ProgressBar *pb = static_cast<ui::ProgressBar *>(w);
			pb->SetValue(value, anim, ui::ProgressBar::BAR_FORE);
		}
	}
	if (closeOnDone)
		MailDialogBase::CloseDialogById(0x201);
}

int32_t ProgressDialog::OpenCommonDialog()
{
	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
	paf::wstring msg;
	paf::wstring btnText;

	if (m_msgId != 0) {
		const wchar_t *s = plugin->GetString(IDParam(m_msgId));
		if (s != NULL)
			msg = s;
	}
	if (m_btnId != 0) {
		const wchar_t *s = plugin->GetString(IDParam(m_btnId));
		if (s != NULL)
			btnText = s;
	}

	paf::wstring emptyTitle;
	int32_t dlgId = SceCommonGuiDialog_6CE14F66(plugin, emptyTitle, msg,
						    &m_layout, OnDialogButtonCb, this);
	if (dlgId >= 0) {
		AddRef();
		m_dialogId = dlgId;
		ui::Widget *dw = SceCommonGuiDialog_8947FC23(dlgId, 4);
		if (dw != NULL && dw->IsInherit(ui::Dialog::TypeName()))
			m_dialogWidget = static_cast<ui::Dialog *>(dw);
		else
			m_dialogWidget = NULL;

		if (btnText.size() != 0) {
			ui::Widget *bw = SceCommonGuiDialog_8947FC23(m_dialogId, 12);
			if (bw != NULL && bw->IsInherit(ui::Button::TypeName()))
				static_cast<ui::Button *>(bw)->SetString(btnText);
		}

		ui::Widget *pw = SceCommonGuiDialog_8947FC23(m_dialogId, 18);
		if (pw != NULL && pw->IsInherit(ui::ProgressBar::TypeName())) {
			ui::ProgressBar *pb = static_cast<ui::ProgressBar *>(pw);
			pb->SetLabelMode(static_cast<ui::ProgressBar::LabelMode>(m_labelMode));
			pb->SetMaxValue(m_maxValue);
			pb->SetMinValue(static_cast<int32_t>(0));
			pb->SetBarAnim(300.0f, 1);
		}
	}
	return dlgId;
}

int32_t ProgressDialog::OpenImpl(MailView *view)
{
	m_view = view;
	if (m_delaySec == 0)
		return OpenCommonDialog();

	ui::EventCBListener *cb = new ui::EventCBListener(OnDelayTimerCb, this);
	view->m_page->SetTimerListener(0x01000001, (float)m_delaySec * 1000.0f, cb);
	return 0;
}

int32_t ProgressDialog::CloseImpl()
{
	if (m_delaySec != 0) {
		ui::Widget *page = m_view->m_page;
		if (page != NULL)
			page->KillTimer(0x01000001);
	}

	if (m_dialogId != -1) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
		Release();
	}
	return 0;
}

void ProgressDialog::OnDialogButton(int32_t value, int32_t button)
{
	m_result = button;
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(6, (int64_t)GetDialogId(), 0, intrusive_ptr<RefObj>(NULL));

	switch (button) {
	case 0:
	case 3:
	case 5:
		if (m_cancelEventId != 0) {
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(m_cancelEventId, value, 0, intrusive_ptr<RefObj>(this));
		}
		break;
	case 1:
	case 2:
	case 4:
		if (m_okEventId != 0) {
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(m_okEventId, value, 0, intrusive_ptr<RefObj>(this));
		}
		break;
	default:
		break;
	}

	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(14, 0, 0, intrusive_ptr<RefObj>(NULL));
}

void ProgressDialog::OnDialogButtonCb(int32_t value, int32_t button, void *userData)
{
	if (userData != NULL)
		static_cast<ProgressDialog *>(userData)->OnDialogButton(value, button);
}

void ProgressDialog::OnDelayTimerCb(int32_t, paf::ui::Handler *,
				    paf::ui::Event *, void *userData)
{
	static_cast<ProgressDialog *>(userData)->OpenCommonDialog();
}

/* ============================================================================
 * NetCheckDialog (0x81055F44..0x81056198)
 * ============================================================================ */

int32_t NetCheckDialog::Show()
{
	NetCheckDialog *dlg = new NetCheckDialog();
	if (dlg == NULL)
		return MAIL_ERROR_GENERIC;
	return MailDialogBase::ShowDialog(intrusive_ptr<MailDialogBase>(dlg));
}

int32_t NetCheckDialog::AbortIfRunning()
{
	int32_t status = sceNetCheckDialogGetStatus();
	if (status == 1)
		return sceNetCheckDialogAbort();
	return status;
}

int32_t NetCheckDialog::OpenImpl(MailView *view)
{
	m_view = view;

	SceNetCheckDialogParam param;
	sceNetCheckDialogParamInit(&param);

	NetCheckDialogInitArg initArg;
	sceClibMemset(&initArg, 0, sizeof(initArg));
	initArg.enabled[0] = 1;
	initArg.enabled[1] = 1;
	initArg.useAgeRestriction = 0;
	initArg.cleared[0] = 0;
	initArg.cleared[1] = 0;
	param.mode = SCE_NETCHECK_DIALOG_MODE_PSN;

	int32_t ret = SceCommonDialog_243D6A36(&param, &initArg);
	if (ret == 0) {
		AddRef();
		MainThreadCallList::Register(OnUpdateCb, this);
		m_isRegistered = true;
	}
	return ret;
}

int32_t NetCheckDialog::CloseImpl()
{
	if (sceNetCheckDialogGetStatus() == 1) {
		sceNetCheckDialogAbort();
		return 0;
	}
	if (m_isRegistered) {
		m_isRegistered = false;
		MainThreadCallList::Unregister(OnUpdateCb, this);
		sceNetCheckDialogTerm();
		Release();
	}
	return 0;
}

void NetCheckDialog::OnUpdate()
{
	if (sceNetCheckDialogGetStatus() != 2)
		return;

	PsnMailPlugin::GetInstance()->m_dialogMgr->CloseDialog(0x202);

	SceNetCheckDialogResult result;
	sce_paf_memset(&result, 0, sizeof(result));
	int32_t ret = sceNetCheckDialogGetResult(&result);
	if (ret == 0)
		ret = result.result;
	m_result = ret;

	if (m_result != 2) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			47, (int64_t)result.result, 0, intrusive_ptr<RefObj>(this));
	}
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		7, 0, 0, intrusive_ptr<RefObj>(this));
	Close();
}

void NetCheckDialog::OnUpdateCb(void *arg)
{
	if (arg != NULL)
		static_cast<NetCheckDialog *>(arg)->OnUpdate();
}

/* ============================================================================
 * PhotoImportDialog (0x81056198..0x8105655C)
 * ============================================================================ */

int32_t PhotoImportDialog::Show()
{
	PhotoImportDialog *dlg = new PhotoImportDialog();
	if (dlg == NULL)
		return MAIL_ERROR_GENERIC;
	return MailDialogBase::ShowDialog(intrusive_ptr<MailDialogBase>(dlg));
}

int32_t PhotoImportDialog::GetImportedFilePath(
	intrusive_ptr<RefObj> obj, paf::string *outPath)
{
	intrusive_ptr<PhotoImportDialog> dlg = static_pointer_cast<PhotoImportDialog>(obj);
	if (dlg.get() != NULL && dlg->GetResult() != 0)
		return MAIL_ERROR_GENERIC;

	paf::string path = dlg->m_filePath;
	int32_t ret = CheckPhotoExportFile(path, false);
	if (ret != 0) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			10, ret, 0, intrusive_ptr<RefObj>(NULL));
		return ret;
	}

	*outPath = path;
	return 0;
}

int32_t PhotoImportDialog::OpenImpl(MailView *view)
{
	m_view = view;
	sce_paf_free(m_items);
	m_items = static_cast<ScePhotoImportDialogItemData *>(
		sce_paf_malloc(sizeof(ScePhotoImportDialogItemData)));
	if (m_items == NULL)
		return MAIL_ERROR_OUT_OF_MEMORY;

	ScePhotoImportDialogParam param;
	scePhotoImportDialogParamInit(&param);

	PhotoImportDialogInitArg initArg;
	sceClibMemset(&initArg, 0, sizeof(initArg));
	initArg.priority = 120;
	param.mode = SCE_PHOTOIMPORT_DIALOG_MODE_DEFAULT;
	param.visibleCategory = SCE_PHOTOIMPORT_DIALOG_CATEGORY_DEFAULT;
	param.itemCount = 1;
	param.itemData = m_items;

	int32_t ret = SceCommonDialog_452DA757(&param, &initArg);
	if (ret == 0) {
		AddRef();
		MainThreadCallList::Register(OnUpdateCb, this);
		m_isRegistered = true;
	}
	return ret;
}

int32_t PhotoImportDialog::CloseImpl()
{
	if (scePhotoImportDialogGetStatus() == 1) {
		scePhotoImportDialogAbort();
		return 0;
	}
	if (m_isRegistered) {
		m_isRegistered = false;
		MainThreadCallList::Unregister(OnUpdateCb, this);
		scePhotoImportDialogTerm();
		Release();
	}
	return 0;
}

void PhotoImportDialog::OnUpdate()
{
	if (scePhotoImportDialogGetStatus() != 2)
		return;

	ScePhotoImportDialogResult result;
	sce_paf_memset(&result, 0, sizeof(result));
	int32_t ret = scePhotoImportDialogGetResult(&result);
	if (ret != 0) {
		m_result = ret;
	} else {
		m_result = result.result;
		const char *path = reinterpret_cast<const char *>(m_items->fileData.fileName);
		if (path != NULL)
			m_filePath = path;
		else
			m_filePath.clear();
	}

	if (m_result != 2) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			48, m_result, 0, intrusive_ptr<RefObj>(this));
	}
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		7, 0, 0, intrusive_ptr<RefObj>(this));
	Close();
}

void PhotoImportDialog::OnUpdateCb(void *arg)
{
	if (arg != NULL)
		static_cast<PhotoImportDialog *>(arg)->OnUpdate();
}

/* ============================================================================
 * PhotoReviewDialog (0x8105655C..0x810568CA)
 * ============================================================================ */

PhotoReviewDialog::PhotoReviewDialog(const paf::string &filePath,
				     const paf::string &title, bool readOnly)
	: MailDialogBase()
	, m_isRegistered(false)
	, m_result(0)
	, m_filePath(filePath)
	, m_title(title)
	, m_memBlockId(-1)
	, m_memBase(NULL)
	, m_readOnly(readOnly)
{
}

int32_t PhotoReviewDialog::Show(const paf::string &filePath,
				const paf::string &title, bool readOnly)
{
	PhotoReviewDialog *dlg = new PhotoReviewDialog(filePath, title, readOnly);
	if (dlg == NULL)
		return MAIL_ERROR_GENERIC;
	return MailDialogBase::ShowDialog(intrusive_ptr<MailDialogBase>(dlg));
}

PhotoReviewDialog::~PhotoReviewDialog()
{
}

int32_t PhotoReviewDialog::OpenImpl(MailView *view)
{
	m_view = view;
	m_memBlockId = sceKernelAllocMemBlock("SceGrpMsgPhotoReviewMem",
					      0x0C20D060u, 0x600000u, NULL);
	if (m_memBlockId < 0)
		return m_memBlockId;

	int32_t ret = sceKernelGetMemBlockBase(m_memBlockId, &m_memBase);
	if (ret < 0)
		return ret;

	ScePhotoReviewDialogExportParam exportParam = { NULL };
	ScePhotoReviewDialogParam param;
	scePhotoReviewDialogParamInit(&param);

	PhotoReviewDialogInitArg initArg;
	sceClibMemset(&initArg, 0, sizeof(initArg));
	initArg.priority = 120;
	param.mode = m_readOnly ? SCE_PHOTOREVIEW_DIALOG_MODE_ONLY_REVIEW :
				  SCE_PHOTOREVIEW_DIALOG_MODE_DEFAULT;
	param.workMemory = m_memBase;
	param.workMemorySize = 0x600000;
	sce_paf_strncpy(reinterpret_cast<char *>(param.fileName), m_filePath.c_str(),
			sizeof(param.fileName));
	param.exportParam = &exportParam;
	exportParam.photoTitle = NULL;

	ret = SceCommonDialog_AC20DAF9(&param, &initArg);
	if (ret != 0) {
		if (m_memBlockId >= 0) {
			sceKernelFreeMemBlock(m_memBlockId);
			m_memBlockId = -1;
			m_memBase = NULL;
		}
	} else {
		AddRef();
		MainThreadCallList::Register(OnUpdateCb, this);
		m_isRegistered = true;
	}
	return ret;
}

int32_t PhotoReviewDialog::CloseImpl()
{
	if (scePhotoReviewDialogGetStatus() == 1) {
		scePhotoReviewDialogAbort();
		return 0;
	}
	if (m_isRegistered) {
		m_isRegistered = false;
		MainThreadCallList::Unregister(OnUpdateCb, this);
		scePhotoReviewDialogTerm();
		if (m_memBlockId >= 0) {
			sceKernelFreeMemBlock(m_memBlockId);
			m_memBlockId = -1;
			m_memBase = NULL;
		}
		Release();
	}
	return 0;
}

void PhotoReviewDialog::OnUpdate()
{
	if (scePhotoReviewDialogGetStatus() != 2)
		return;

	ScePhotoReviewDialogResult result;
	sce_paf_memset(&result, 0, sizeof(result));
	int32_t ret = scePhotoReviewDialogGetResult(&result);
	if (ret == 0)
		ret = result.result;
	m_result = ret;

	if (m_result != 2) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			49, m_result, 0, intrusive_ptr<RefObj>(this));
	}
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		7, 0, 0, intrusive_ptr<RefObj>(this));
	Close();
}

void PhotoReviewDialog::OnUpdateCb(void *arg)
{
	if (arg != NULL)
		static_cast<PhotoReviewDialog *>(arg)->OnUpdate();
}

/* ============================================================================
 * ProfileDialog (0x810568CA..0x81056C16)
 * ============================================================================ */

void ProfileDialog::OpenForAddress(intrusive_ptr<Address> address,
				   ui::ButtonBase *button)
{
	if (address.get() == NULL || button == NULL)
		return;

	PsnMailPlugin::GetInstance()->m_viewStack->GetCurrentView()->PauseInput();
	PsnMailPlugin::GetInstance()->m_viewStack->GetCurrentView()->DisableInputWithHeader();

	if (FriendSelectTask::Submit(
		    3, false, address,
		    PsnMailPlugin::GetInstance()->m_viewStack->GetCurrentView()->GetViewId()) == 0) {
		button->SetGlowAnim(7, true);
		button->SetTimerListener(0x01000001, 3000.0f,
					 new ui::EventCBListener(OnButtonGlowTimer, NULL));
	}
}

ProfileDialog::ProfileDialog(intrusive_ptr<Address> address)
	: MailDialogBase()
	, m_address(address)
	, m_isRegistered(false)
	, m_result(0)
{
}

int32_t ProfileDialog::OpenImpl(MailView *view)
{
	m_view = view;

	SceNpProfileDialogParam param;
	sceNpProfileDialogParamInit(&param);
	param.mode = 1;
	param.npid = m_address->m_npId;

	int32_t ret = SceCommonDialog_3D3F9AD6(&param);
	if (ret == 0) {
		AddRef();
		MainThreadCallList::Register(OnUpdateCb, this);
		m_isRegistered = true;
	}
	return ret;
}

int32_t ProfileDialog::CloseImpl()
{
	if (sceNpProfileDialogGetStatus() == 1) {
		sceNpProfileDialogAbort();
		return 0;
	}
	if (m_isRegistered) {
		m_isRegistered = false;
		MainThreadCallList::Unregister(OnUpdateCb, this);
		sceNpProfileDialogTerm();
		Release();
	}
	return 0;
}

void ProfileDialog::OnUpdate()
{
	if (sceNpProfileDialogGetStatus() != 2)
		return;

	if (FriendSelectTask::Submit(0, true, intrusive_ptr<RefObj>(NULL), 0) != 0)
		return;

	SceNpProfileDialogResult result;
	sce_paf_memset(&result, 0, sizeof(result));
	int32_t ret = sceNpProfileDialogGetResult(&result);
	if (ret == 0)
		ret = result.result;
	m_result = ret;

	PsnMailPlugin::GetInstance()->m_viewStack->GetCurrentView()->EnableInputWithHeader();

	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		7, 0, 0, intrusive_ptr<RefObj>(this));
	Close();
}

void ProfileDialog::OnUpdateCb(void *arg)
{
	if (arg != NULL)
		static_cast<ProfileDialog *>(arg)->OnUpdate();
}

} /* namespace mail */
