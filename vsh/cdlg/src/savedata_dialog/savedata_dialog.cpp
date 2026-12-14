/*
 * SceSaveDataDialogPlugin: SaveDataDialog controller and dialog flow (0x81004674..0x81009E2C).
 */
#include <stddef.h>
#include <scetypes.h>
#include <vsh/app/common/include/apputil/apputil_internal.h>
#include <kernel/appmgr.h>
#include <kernel/appmgr_savedata.h>
#include <std/stdio.h>
#include <std/string.h>
#include <math/math.h>
#include <plugin.h>
#include <framework.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <common/encoded_string.h>
#include <common/transition.h>
#include <widget/core/event.h>
#include <widget/w_box.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_progress_bar.h>
#include "../msg_dialog/msg_dialog_util.h"
#include "savedata_dialog_ctrl.h"
#include "savedata_list_view.h"

using namespace paf;

/* Widget, page, template, and resource hashes */
static const SceUInt32 kHeaderTmplStyle0Hash = 0x0D61C96Eu;
static const SceUInt32 kHeaderTmplStyle1Hash = 0x80D6CAF1u;
static const SceUInt32 kHeaderTmplStyle2Hash = 0xCC4BA2AEu;
static const SceUInt32 kSlotHeaderWidgetHash = 0xB7F05FE3u;
static const SceUInt32 kButtonAreaWidgetHash = 0x4A66D541u;
static const SceUInt32 kTitleTextWidgetHash = 0x20D4DC09u;
static const SceUInt32 kCancelButtonWidgetHash = 0x1B5E327Fu;
static const SceUInt32 kNoDataMsgWidgetHash = 0x5D6025FAu;
static const SceUInt32 kSlotTitleWidgetHash = 0x66203B6Bu;
static const SceUInt32 kEmptyTitleWidgetHash = 0x6A57ADB1u;
static const SceUInt32 kDateSizeWidgetHash = 0xFD4C128Au;
static const SceUInt32 kSubTitleWidgetHash = 0xD9E94EA7u;
static const SceUInt32 kHeaderIconWidgetHash = 0x7EAFFE65u;
static const SceUInt32 kBgPageNewSdkHash = 0x84629321u;
static const SceUInt32 kBgPageOldSdkHash = 0x9573096Eu;
static const SceUInt32 kListPageFixedHash = 0x5FCD170Eu;
static const SceUInt32 kListPageListHash = 0x7E7AB560u;
static const SceUInt32 kListPageChild1Hash = 0xE72FDD61u;
static const SceUInt32 kListPageChild2Hash = 0xC3E20ECFu;
static const SceUInt32 kHeaderPageOpenHash = 0xA9A30734u;
static const SceUInt32 kHeaderPageCloseHash = 0x8E7551ECu;
static const SceUInt32 kDefaultIconEmptyHash = 0x232BFBB9u;
static const SceUInt32 kDefaultIconNormalHash = 0x850A3D14u;

static const SceInt32 kEventButtonDecide = 0x10000008;
static const SceInt32 kCloseTimerId = 0x01000001;
static const SceInt32 kErrorAlreadyOpened = -2146432221;	/* 0x80100B23 */
static const SceInt32 kErrorAppUtilAlreadyMounted = -2146433533; /* 0x80100603 */
static const SceInt32 kAppUtilMountTypePspSaveData = 202;

static SaveDataDialog *s_dialogInstance = NULL;
static SceInt32 s_isClosing = 0;

/* Resource string table indexed by [messageRow][dispType (1=SAVE, 2=LOAD, 3=DELETE)] */
static const SceUInt32 s_dispTypeStrTable[15][4] = {
	{ 0x00000000u, 0x3928B074u, 0xDF5C87C2u, 0xF1811D32u }, /* 0: default list title */
	{ 0x00000000u, 0xE385CA9Bu, 0xA87F8405u, 0x6E27AEA7u }, /* 1: sysmsg 2 CONFIRM */
	{ 0x00000000u, 0xD4124B4Cu, 0x1FA2F412u, 0xC0DC8778u }, /* 2: sysmsg 6 FINISHED */
	{ 0x00000000u, 0x5DA6CA98u, 0x5DA6CA98u, 0x5DA6CA98u }, /* 3: sysmsg 3 OVERWRITE */
	{ 0x00000000u, 0xEB243C4Cu, 0xEDAF5B81u, 0x632B6733u }, /* 4: sysmsg 5 WAIT (sdk < 2) */
	{ 0x00000000u, 0x461CAB40u, 0xEDAF5B81u, 0x632B6733u }, /* 5: sysmsg 5 WAIT (sdk >= 2) */
	{ 0x00000000u, 0x5A036228u, 0x88A7E424u, 0xC51AA4A4u }, /* 6: error default message */
	{ 0x00000000u, 0x8F12F051u, 0x40F5DE7Eu, 0x856D442Cu }, /* 7: sysmsg 7 */
	{ 0x00000000u, 0xC8FAD0B6u, 0xC8FAD0B6u, 0xC8FAD0B6u }, /* 8: sysmsg 8 CORRUPTED */
	{ 0x00000000u, 0x6C015092u, 0x6C015092u, 0x6C015092u }, /* 9: sysmsg 1 NODATA */
	{ 0x00000000u, 0x5BCB9248u, 0x5BCB9248u, 0x5BCB9248u }, /* 10: sysmsg 4 NOSPACE */
	{ 0x00000000u, 0xF9106F83u, 0xF9106F83u, 0xF9106F83u }, /* 11: sysmsg 9 NOSPACE_CONT */
	{ 0x00000000u, 0x168C16F5u, 0x168C16F5u, 0x168C16F5u }, /* 12: sysmsg 10 */
	{ 0x00000000u, 0x1AC16F95u, 0x1AC16F95u, 0x1AC16F95u }, /* 13: sysmsg 11 */
	{ 0x00000000u, 0x1B884F44u, 0x1B884F44u, 0x1B884F44u }  /* 14: sysmsg 12 custom */
};

/* Custom CommonGuiDialog layout used by system message type 12 */
static const CommonGuiDialogPage s_customDialogPage = {
	{ 0x3A918C2Cu, 0x438C7285u, 0x0F8CF7F4u }
};

static const CommonGuiDialogButton s_customDialogButtons[] = {
	{ 12, 0x805BECA6u, 2, 0x20413274u },
	{ 0, 0, 0, 0 }
};

static const ui::Dialog::PartsList s_customDialogParts[] = {
	{ 1, IDParam(0xD0791765u) },
	{ 12, IDParam(0x5049F5E4u) },
	{ 0, IDParam() }
};

static const CommonGuiDialogLayout s_customDialogLayout = {
	&s_customDialogPage,
	s_customDialogParts,
	s_customDialogButtons
};

struct SysMsgNotificationEntry {
	SceInt32 sysMsgType;
	const char *label;
};

static const SysMsgNotificationEntry s_sysMsgNotifications[] = {
	{ 4, "NOSPACE" },
	{ 9, "NOSPC_CONTINUABLE" },
	{ 0, "" }
};

struct SaveDataSysMsgLayout {
	paf::wstring message;
	CommonGuiDialogLayout layout;
	SceInt32 soundId;
};

struct SaveDataProgressMsgLayout {
	paf::wstring message;
	CommonGuiDialogLayout layout;
};

/* --- CommonGuiDialog handlers --- */

class SaveDataLayoutButtonHandler : public CommonGuiDialogHandler {
public:
	SaveDataLayoutButtonHandler(SaveDataDialog *dialog,
		SaveDataDialogResultCallback cb, void *userData)
		: m_dialog(dialog), m_callback(cb), m_userData(userData)
	{
	}

	virtual ~SaveDataLayoutButtonHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		m_dialog->CloseGuiDialog(dialogId);
		if (m_dialog->m_callback != NULL)
			m_dialog->m_callback(0, m_dialog->m_mode, button,
				&m_dialog->m_slotInfo->m_displayInfo,
				m_dialog->m_callbackUserData);
	}

private:
	SaveDataDialog *m_dialog;
	SaveDataDialogResultCallback m_callback;
	void *m_userData;
};

class SaveDataErrorButtonHandler : public CommonGuiDialogHandler {
public:
	SaveDataErrorButtonHandler(SaveDataDialog *dialog,
		SaveDataDialogResultCallback cb, void *userData)
		: m_dialog(dialog), m_callback(cb), m_userData(userData)
	{
	}

