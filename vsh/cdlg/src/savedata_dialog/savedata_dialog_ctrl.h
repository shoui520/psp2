/*
 * SceSaveDataDialogPlugin: SaveDataDialog controller and top-level dialog APIs.
 */
#ifndef SAVEDATA_DIALOG_CTRL_H
#define SAVEDATA_DIALOG_CTRL_H

#include <scetypes.h>
#include <savedata_dialog.h>
#include <savedata_psp_dialog.h>
#include <std/string>
#include <std/memory>
#include <common/shared_ptr.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include "savedata_dialog_plugin.h"
#include "savedata_job.h"

class SaveDataListView;

/*
 * Active save-data dialog session managing PAF pages, slot header, list view,
 * and SceCommonGuiDialog prompts (136 bytes, 0x88).
 */
class SaveDataDialog {
public:
	SaveDataDialog(const SceSaveDataDialogParam *param,
		SaveDataDialogResultCallback callback, void *userData);
	SaveDataDialog(const ScePspSaveDataDialogParam *param,
		SaveDataDialogResultCallback callback, void *userData);
	~SaveDataDialog();

	void OpenHeaderTemplate(void);
	void SetViewMode(SceInt32 viewMode);
	void UpdateVitaHeaderText(const SaveDataSlotDisplayInfo *info);
	void ClearHeaderIcon(void);
	void SetTitleText(const SceChar8 *titleUtf8);
	SceInt32 SetupVita(const SceSaveDataDialogParam *param,
		SaveDataDialogResultCallback callback, void *userData);
	void AdjustTitleFontForSdk(void);
	void OpenPages(void);
	SceInt32 SetupPsp(const ScePspSaveDataDialogParam *param,
		SaveDataDialogResultCallback callback, void *userData);
	void SetHeaderVisible(bool visible);
	void CloseGuiDialog(SceInt32 dialogId);
	SceInt32 OpenLayoutDialog(const paf::wstring &message,
		const CommonGuiDialogLayout &layout);
	void IncrementProgressBar(SceSaveDataDialogProgressBarTarget target, SceUInt32 rate);
	void SetProgressBarValue(SceSaveDataDialogProgressBarTarget target, SceUInt32 rate);
	void ResetProgressBar(void);
	void ShowGuiDialogPart(SceInt32 partIndex);
	void PlayHeaderTransition(void);
	SceInt32 OpenErrorDialog(SceInt32 errorCode);
	SceInt32 ShowSlotList(paf::common::SharedPtr<SaveDataSlotList> slotList);
	void OnSlotUpdated(SceAppUtilSaveDataSlotId slotId);
	void StartHeaderIconDecode(paf::ui::Widget *iconWidget, const paf::string &path,
		const void *buf, SceSize bufSize, SceInt32 texIndex,
		const paf::intrusive_ptr<paf::graph::Surface> &fallback);
	void LoadHeaderIcon(const SaveDataSlotDisplayInfo *info);
	void UpdatePspHeaderText(const SaveDataSlotDisplayInfo *info);

	static void OnVitaSlotInfoLoaded(SceInt32 result, Job_GetSaveDataInfo *job,
		void *userData);
	static void OnPspSlotInfoLoaded(SceInt32 result, Job_GetSaveDataPspInfo *job,
		void *userData);
	static void OnSlotParamUpdated(SceInt32 result, Job_GetSaveDataSlotParam *job,
		void *userData);
	static void OnVitaSlotListLoaded(SceInt32 result,
		paf::common::SharedPtr<SaveDataSlotList> list, void *userData);
	static void OnListItemSelected(SceInt32 result,
		const SaveDataSlotDisplayInfo *info, void *userData);
	static void OnCancelButtonDecide(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);
	static void OnCloseTimer(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);
	static void OnPspSlotListLoaded(SceInt32 result,
		paf::common::SharedPtr<SaveDataSlotList> list, void *userData);

	char m_pspMountRoot[16];
	bool m_pspRootMounted;
	SceAppUtilSaveDataSlotId m_targetSlotId;
	paf::string m_targetPspDirName;
	SaveDataDialogResultCallback m_callback;
	void *m_callbackUserData;
	paf::common::SharedPtr<SaveDataSlotInfo> m_slotInfo;
	paf::common::SharedPtr<SaveDataSlotList> m_slotList;
	SaveDataListView *m_listView;
	SceSaveDataDialogMode m_mode;
	SceSaveDataDialogType m_dispType;
	paf::ui::Widget *m_bgPage;
	paf::ui::Widget *m_unusedPage;
	paf::ui::Widget *m_listPage;
	paf::ui::Widget *m_headerPage;
	SceInt32 m_guiDialogId;
	SceInt32 m_guiDialogOpened;
	SceUInt32 m_progressRate;
	SceInt32 m_unusedFlag;
	paf::string m_srcSubDir;
	paf::string m_dstSubDir;
	SceInt32 m_mountPointId;
	bool m_headerTemplateOpened;
};

SceInt32 OpenVitaSaveDataDialog(const SceSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData);
SceInt32 OpenPspSaveDataDialog(const ScePspSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData);
SceInt32 CloseSaveDataDialog(bool isAbort);
SceInt32 DestroySaveDataDialog(void);
SaveDataDialog *GetSaveDataDialogInstance(void);

#endif /* SAVEDATA_DIALOG_CTRL_H */