	virtual ~SaveDataErrorButtonHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		m_dialog->CloseGuiDialog(dialogId);
		if (m_dialog->m_callback != NULL)
			m_dialog->m_callback(0, m_dialog->m_mode, button,
				&m_dialog->m_slotInfo->m_displayInfo,
				m_dialog->m_callbackUserData);
	}

private:
	SaveDataDialog *m_dialog;
	SaveDataDialogResultCallback m_callback;
	void *m_userData;
};

class SaveDataLayoutOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	SaveDataLayoutOpenHandler(SaveDataDialog *dialog, void *userData)
		: m_dialog(dialog), m_userData(userData)
	{
	}

	virtual ~SaveDataLayoutOpenHandler() {}

	virtual void operator()(SceInt32 dialogId)
	{
		if (s_dialogInstance == NULL)
			return;

		m_dialog->m_guiDialogOpened = 1;
		bool showHeader = false;
		if (m_dialog->m_slotInfo.get() != NULL) {
			SceInt32 sdkLevel = GetSaveDataSdkVersionLevel();
			if (sdkLevel >= 3) {
				showHeader = (m_dialog->m_slotInfo->m_vitaEntry.slotId != -1) ||
					!m_dialog->m_slotInfo->m_pspDirName.empty();
			} else {
				showHeader = (m_dialog->m_slotInfo->m_vitaEntry.slotId != -1);
			}
		}

		if (showHeader) {
			m_dialog->SetHeaderVisible(true);
			ui::Widget *heading = SceCommonGuiDialog_8947FC23(dialogId, 6);
			if (heading != NULL) {
				heading->SetMetaAlpha_core(0.0f);
				heading->SetMetaAlpha(1.0f, new Timer(200.0f, 4, false, -1, NULL),
					ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
				ui::Box *box = static_cast<ui::Box *>(heading->m_parent);
				if (box != NULL) {
					ui::Box::LayoutVars vars = box->GetLayoutVars();
					float minH = 120.0f;
					if (GetSaveDataSdkVersionLevel() >= 3)
						minH = (m_dialog->m_mode == SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR)
							? 176.0f : 136.0f;
					vars.min_size = math::v4(0.0f, minH, 0.0f, 0.0f);
					box->SetLayoutVars(vars);
				}
			}
		} else {
			m_dialog->SetHeaderVisible(false);
		}

		m_dialog->ShowGuiDialogPart(1);
		m_dialog->PlayHeaderTransition();
		if (m_dialog->m_mode == SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR)
			m_dialog->ResetProgressBar();
	}

private:
	SaveDataDialog *m_dialog;
	void *m_userData;
};

class SaveDataErrorOpenHandler : public CommonGuiMessageDialogOpenHandler {
public:
	SaveDataErrorOpenHandler(SaveDataDialog *dialog, void *userData)
		: m_dialog(dialog), m_userData(userData)
	{
	}

	virtual ~SaveDataErrorOpenHandler() {}

	virtual void operator()(CommonGuiMessageDialogParam *param)
	{
		(void)param;
	}

private:
	SaveDataDialog *m_dialog;
	void *m_userData;
};

/* --- SaveDataDialog methods --- */

void SaveDataDialog::OpenHeaderTemplate(void)
{
	if (m_headerTemplateOpened)
		return;

	SceInt32 itemStyle = 0;
	if (GetSaveDataSdkVersionLevel() < 3 && m_slotList.get() != NULL)
		itemStyle = m_slotList->m_itemStyle;

	SceUInt32 tmplHash = kHeaderTmplStyle0Hash;
	if (itemStyle == 1)
		tmplHash = kHeaderTmplStyle1Hash;
	else if (itemStyle == 2)
		tmplHash = kHeaderTmplStyle2Hash;

	ui::Widget *slotHeader = m_headerPage->FindChild(IDParam(kSlotHeaderWidgetHash), 0);
	if (slotHeader != NULL) {
		Plugin::TemplateOpenParam opt;
		g_saveDataDialogPlugin->TemplateOpen(slotHeader, IDParam(tmplHash), opt);
		m_headerTemplateOpened = true;
	}
}

void SaveDataDialog::SetViewMode(SceInt32 viewMode)
{
	ui::Widget *btnArea = m_headerPage->FindChild(IDParam(kButtonAreaWidgetHash), 0);
	ui::Widget *titleText = m_headerPage->FindChild(IDParam(kTitleTextWidgetHash), 0);
	ui::Widget *cancelBtn = m_bgPage->FindChild(IDParam(kCancelButtonWidgetHash), 0);
	ui::Widget *slotHeader = m_headerPage->FindChild(IDParam(kSlotHeaderWidgetHash), 0);
	ui::Widget *noDataMsg = m_headerPage->FindChild(IDParam(kNoDataMsgWidgetHash), 0);

	if (m_listView != NULL)
		m_listView->Hide();
	if (noDataMsg != NULL)
		noDataMsg->Hide(0xff, NULL, NULL, 0.0f);

	if (viewMode == 0 || viewMode == 3) {
		if (slotHeader != NULL)
			slotHeader->Hide(0xff, NULL, NULL, 0.0f);
		if (btnArea != NULL)
			btnArea->Hide(0xff, NULL, NULL, 0.0f);
		if (titleText != NULL)
			titleText->Hide(0xff, NULL, NULL, 0.0f);
		if (cancelBtn != NULL) {
			cancelBtn->Hide(0xff, NULL, NULL, 0.0f);
			cancelBtn->AddEventListener(kEventButtonDecide,
				new ui::EventCBListener(NULL, this), true);
		}
	} else if (viewMode == 1 || viewMode == 2) {
		if (viewMode == 1 && m_listView != NULL)
			m_listView->Show();
		if (slotHeader != NULL)
			slotHeader->Hide(0xff, NULL, NULL, 0.0f);
		if (btnArea != NULL)
			btnArea->Show(0xff, NULL, NULL, 0.0f);
		if (titleText != NULL)
			titleText->Show(0xff, NULL, NULL, 0.0f);
		if (cancelBtn != NULL) {
			cancelBtn->Show(0xff, NULL, NULL, 0.0f);
			cancelBtn->AddEventListener(kEventButtonDecide,
				new ui::EventCBListener(OnCancelButtonDecide, this), true);
		}
	}
}

void SaveDataDialog::UpdateVitaHeaderText(const SaveDataSlotDisplayInfo *info)
{
	ui::Widget *titleW = m_headerPage->FindChild(IDParam(kSlotTitleWidgetHash), 0);
	ui::Widget *emptyTitleW = m_headerPage->FindChild(IDParam(kEmptyTitleWidgetHash), 0);
	ui::Widget *dateSizeW = m_headerPage->FindChild(IDParam(kDateSizeWidgetHash), 0);
	ui::Widget *subTitleW = m_headerPage->FindChild(IDParam(kSubTitleWidgetHash), 0);

	if (info == NULL || info->existState == 0) {
		if (titleW != NULL)
			titleW->SetString(paf::wstring(L""));
		if (emptyTitleW != NULL)
			emptyTitleW->SetString(paf::wstring(L""));
		if (dateSizeW != NULL)
			dateSizeW->SetString(paf::wstring(L""));
		if (subTitleW != NULL)
			subTitleW->SetString(paf::wstring(L""));
		return;
	}

	paf::wstring dateSize;
	FormatModifiedTimeAndSize(&dateSize, &info->modifiedTime, info->sizeKiB);

	if (info->existState == 1) {
		if (titleW != NULL)
			titleW->SetString(paf::wstring(info->title.c_str()));
		if (emptyTitleW != NULL)
			emptyTitleW->SetString(paf::wstring(L""));
		if (dateSizeW != NULL)
			dateSizeW->SetString(dateSize);
		if (subTitleW != NULL)
			subTitleW->SetString(paf::wstring(info->subTitle.c_str()));
	} else {
		if (titleW != NULL)
			titleW->SetString(paf::wstring(L""));
		if (emptyTitleW != NULL)
			emptyTitleW->SetString(paf::wstring(info->title.c_str()));
		if (dateSizeW != NULL)
			dateSizeW->SetString(paf::wstring(L""));
		if (subTitleW != NULL)
			subTitleW->SetString(paf::wstring(L""));
	}
}

void SaveDataDialog::ClearHeaderIcon(void)
{
	ui::Widget *iconW = m_headerPage->FindChild(IDParam(kHeaderIconWidgetHash), 0);
	if (iconW != NULL) {
		PluginJobQueue::CancelSlotJob(PluginJobQueue::SLOT_IMAGE_DECODE);
		intrusive_ptr<graph::Surface> emptySurf;
		iconW->SetTexture(emptySurf);
	}
}

void SaveDataDialog::SetTitleText(const SceChar8 *titleUtf8)
{
	ui::Widget *titleW = m_headerPage->FindChild(IDParam(kTitleTextWidgetHash), 0);
	if (titleW == NULL)
		return;

	if (titleUtf8 != NULL) {
		common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, (const char *)titleUtf8,
			common::EncodedString::Encoding_Utf8);
		const wchar_t *wstr = ScePafMisc_53948F03(&enc);
		titleW->SetString(paf::wstring(wstr != NULL ? wstr : L""));
		ScePafMisc_B45A7521(&enc);
	} else {
		const wchar_t *resStr = g_saveDataDialogPlugin->GetString(
			IDParam(s_dispTypeStrTable[0][m_dispType]));
		titleW->SetString(paf::wstring(resStr != NULL ? resStr : L""));
	}
}

SceInt32 SaveDataDialog::SetupVita(const SceSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData)
{
	if (m_guiDialogId != -1)
		return kErrorAlreadyOpened;

	m_mode = param->mode;
	if (param->dispType != 0)
		m_dispType = param->dispType;
	m_callback = callback;
	m_callbackUserData = userData;

	ParseSubDirConfig(param->slotConfParam, &m_srcSubDir, &m_dstSubDir);
	ParseMountPointConfig(param->slotConfParam, &m_mountPointId);

	const SceAppUtilSaveDataSlot *targetSlot = NULL;
	switch (param->mode) {
	case SCE_SAVEDATA_DIALOG_MODE_FIXED:
		targetSlot = &param->fixedParam->targetSlot;
		if (targetSlot != NULL)
			m_targetSlotId = targetSlot->id;
		break;
	case SCE_SAVEDATA_DIALOG_MODE_LIST:
		SetTitleText(param->listParam->listTitle);
		if (m_slotList.get() == NULL) {
			m_slotList.reset(new SaveDataSlotList(param->listParam));
			if (m_slotList.get() == NULL)
				return SAVEDATA_DIALOG_ERROR_NOT_READY;
			m_slotList->SetVitaFocus(param->listParam->focusPos,
				param->listParam->focusId);
		}
		m_slotList->SetSlotConfig(param->slotConfParam);
		break;
	case SCE_SAVEDATA_DIALOG_MODE_USER_MSG:
		targetSlot = &param->userMsgParam->targetSlot;
		if (targetSlot != NULL)
			m_targetSlotId = targetSlot->id;
		break;
	case SCE_SAVEDATA_DIALOG_MODE_SYSTEM_MSG:
		targetSlot = &param->sysMsgParam->targetSlot;
		if (targetSlot != NULL)
			m_targetSlotId = targetSlot->id;
		break;
	case SCE_SAVEDATA_DIALOG_MODE_ERROR_CODE:
		targetSlot = &param->errorCodeParam->targetSlot;
		if (targetSlot != NULL)
			m_targetSlotId = targetSlot->id;
		break;
	case SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR:
		targetSlot = &param->progBarParam->targetSlot;
		if (targetSlot != NULL)
			m_targetSlotId = targetSlot->id;
		break;
	default:
		break;
	}

	if (m_slotInfo.get() != NULL) {
		if (targetSlot != NULL && targetSlot->id != m_slotInfo->m_vitaEntry.slotId) {
			ClearHeaderIcon();
			UpdateVitaHeaderText(NULL);
		}
		m_slotInfo->InitFromTargetSlot(targetSlot);
	} else {
		m_slotInfo.reset(new SaveDataSlotInfo(targetSlot));
		if (m_slotInfo.get() == NULL)
			return SAVEDATA_DIALOG_ERROR_NOT_READY;
	}

	if (m_mode == SCE_SAVEDATA_DIALOG_MODE_LIST) {
		SetViewMode(1);
		OpenHeaderTemplate();
		if (m_listView != NULL) {
			if (m_slotList->m_validCount == 0) {
				ui::Widget *noData = m_headerPage->FindChild(
					IDParam(kNoDataMsgWidgetHash), 0);
				if (noData != NULL)
					noData->Show(0xff, NULL, NULL, 0.0f);
			}
		} else {
			Job_GetSaveDataList *job = new Job_GetSaveDataList(
				m_mountPointId, m_slotList, OnVitaSlotListLoaded,
				this, PluginJobQueue::Instance());
			job->Enqueue();
		}
	} else {
		SetViewMode(m_mode == SCE_SAVEDATA_DIALOG_MODE_FIXED ? 0 : 3);
		OpenHeaderTemplate();
		const SceAppUtilSaveDataSlotEmptyParam *emptyParam =
			(targetSlot != NULL) ? targetSlot->emptyParam : NULL;
		Job_GetSaveDataInfo *job = new Job_GetSaveDataInfo(
			m_mountPointId, m_targetSlotId, emptyParam,
			OnVitaSlotInfoLoaded, this, PluginJobQueue::Instance());
		job->Enqueue();
	}

	return 0;
}

void SaveDataDialog::AdjustTitleFontForSdk(void)
{
	if (GetSaveDataSdkVersionLevel() == 0)
		return;

	ui::Widget *titleW = m_headerPage->FindChild(IDParam(kTitleTextWidgetHash), 0);
	if (titleW != NULL) {
		scePafWidgetSetFontSize(titleW, 32.0f, graph::TextStyleAttribute_Point, 0, 0);
		static_cast<ui::Text *>(titleW)->SetStyleAttribute(
			(graph::TextStyleAttribute)4, 0, 0, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		titleW->SetPos(math::v4(0.0f, 224.0f, 0.0f, 0.0f), NULL,
			ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}
}

void SaveDataDialog::OpenPages(void)
{
	Plugin::PageOpenParam openParam;
	if (GetSaveDataSdkVersionLevel() != 0)
		m_bgPage = g_saveDataDialogPlugin->PageOpen(IDParam(kBgPageNewSdkHash), openParam);
	else
		m_bgPage = g_saveDataDialogPlugin->PageOpen(IDParam(kBgPageOldSdkHash), openParam);

	SceUInt32 listPageHash = (m_mode == SCE_SAVEDATA_DIALOG_MODE_LIST)
		? kListPageListHash : kListPageFixedHash;
	m_listPage = g_saveDataDialogPlugin->PageOpen(IDParam(listPageHash), openParam);
	if (m_listPage != NULL) {
		ui::Widget *child1 = m_listPage->FindChild(IDParam(kListPageChild1Hash), 0);
		if (child1 != NULL)
			child1->Hide(0xff, NULL, NULL, 0.0f);
		ui::Widget *child2 = m_listPage->FindChild(IDParam(kListPageChild2Hash), 0);
		if (child2 != NULL)
			child2->Hide(0xff, NULL, NULL, 0.0f);
	}

	openParam.overwrite_draw_priority = 7;
	m_headerPage = g_saveDataDialogPlugin->PageOpen(IDParam(kHeaderPageOpenHash), openParam);
	sce_paf_memset(m_pspMountRoot, 0, sizeof(m_pspMountRoot));
}

SaveDataDialog::SaveDataDialog(const SceSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData)
	: m_pspRootMounted(false),
	  m_targetSlotId(SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID),
	  m_targetPspDirName(),
	  m_callback(callback),
	  m_callbackUserData(userData),
	  m_slotInfo(),
	  m_slotList(),
	  m_listView(NULL),
	  m_mode(param->mode),
	  m_dispType(param->dispType),
	  m_bgPage(NULL),
	  m_unusedPage(NULL),
	  m_listPage(NULL),
	  m_headerPage(NULL),
	  m_guiDialogId(-1),
	  m_guiDialogOpened(0),
	  m_progressRate(0),
	  m_unusedFlag(0),
	  m_srcSubDir(""),
	  m_dstSubDir(""),
	  m_mountPointId(0),
	  m_headerTemplateOpened(false)
{
	s_isClosing = 0;
	m_targetPspDirName.assign((const char *)NULL, 0);
	OpenPages();
	AdjustTitleFontForSdk();
	SetupVita(param, callback, userData);
}

SaveDataDialog::SaveDataDialog(const ScePspSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData)
	: m_pspRootMounted(false),
	  m_targetSlotId(SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID),
	  m_targetPspDirName(),
	  m_callback(callback),
	  m_callbackUserData(userData),
	  m_slotInfo(),
	  m_slotList(),
	  m_listView(NULL),
	  m_mode(param->mode),
	  m_dispType((SceSaveDataDialogType)param->dispType),
	  m_bgPage(NULL),
	  m_unusedPage(NULL),
	  m_listPage(NULL),
	  m_headerPage(NULL),
	  m_guiDialogId(-1),
	  m_guiDialogOpened(0),
	  m_progressRate(0),
	  m_unusedFlag(0),
	  m_srcSubDir(""),
	  m_dstSubDir(""),
	  m_mountPointId(0),
	  m_headerTemplateOpened(false)
{
	s_isClosing = 0;
	m_targetPspDirName.assign((const char *)NULL, 0);
	OpenPages();
	AdjustTitleFontForSdk();
}

SaveDataDialog::~SaveDataDialog()
{
	m_slotInfo.reset();
	m_slotList.reset();

	if (m_listView != NULL) {
		delete m_listView;
		m_listView = NULL;
	}

	if (m_bgPage != NULL) {
		Plugin::PageCloseParam closeParam;
		g_saveDataDialogPlugin->PageClose(IDParam(kBgPageOldSdkHash), closeParam);
		m_bgPage = NULL;
	}

	if (m_unusedPage != NULL)
		m_unusedPage = NULL;

	if (m_listPage != NULL) {
		bool isListPage = (m_listPage->m_name.GetIDHash() == kListPageListHash);
		if (isListPage) {
			Plugin::PageCloseParam closeParam;
			g_saveDataDialogPlugin->PageClose(IDParam(kListPageListHash), closeParam);
		} else {
			Plugin::PageCloseParam closeParam;
			g_saveDataDialogPlugin->PageClose(IDParam(kListPageFixedHash), closeParam);
		}
		m_listPage = NULL;
	}

	if (m_headerPage != NULL) {
		Plugin::PageCloseParam closeParam;
		g_saveDataDialogPlugin->PageClose(IDParam(kHeaderPageCloseHash), closeParam);
		m_headerPage = NULL;
	}

	PluginJobQueue::CancelAllJobs();
	s_isClosing = 1;
}

SceInt32 SaveDataDialog::SetupPsp(const ScePspSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData)
{
	if (m_guiDialogId != -1)
		return kErrorAlreadyOpened;

	m_mode = param->mode;
	if (param->dispType != 0) {
		if (param->dispType != 1)
			return SAVEDATA_DIALOG_ERROR_INTERNAL;
		m_dispType = SCE_SAVEDATA_DIALOG_TYPE_LOAD;
	}

	m_callback = callback;
	m_callbackUserData = userData;

	if (!m_pspRootMounted) {
		char mountRoot[16];
		SceInt32 mountRet = SceAppUtil_C3CB128B(kAppUtilMountTypePspSaveData, mountRoot);
		if (mountRet != 0 && mountRet != kErrorAppUtilAlreadyMounted)
			return mountRet;
		sce_paf_strncpy(m_pspMountRoot, mountRoot, sizeof(m_pspMountRoot));
		m_pspRootMounted = true;
	}

	const char *targetDir = NULL;
	switch (param->mode) {
	case SCE_SAVEDATA_DIALOG_MODE_FIXED:
		targetDir = (const char *)param->fixedParam->targetDirName.data;
		if (targetDir != NULL)
			m_targetPspDirName.assign(targetDir, sce_paf_strlen(targetDir));
		break;
	case SCE_SAVEDATA_DIALOG_MODE_LIST:
		SetTitleText(param->listParam->listTitle);
		if (m_slotList.get() == NULL) {
			m_slotList.reset(new SaveDataSlotList(param->listParam));
			if (m_slotList.get() == NULL)
				return SAVEDATA_DIALOG_ERROR_NOT_READY;
			m_slotList->SetPspFocus(param->listParam->focusPos,
				(const char *)param->listParam->focusDirName.data);
		}
		break;
	case SCE_SAVEDATA_DIALOG_MODE_USER_MSG:
		targetDir = (const char *)param->userMsgParam->targetDirName.data;
		if (targetDir != NULL)
			m_targetPspDirName.assign(targetDir, sce_paf_strlen(targetDir));
		break;
	case SCE_SAVEDATA_DIALOG_MODE_SYSTEM_MSG:
		targetDir = (const char *)param->sysMsgParam->targetDirName.data;
		if (targetDir != NULL)
			m_targetPspDirName.assign(targetDir, sce_paf_strlen(targetDir));
		break;
	case SCE_SAVEDATA_DIALOG_MODE_ERROR_CODE:
		targetDir = (const char *)param->errorCodeParam->targetDirName.data;
		if (targetDir != NULL)
			m_targetPspDirName.assign(targetDir, sce_paf_strlen(targetDir));
		break;
	case SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR:
		targetDir = (const char *)param->progBarParam->targetDirName.data;
		if (targetDir != NULL)
			m_targetPspDirName.assign(targetDir, sce_paf_strlen(targetDir));
		break;
	default:
		break;
	}

	if (m_slotInfo.get() != NULL) {
		if (targetDir != NULL &&
		    sce_paf_strncmp(targetDir, m_slotInfo->m_pspDirName.c_str(), 32) != 0) {
			ClearHeaderIcon();
			UpdateVitaHeaderText(NULL);
		}
		size_t len = (targetDir != NULL) ? sce_paf_strlen(targetDir) : 0;
		m_slotInfo->m_pspDirName.assign(targetDir, len);
	} else {
		m_slotInfo.reset(new SaveDataSlotInfo(targetDir));
		if (m_slotInfo.get() == NULL)
			return SAVEDATA_DIALOG_ERROR_NOT_READY;
	}

	if (m_mode == SCE_SAVEDATA_DIALOG_MODE_LIST) {
		SetViewMode(1);
		OpenHeaderTemplate();
		if (m_listView != NULL) {
			if (m_slotList->m_validCount == 0) {
				ui::Widget *noData = m_headerPage->FindChild(
					IDParam(kNoDataMsgWidgetHash), 0);
				if (noData != NULL)
					noData->Show(0xff, NULL, NULL, 0.0f);
			}
		} else {
			Job_GetSaveDataPspInfoList *job = new Job_GetSaveDataPspInfoList(
				m_slotList, m_pspMountRoot, OnPspSlotListLoaded,
				this, PluginJobQueue::Instance());
			if (job == NULL)
				return SAVEDATA_DIALOG_ERROR_NOT_READY;
			job->Enqueue();
		}
	} else {
		SetViewMode(m_mode == SCE_SAVEDATA_DIALOG_MODE_FIXED ? 0 : 3);
		OpenHeaderTemplate();
		Job_GetSaveDataPspInfo *job = new Job_GetSaveDataPspInfo(
			m_pspMountRoot, targetDir, 0x7F, OnPspSlotInfoLoaded,
			this, PluginJobQueue::Instance());
		if (job != NULL)
			job->Enqueue();
	}

	return 0;
}

void SaveDataDialog::SetHeaderVisible(bool visible)
{
	ui::Widget *slotHeader = m_headerPage->FindChild(IDParam(kSlotHeaderWidgetHash), 0);
	if (slotHeader == NULL)
		return;

	if (visible)
		slotHeader->Show(0xff, NULL, NULL, 0.0f);
	else
		slotHeader->Hide(0xff, NULL, NULL, 0.0f);
}

void SaveDataDialog::CloseGuiDialog(SceInt32 dialogId)
{
	ui::Widget *slotHeader = m_headerPage->FindChild(IDParam(kSlotHeaderWidgetHash), 0);
	if (slotHeader != NULL)
		slotHeader->Hide(0xff, NULL, NULL, 0.0f);

	if (m_guiDialogId == dialogId) {
		SceCommonGuiDialog_BC311DC0(dialogId);
		m_guiDialogId = -1;
	}
}

SceInt32 SaveDataDialog::OpenLayoutDialog(const paf::wstring &message,
	const CommonGuiDialogLayout &layout)
{
	if (m_guiDialogId != -1)
		CloseGuiDialog(m_guiDialogId);

	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.resourcePlugin = g_saveDataDialogPlugin;
	dlgParam.text = message;
	dlgParam.layout = layout;
	sce_paf_memset(dlgParam.dimmerColor, 0, sizeof(dlgParam.dimmerColor));
	dlgParam.openHandler = new SaveDataLayoutOpenHandler(this, m_callbackUserData);
	dlgParam.handler = new SaveDataLayoutButtonHandler(this, m_callback, m_callbackUserData);

	m_guiDialogId = SceCommonGuiDialog_CCFCD9A6(&dlgParam);
	if (m_guiDialogId != -1) {
		ui::Widget *textPart = SceCommonGuiDialog_8947FC23(m_guiDialogId, 1);
		if (textPart != NULL)
			textPart->Hide(0xff, NULL, NULL, 0.0f);
	}
	m_guiDialogOpened = 0;
	return m_guiDialogId;
}

void SaveDataDialog::IncrementProgressBar(SceSaveDataDialogProgressBarTarget target,
	SceUInt32 rate)
{
	if (target != SCE_SAVEDATA_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT)
		return;

	ui::Widget *bar = SceCommonGuiDialog_8947FC23(m_guiDialogId, 18);
	m_progressRate = rate;
	if (bar != NULL && m_guiDialogOpened == 1)
		static_cast<ui::ProgressBar *>(bar)->SetValueAsync((SceInt32)rate, true,
			ui::ProgressBar::BAR_FORE);
}

void SaveDataDialog::SetProgressBarValue(SceSaveDataDialogProgressBarTarget target,
	SceUInt32 rate)
{
	if (target != SCE_SAVEDATA_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT)
		return;

	ui::Widget *bar = SceCommonGuiDialog_8947FC23(m_guiDialogId, 18);
	m_progressRate = rate;
	if (bar != NULL && m_guiDialogOpened == 1)
		static_cast<ui::ProgressBar *>(bar)->SetValueAsync((SceInt32)rate, false,
			ui::ProgressBar::BAR_FORE);
}

void SaveDataDialog::ResetProgressBar(void)
{
	SetProgressBarValue(SCE_SAVEDATA_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT, 0);
	IncrementProgressBar(SCE_SAVEDATA_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT, m_progressRate);
}

__attribute__((noinline)) void SaveDataDialog::ShowGuiDialogPart(SceInt32 partIndex)
{
	if (m_guiDialogId == -1)
		return;

	ui::Widget *part = SceCommonGuiDialog_8947FC23(m_guiDialogId, partIndex);
	if (part != NULL)
		part->Show(0xff, NULL, NULL, 0.0f);
}

void SaveDataDialog::PlayHeaderTransition(void)
{
	bool hasSlot = (m_slotInfo->m_vitaEntry.slotId != -1) ||
		!m_slotInfo->m_pspDirName.empty();
	SceUInt32 targetHash = hasSlot ? kSlotHeaderWidgetHash : kNoDataMsgWidgetHash;
	ui::Widget *target = m_headerPage->FindChild(IDParam(targetHash), 0);
	if (target == NULL)
		return;

	if (target->FindAnim(ui::Widget::ANIM_MOVE) != NULL) {
		target->KillAnim(ui::Widget::ANIM_MOVE);
		target->KillAnim(ui::Widget::ANIM_META_ALPHA);
	} else {
		target->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
	ScePafCommon_6CF3A3C8(0.0f, target, common::transition::Type_Popup1, true, false);
}

SceInt32 SaveDataDialog::OpenErrorDialog(SceInt32 errorCode)
{
	CommonGuiMessageDialogParam msgParam(errorCode);
	msgParam.buttonCount = 1;

	const wchar_t *defaultMsg = g_saveDataDialogPlugin->GetString(
		IDParam(s_dispTypeStrTable[6][s_dialogInstance->m_dispType]));
	if (defaultMsg != NULL)
		msgParam.message.assign(defaultMsg, sce_paf_wcslen(defaultMsg));

	if (m_guiDialogId != -1)
		CloseGuiDialog(m_guiDialogId);

	AppmgrNotificationRequest notif;
	sce_paf_memset(&notif, 0, sizeof(notif));
	sce_paf_snprintf((char *)notif.payload, sizeof(notif.payload),
		"SaveDataDialog:\nError Code - 0x%x", errorCode);
	sceAppMgrSendNotificationRequest(&notif, 1);

	m_guiDialogOpened = 0;
	msgParam.resourcePlugin = g_saveDataDialogPlugin;
	sce_paf_memset(msgParam.dimmerColor, 0, sizeof(msgParam.dimmerColor));
	msgParam.openHandler = new SaveDataErrorOpenHandler(this, m_callbackUserData);
	msgParam.handler = new SaveDataErrorButtonHandler(this, m_callback, m_callbackUserData);

	m_guiDialogId = SceCommonGuiDialog_20B141F1(&msgParam);
	PlayHeaderTransition();

	if (m_guiDialogId != -1) {
		ui::Widget *textPart = SceCommonGuiDialog_8947FC23(m_guiDialogId, 1);
		if (textPart != NULL)
			textPart->Hide(0xff, NULL, NULL, 0.0f);
	}

	m_guiDialogOpened = 1;
	bool showHeader = false;
	if (m_slotInfo.get() != NULL) {
		SceInt32 sdkLevel = GetSaveDataSdkVersionLevel();
		if (sdkLevel >= 3) {
			showHeader = (m_slotInfo->m_vitaEntry.slotId != -1) ||
				!m_slotInfo->m_pspDirName.empty();
		} else {
			showHeader = (m_slotInfo->m_vitaEntry.slotId != -1);
		}
	}

	if (showHeader) {
		SetHeaderVisible(true);
		ui::Widget *heading = SceCommonGuiDialog_8947FC23(m_guiDialogId, 6);
		if (heading != NULL) {
			heading->SetMetaAlpha_core(0.0f);
			heading->SetMetaAlpha(1.0f, new Timer(200.0f, 4, false, -1, NULL),
				ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			ui::Box *box = static_cast<ui::Box *>(heading->m_parent);
			if (box != NULL) {
				ui::Box::LayoutVars vars = box->GetLayoutVars();
				float minH = 120.0f;
				if (GetSaveDataSdkVersionLevel() >= 3)
					minH = (m_mode == SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR)
						? 176.0f : 136.0f;
				vars.min_size = math::v4(0.0f, minH, 0.0f, 0.0f);
				box->SetLayoutVars(vars);
			}
		}
	} else {
		SetHeaderVisible(false);
	}

	ShowGuiDialogPart(1);
	if (m_mode == SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR)
		ResetProgressBar();

	return m_guiDialogId;
}

SceInt32 SaveDataDialog::ShowSlotList(common::SharedPtr<SaveDataSlotList> slotList)
{
	if (m_listView == NULL)
		m_listView = new SaveDataListView(g_saveDataDialogPlugin, m_listPage);

	if (m_listView != NULL) {
		m_listView->m_pspMountRoot = m_pspMountRoot;
		m_listView->ShowList(slotList, OnListItemSelected, this);
	}
	return 0;
}

void SaveDataDialog::OnSlotUpdated(SceAppUtilSaveDataSlotId slotId)
{
	bool needRefresh = (m_slotInfo.get() != NULL &&
		m_slotInfo->m_vitaEntry.slotId == slotId);
	if (!needRefresh && m_slotList.get() != NULL)
		needRefresh = (m_slotList->FindEntryById(slotId) >= 0);

	if (!needRefresh)
		return;

	Job_GetSaveDataSlotParam *job = new Job_GetSaveDataSlotParam(
		m_mountPointId, slotId, OnSlotParamUpdated, this, PluginJobQueue::Instance());
	if (job != NULL)
		job->Enqueue();
}

void SaveDataDialog::StartHeaderIconDecode(ui::Widget *iconWidget, const paf::string &path,
	const void *buf, SceSize bufSize, SceInt32 texIndex,
	const intrusive_ptr<graph::Surface> &fallback)
{
	common::SharedPtr<SaveDataImageRequest> req(new SaveDataImageRequest());
	if (req.get() != NULL) {
		req->path = path;
		req->buffer = buf;
		req->bufferSize = bufSize;
	}

	Job_ImageDecode *job = new Job_ImageDecode(req, iconWidget, texIndex, fallback,
		PluginJobQueue::Instance());
	if (job == NULL)
		return;

	SaveDataImageDecodeOption opt;
	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.scale.h = 90;
	if (GetSaveDataSdkVersionLevel() >= 5) {
		opt.scale.w = 160;
		opt.resizeType = 1;
	} else {
		opt.scale.w = 90;
		opt.resizeType = 2;
	}
	job->SetOption(opt);
	job->Enqueue();
}

void SaveDataDialog::LoadHeaderIcon(const SaveDataSlotDisplayInfo *info)
{
	ui::Widget *iconW = m_headerPage->FindChild(IDParam(kHeaderIconWidgetHash), 0);
	if (iconW == NULL)
		return;

	if (info->existState == 0) {
		intrusive_ptr<graph::Surface> emptySurf;
		iconW->SetTexture(emptySurf);
		return;
	}

	paf::string rewrittenPath;
	RewriteSaveDataIconPath(&m_srcSubDir, &m_dstSubDir, m_mountPointId,
		info->iconPath.c_str(), &rewrittenPath);
	paf::string pathCopy(rewrittenPath.c_str());

	intrusive_ptr<graph::Surface> fallback;
	if (info->existState == 2)
		fallback = g_saveDataDialogPlugin->GetTexture(IDParam(kDefaultIconEmptyHash));
	else
		fallback = g_saveDataDialogPlugin->GetTexture(IDParam(kDefaultIconNormalHash));

	StartHeaderIconDecode(iconW, pathCopy, info->iconBuf, info->iconBufSize, -1, fallback);
}

void SaveDataDialog::UpdatePspHeaderText(const SaveDataSlotDisplayInfo *info)
{
	ui::Widget *titleW = m_headerPage->FindChild(IDParam(kSlotTitleWidgetHash), 0);
	ui::Widget *emptyTitleW = m_headerPage->FindChild(IDParam(kEmptyTitleWidgetHash), 0);
	ui::Widget *dateSizeW = m_headerPage->FindChild(IDParam(kDateSizeWidgetHash), 0);
	ui::Widget *subTitleW = m_headerPage->FindChild(IDParam(kSubTitleWidgetHash), 0);

	if (info == NULL || info->existState != 1) {
		if (titleW != NULL)
			titleW->SetString(paf::wstring(L""));
		if (emptyTitleW != NULL)
			emptyTitleW->SetString(paf::wstring(L""));
		if (dateSizeW != NULL)
			dateSizeW->SetString(paf::wstring(L""));
		if (subTitleW != NULL)
			subTitleW->SetString(paf::wstring(L""));
		return;
	}

	paf::wstring dateSize;
	FormatModifiedTimeAndSize(&dateSize, &info->modifiedTime, info->sizeKiB);

	paf::wstring titleClean = info->title;
	ReplaceNewlinesWithSpaces(&titleClean);
	paf::wstring subTitleClean = info->subTitle;
	ReplaceNewlinesWithSpaces(&subTitleClean);

	if (titleW != NULL)
		titleW->SetString(paf::wstring(titleClean.c_str()));
	if (emptyTitleW != NULL)
		emptyTitleW->SetString(paf::wstring(L""));
	if (dateSizeW != NULL)
		dateSizeW->SetString(dateSize);
	if (subTitleW != NULL)
		subTitleW->SetString(paf::wstring(subTitleClean.c_str()));
}

void SaveDataDialog::OnVitaSlotInfoLoaded(SceInt32 result, Job_GetSaveDataInfo *job,
	void *userData)
{
	SaveDataDialog *self = static_cast<SaveDataDialog *>(userData);
	if (s_isClosing != 0 || result == 1)
		return;

	if (result == -22) {
		result = 0;
	} else if (self->m_targetSlotId == job->m_slotId) {
		common::SharedPtr<SaveDataSlotInfo> slotInfo(self->m_slotInfo);
		job->CopyResultToSlotInfo(slotInfo);
		self->LoadHeaderIcon(&self->m_slotInfo->m_displayInfo);
		self->UpdateVitaHeaderText(&self->m_slotInfo->m_displayInfo);
	}

	if (self->m_mode == SCE_SAVEDATA_DIALOG_MODE_FIXED && self->m_callback != NULL)
		self->m_callback(result, self->m_mode, -1,
			&self->m_slotInfo->m_displayInfo, self->m_callbackUserData);
}

void SaveDataDialog::OnPspSlotInfoLoaded(SceInt32 result, Job_GetSaveDataPspInfo *job,
	void *userData)
{
	SaveDataDialog *self = static_cast<SaveDataDialog *>(userData);
	if (s_isClosing != 0 || result == 1)
		return;

	SceInt32 cbResult = result;
	if (result == -22) {
		cbResult = 0;
	} else if (result != 0) {
		if (GetSaveDataSdkVersionLevel() >= 4 &&
		    sce_paf_strncmp(self->m_targetPspDirName.c_str(),
				    job->m_dirName.c_str(), 32) == 0) {
			common::SharedPtr<SaveDataSlotInfo> slotInfo(self->m_slotInfo);
			job->CopyResultToSlotInfo(slotInfo);
		}
	} else if (sce_paf_strncmp(self->m_targetPspDirName.c_str(),
				   job->m_dirName.c_str(), 32) == 0) {
		common::SharedPtr<SaveDataSlotInfo> slotInfo(self->m_slotInfo);
		job->CopyResultToSlotInfo(slotInfo);
		self->LoadHeaderIcon(&self->m_slotInfo->m_displayInfo);
		self->UpdatePspHeaderText(&self->m_slotInfo->m_displayInfo);
	}

	if (self->m_mode == SCE_SAVEDATA_DIALOG_MODE_FIXED && self->m_callback != NULL)
		self->m_callback(cbResult, self->m_mode, -1,
			&self->m_slotInfo->m_displayInfo, self->m_callbackUserData);
}

void SaveDataDialog::OnSlotParamUpdated(SceInt32 result, Job_GetSaveDataSlotParam *job,
	void *userData)
{
	SaveDataDialog *self = static_cast<SaveDataDialog *>(userData);
	if (s_isClosing != 0 || result == 1)
		return;

	if (self->m_slotInfo.get() != NULL &&
	    self->m_slotInfo->m_vitaEntry.slotId == job->m_slotId) {
		self->m_slotInfo->SetSlotParam(&job->m_slotParam);
		if (result != 0) {
			self->m_slotInfo->m_vitaEntry.existState =
				(self->m_slotInfo->m_emptyParamPtr != NULL) ? 2 : 0;
		} else {
			self->m_slotInfo->m_vitaEntry.existState = 1;
		}

		SaveDataSlotDisplayInfo displayInfo;
		if (ConvertVitaSlotEntryToDisplayInfo(&self->m_slotInfo->m_vitaEntry,
						      &displayInfo) >= 0) {
			self->m_slotInfo->SetDisplayInfo(&displayInfo);
		}
		if (self->m_slotInfo->m_vitaEntry.existState != 0) {
			self->LoadHeaderIcon(&displayInfo);
			self->UpdateVitaHeaderText(&displayInfo);
		}
	}

	if (self->m_slotList.get() != NULL) {
		SceInt32 index = self->m_slotList->FindEntryById(job->m_slotId);
		if (index >= 0) {
			self->m_slotList->SetVitaSlotParam((SceUInt32)index, &job->m_slotParam);
			if (result == 0) {
				self->m_slotList->SetVitaExistState((SceUInt32)index, 1);
				if (self->m_listView != NULL)
					self->m_listView->UpdateItem(index);
			} else if (self->m_slotList->GetInputEmptyParam((SceUInt32)index) != NULL) {
				self->m_slotList->SetVitaExistState((SceUInt32)index, 2);
				if (self->m_listView != NULL)
					self->m_listView->UpdateItem(index);
			} else {
				self->m_slotList->SetVitaExistState((SceUInt32)index, 0);
				self->m_slotList->RemoveEntryAt((SceUInt32)index);
				if (self->m_listView != NULL) {
					self->m_listView->DeleteItem(index);
					self->m_listView->ShiftVitaEntriesFrom(index);
				}
				if (self->m_mode == SCE_SAVEDATA_DIALOG_MODE_LIST &&
				    self->m_slotList->m_validCount == 0) {
					ui::Widget *noData = self->m_headerPage->FindChild(
						IDParam(kNoDataMsgWidgetHash), 0);
					if (noData != NULL)
						noData->Show(0xff, NULL, NULL, 0.0f);
				}
			}
		}
	}
}

void SaveDataDialog::OnVitaSlotListLoaded(SceInt32 result,
	common::SharedPtr<SaveDataSlotList> list, void *userData)
{
	SaveDataDialog *self = static_cast<SaveDataDialog *>(userData);
	if (s_isClosing != 0 || result == 1)
		return;

	if (result >= 0) {
		if (list->m_validCount == 0) {
			ui::Widget *noData = self->m_headerPage->FindChild(
				IDParam(kNoDataMsgWidgetHash), 0);
			if (noData != NULL)
				noData->Show(0xff, NULL, NULL, 0.0f);
		}
		self->ShowSlotList(list);
	} else if (self->m_callback != NULL) {
		self->m_callback(result, self->m_mode, -1,
			&self->m_slotInfo->m_displayInfo, self->m_callbackUserData);
	}
}

void SaveDataDialog::OnListItemSelected(SceInt32 result,
	const SaveDataSlotDisplayInfo *info, void *userData)
{
	SaveDataDialog *self = static_cast<SaveDataDialog *>(userData);
	if (s_isClosing != 0 || result == 1)
		return;

	if (self->m_slotInfo.get() == NULL) {
		common::EncodedString enc;
		ScePafMisc_DCBA2BD4(&enc, info->dirName.c_str(),
			common::EncodedString::Encoding_Utf16);
		const char *utf8Dir = ScePafMisc_A7C6AF5C(&enc);
		self->m_slotInfo.reset(new SaveDataSlotInfo(utf8Dir));
		ScePafMisc_B45A7521(&enc);

		if (self->m_slotInfo.get() == NULL) {
			if (self->m_callback != NULL)
				self->m_callback(SAVEDATA_DIALOG_ERROR_NOT_READY, self->m_mode, -1,
					&self->m_slotInfo->m_displayInfo,
					self->m_callbackUserData);
			return;
		}
	}

	self->m_slotInfo->SetDisplayInfo(info);
	if (self->m_callback != NULL)
		self->m_callback(result, self->m_mode, -1,
			&self->m_slotInfo->m_displayInfo, self->m_callbackUserData);
}

void SaveDataDialog::OnCancelButtonDecide(SceInt32 eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	SaveDataDialog *self = static_cast<SaveDataDialog *>(userData);
	if (self != NULL && self->m_callback != NULL)
		self->m_callback(0, self->m_mode, 3,
			&self->m_slotInfo->m_displayInfo, self->m_callbackUserData);
}

void SaveDataDialog::OnCloseTimer(SceInt32 eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	SaveDataDialog *self = static_cast<SaveDataDialog *>(userData);
	if (self == NULL)
		return;

	self->CloseGuiDialog(self->m_guiDialogId);
	if (self->m_callback != NULL)
		self->m_callback(0, self->m_mode, -1,
			&self->m_slotInfo->m_displayInfo, self->m_callbackUserData);
}

void SaveDataDialog::OnPspSlotListLoaded(SceInt32 result,
	common::SharedPtr<SaveDataSlotList> list, void *userData)
{
	SaveDataDialog *self = static_cast<SaveDataDialog *>(userData);
	if (s_isClosing != 0 || result == 1)
		return;

	if (result >= 0) {
		if (list->m_validCount == 0) {
			ui::Widget *noData = self->m_headerPage->FindChild(
				IDParam(kNoDataMsgWidgetHash), 0);
			if (noData != NULL)
				noData->Show(0xff, NULL, NULL, 0.0f);
		}
		self->ShowSlotList(list);
	} else if (self->m_callback != NULL) {
		self->m_callback(result, self->m_mode, -1,
			&self->m_slotInfo->m_displayInfo, self->m_callbackUserData);
	}
}

/* --- System & progress message formatters --- */

static SceInt32 FormatSystemMessage(SceSaveDataDialogType dispType,
	SceSaveDataDialogSystemMessageType msgType, SceInt32 value, SaveDataSysMsgLayout *out)
{
	out->soundId = 0;
	SceUInt32 strHash = 0;

	switch (msgType) {
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NODATA:
		strHash = s_dispTypeStrTable[9][dispType];
		out->layout = SceCommonGuiDialog_AF75CA6D;
		out->soundId = 13;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_CONFIRM:
		strHash = s_dispTypeStrTable[1][dispType];
		out->layout = SceCommonGuiDialog_6CD802FC;
		out->soundId = 12;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_OVERWRITE:
		strHash = s_dispTypeStrTable[3][dispType];
		out->layout = SceCommonGuiDialog_6CD802FC;
		out->soundId = 12;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE:
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE_CONTINUABLE: {
		strHash = (msgType == SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE)
			? s_dispTypeStrTable[10][dispType]
			: s_dispTypeStrTable[11][dispType];
		out->layout = SceCommonGuiDialog_AF75CA6D;
		out->soundId = 13;

		paf::wstring sizeStr(L"");
		if (GetSaveDataSdkVersionLevel() >= 4) {
			SceInt32 cached = sceAppMgrSaveDataGetCachedRequiredSizeKiB();
			value = (cached >= 0) ? cached : 2048;
		}
		MsgDialogFormatSize(&sizeStr, (SceUInt32)value);
		const wchar_t *fmt = g_saveDataDialogPlugin->GetString(IDParam(strHash));
		out->message = MsgDialogFormat(fmt, sizeStr.c_str());
		return 0;
	}
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_PROGRESS:
		strHash = (GetSaveDataSdkVersionLevel() >= 2)
			? s_dispTypeStrTable[5][dispType]
			: s_dispTypeStrTable[4][dispType];
		out->layout = SceCommonGuiDialog_F8B2D7E1;
		out->soundId = 0;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_FINISHED:
		strHash = s_dispTypeStrTable[2][dispType];
		out->layout = SceCommonGuiDialog_AF75CA6D;
		out->soundId = 12;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_CONFIRM_CANCEL:
		strHash = s_dispTypeStrTable[7][dispType];
		out->layout = SceCommonGuiDialog_6CD802FC;
		out->soundId = 12;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_FILE_CORRUPTED:
		strHash = s_dispTypeStrTable[8][dispType];
		out->layout = SceCommonGuiDialog_AF75CA6D;
		out->soundId = 13;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NEED_MC_CONTINUE:
		strHash = s_dispTypeStrTable[12][dispType];
		out->layout = SceCommonGuiDialog_AF75CA6D;
		out->soundId = 13;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NEED_MC_OPERATION:
		strHash = s_dispTypeStrTable[13][dispType];
		out->layout = SceCommonGuiDialog_AF75CA6D;
		out->soundId = 13;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NODATA_IMPORT:
		strHash = s_dispTypeStrTable[14][dispType];
		out->layout = s_customDialogLayout;
		out->soundId = 13;
		break;
	default:
		return SAVEDATA_DIALOG_ERROR_INTERNAL;
	}

	const wchar_t *resStr = g_saveDataDialogPlugin->GetString(IDParam(strHash));
	if (resStr != NULL)
		out->message.assign(resStr, sce_paf_wcslen(resStr));
	return 0;
}

static SceInt32 FormatProgressMessage(SceSaveDataDialogType dispType,
	SceSaveDataDialogProgressBarType barType, const SceChar8 *msgUtf8,
	SaveDataProgressMsgLayout *out)
{
	if (barType == 0) {
		common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, (const char *)msgUtf8,
			common::EncodedString::Encoding_Utf8);
		const wchar_t *wstr = ScePafMisc_53948F03(&enc);
		if (wstr != NULL)
			out->message.assign(wstr, sce_paf_wcslen(wstr));
		ScePafMisc_B45A7521(&enc);
		out->layout = SceCommonGuiDialog_A0E0A437;
		return 0;
	}

	if (barType != SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_PROGRESS)
		return SAVEDATA_DIALOG_ERROR_INTERNAL;

	SceUInt32 strHash = (GetSaveDataSdkVersionLevel() >= 2)
		? s_dispTypeStrTable[5][dispType]
		: s_dispTypeStrTable[4][dispType];
	const wchar_t *resStr = g_saveDataDialogPlugin->GetString(IDParam(strHash));
	if (resStr != NULL)
		out->message.assign(resStr, sce_paf_wcslen(resStr));
	out->layout = SceCommonGuiDialog_A0E0A437;
	return 0;
}

/* --- Top-level SaveDataDialog lifecycle APIs --- */

static inline __attribute__((always_inline)) void OpenUserMessageGuiDialog(
	SaveDataDialog *dialog, SceSaveDataDialogButtonType buttonType, const SceChar8 *msgUtf8)
{
	paf::wstring msgText;
	common::EncodedString enc;
	ScePafMisc_C11CB5E4(&enc, (const char *)msgUtf8,
		common::EncodedString::Encoding_Utf8);
	const wchar_t *wstr = ScePafMisc_53948F03(&enc);
	if (wstr != NULL)
		msgText.assign(wstr, sce_paf_wcslen(wstr));
	ScePafMisc_B45A7521(&enc);

	CommonGuiDialogLayout layout;
	if ((buttonType & SCE_SAVEDATA_DIALOG_BUTTON_TYPE_YESNO) != 0)
		layout = SceCommonGuiDialog_6CD802FC;
	else if ((buttonType & SCE_SAVEDATA_DIALOG_BUTTON_TYPE_NONE) != 0)
		layout = SceCommonGuiDialog_7AEA192C;
	else
		layout = SceCommonGuiDialog_AF75CA6D;

	dialog->OpenLayoutDialog(msgText, layout);
}

static inline __attribute__((always_inline)) SceInt32 OpenSystemMessageGuiDialog(
	SaveDataDialog *dialog, SceSaveDataDialogSystemMessageType msgType, SceInt32 value)
{
	SaveDataSysMsgLayout sysLayout;
	char drive[16];
	sce_paf_memcpy(drive, "savedata0:", 11);
	sce_paf_memset(drive + 11, 0, sizeof(drive) - 11);

	if (msgType == SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE ||
	    msgType == SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE_CONTINUABLE) {
		if (!IsMemoryCardMediaType(drive)) {
			dialog->OpenErrorDialog(SAVEDATA_DIALOG_ERROR_NO_MEMORY_CARD);
			return 0;
		}
	}

	SceInt32 ret = FormatSystemMessage(dialog->m_dispType, msgType, value, &sysLayout);
	if (ret < 0)
		return ret;

	dialog->OpenLayoutDialog(sysLayout.message, sysLayout.layout);
	if (sysLayout.soundId != 0)
		Framework::Instance()->PlayCommonSE(sysLayout.soundId, 1.0f, false);

	if (msgType == SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_PROGRESS && dialog->m_guiDialogId != -1) {
		ui::Widget *cancelBtn = SceCommonGuiDialog_8947FC23(dialog->m_guiDialogId, 12);
		if (cancelBtn != NULL)
			cancelBtn->Hide(0xff, NULL, NULL, 0.0f);
	}

	for (SceInt32 i = 0; s_sysMsgNotifications[i].sysMsgType != 0; ++i) {
		if (s_sysMsgNotifications[i].sysMsgType == msgType) {
			AppmgrNotificationRequest notif;
			sce_paf_memset(&notif, 0, sizeof(notif));
			sce_paf_snprintf((char *)notif.payload, sizeof(notif.payload),
				"SaveDataDialog:\nSystem Message -\n%s",
				s_sysMsgNotifications[i].label);
			sceAppMgrSendNotificationRequest(&notif, 1);
			break;
		}
	}
	return 0;
}

SceInt32 OpenVitaSaveDataDialog(const SceSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData)
{
	SceInt32 ret = 0;
	if (s_dialogInstance != NULL) {
		ret = s_dialogInstance->SetupVita(param, callback, userData);
	} else {
		s_dialogInstance = new SaveDataDialog(param, callback, userData);
	}

	if (s_dialogInstance == NULL)
		return SAVEDATA_DIALOG_ERROR_NOT_READY;

	bool ready = false;
	switch (param->mode) {
	case SCE_SAVEDATA_DIALOG_MODE_FIXED:
	case SCE_SAVEDATA_DIALOG_MODE_USER_MSG:
	case SCE_SAVEDATA_DIALOG_MODE_SYSTEM_MSG:
	case SCE_SAVEDATA_DIALOG_MODE_ERROR_CODE:
	case SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR:
		ready = (s_dialogInstance->m_slotInfo.get() != NULL);
		break;
	case SCE_SAVEDATA_DIALOG_MODE_LIST:
		ready = (s_dialogInstance->m_slotList.get() != NULL &&
			 s_dialogInstance->m_slotInfo.get() != NULL);
		break;
	default:
		return SAVEDATA_DIALOG_ERROR_NOT_READY;
	}
	if (!ready)
		return SAVEDATA_DIALOG_ERROR_NOT_READY;

	switch (param->mode) {
	case SCE_SAVEDATA_DIALOG_MODE_INVALID:
		return SAVEDATA_DIALOG_ERROR_INTERNAL;
	case SCE_SAVEDATA_DIALOG_MODE_FIXED:
	case SCE_SAVEDATA_DIALOG_MODE_LIST:
		return 0;
	case SCE_SAVEDATA_DIALOG_MODE_USER_MSG:
		OpenUserMessageGuiDialog(s_dialogInstance,
			param->userMsgParam->buttonType, param->userMsgParam->msg);
		return 0;
	case SCE_SAVEDATA_DIALOG_MODE_SYSTEM_MSG:
		return OpenSystemMessageGuiDialog(s_dialogInstance,
			param->sysMsgParam->sysMsgType, param->sysMsgParam->value);
	case SCE_SAVEDATA_DIALOG_MODE_ERROR_CODE:
		s_dialogInstance->OpenErrorDialog(param->errorCodeParam->errorCode);
		return 0;
	case SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR: {
		SaveDataProgressMsgLayout progLayout;
		ret = FormatProgressMessage(s_dialogInstance->m_dispType,
			(SceSaveDataDialogProgressBarType)param->progBarParam->sysMsgParam.sysMsgType,
			param->progBarParam->msg, &progLayout);
		if (ret < 0)
			return ret;
		s_dialogInstance->OpenLayoutDialog(progLayout.message, progLayout.layout);
		return 0;
	}
	default:
		return ret;
	}
}

SceInt32 OpenPspSaveDataDialog(const ScePspSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData)
{
	if (s_dialogInstance == NULL) {
		s_dialogInstance = new SaveDataDialog(param, callback, userData);
		if (s_dialogInstance == NULL)
			return SAVEDATA_DIALOG_ERROR_NOT_READY;
	}

	SceInt32 ret = s_dialogInstance->SetupPsp(param, callback, userData);
	if (ret != 0)
		return ret;

	bool ready = false;
	switch (param->mode) {
	case SCE_SAVEDATA_DIALOG_MODE_FIXED:
	case SCE_SAVEDATA_DIALOG_MODE_USER_MSG:
	case SCE_SAVEDATA_DIALOG_MODE_SYSTEM_MSG:
	case SCE_SAVEDATA_DIALOG_MODE_ERROR_CODE:
	case SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR:
		ready = (s_dialogInstance->m_slotInfo.get() != NULL);
		break;
	case SCE_SAVEDATA_DIALOG_MODE_LIST:
		ready = (s_dialogInstance->m_slotList.get() != NULL &&
			 s_dialogInstance->m_slotInfo.get() != NULL);
		break;
	default:
		return SAVEDATA_DIALOG_ERROR_NOT_READY;
	}
	if (!ready)
		return SAVEDATA_DIALOG_ERROR_NOT_READY;

	switch (param->mode) {
	case SCE_SAVEDATA_DIALOG_MODE_FIXED:
	case SCE_SAVEDATA_DIALOG_MODE_LIST:
		return 0;
	case SCE_SAVEDATA_DIALOG_MODE_USER_MSG:
		OpenUserMessageGuiDialog(s_dialogInstance,
			param->userMsgParam->buttonType, param->userMsgParam->msg);
		return 0;
	case SCE_SAVEDATA_DIALOG_MODE_SYSTEM_MSG:
		return OpenSystemMessageGuiDialog(s_dialogInstance,
			param->sysMsgParam->sysMsgType, param->sysMsgParam->value);
	case SCE_SAVEDATA_DIALOG_MODE_ERROR_CODE:
		s_dialogInstance->OpenErrorDialog(param->errorCodeParam->errorCode);
		return 0;
	case SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR: {
		SaveDataProgressMsgLayout progLayout;
		ret = FormatProgressMessage(s_dialogInstance->m_dispType,
			(SceSaveDataDialogProgressBarType)param->progBarParam->sysMsgParam.sysMsgType,
			param->progBarParam->msg, &progLayout);
		if (ret < 0)
			return ret;
		s_dialogInstance->OpenLayoutDialog(progLayout.message, progLayout.layout);
		return 0;
	}
	default:
		return SAVEDATA_DIALOG_ERROR_INTERNAL;
	}
}

SceInt32 CloseSaveDataDialog(bool isAbort)
{
	if (isAbort)
		s_isClosing = 1;

	if (s_dialogInstance != NULL) {
		float delay = 400.0f;
		if (isAbort)
			delay = 16.66f;
		else if (s_dialogInstance->m_mode == SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR)
			delay = 600.0f;

		s_dialogInstance->m_listPage->SetTimerListener(kCloseTimerId, delay,
			new ui::EventCBListener(SaveDataDialog::OnCloseTimer, s_dialogInstance));
	}
	return 0;
}

SceInt32 DestroySaveDataDialog(void)
{
	if (s_dialogInstance != NULL) {
		delete s_dialogInstance;
		s_dialogInstance = NULL;
	}
	return 0;
}

SaveDataDialog *GetSaveDataDialogInstance(void)
{
	return s_dialogInstance;
}
