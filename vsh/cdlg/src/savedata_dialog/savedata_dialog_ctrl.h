/*
 * SceSaveDataDialogPlugin: SaveDataDialog main UI controller and SaveDataDetailView.
 */
#ifndef SAVEDATA_DIALOG_H
#define SAVEDATA_DIALOG_H

#include <scetypes.h>
#include <std/string>
#include <std/memory>
#include <plugin.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <widget/w_list_view.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "savedata_dialog_plugin.h"
#include "savedata_job.h"
#include "savedata_list_view.h"

typedef void (*SaveDataDetailCloseCallback)(SceInt32 result,
	paf::ui::Widget *sourceWidget, void *userData);

class SaveDataDetailView {
public:
	SaveDataDetailView(paf::Plugin *plugin, paf::ui::Widget *parentPage,
		SaveDataDetailCloseCallback closeCb, void *userData);
	virtual ~SaveDataDetailView();

	paf::ui::Widget *Open(void);
	void Close(void);
	void SetVitaSlot(SceInt32 index, const SaveDataListEntry *entry);
	void SetPspSlot(SceInt32 index, const SaveDataListEntry *entry);
	void SetIconCache(const paf::intrusive_ptr<paf::graph::Surface> &surface,
		const char *iconPath);
	void LoadDetailIcon(paf::ui::Widget *iconWidget);
	void RebuildListView(void);
	void BuildVitaLabels(void);
	void BindPageWidgets(paf::ui::Widget *pageRoot);
	void SetBackFocusTarget(bool enable);
	static void UpdateFocusLink(bool enable, paf::Plugin *plugin);

	SceInt32 GetRowCount(void) const;
	const paf::string &GetLabel(SceInt32 row) const { return m_labels[row]; }
	const paf::string &GetValue(SceInt32 row) const { return m_values[row]; }
	paf::Plugin *GetPlugin(void) const { return m_plugin; }

	static void OnDetailBackClicked(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);
	static void OnDetailIconDecoded(SceInt32 result, Job_ImageDecode *job,
		paf::intrusive_ptr<paf::graph::Surface> surface, void *userData);

private:
	paf::string m_labels[5];
	paf::string m_values[5];
	SceInt32 m_rowCount;
	const SaveDataListEntry *m_vitaEntry;
	paf::ui::Widget *m_sourceWidget;
	paf::Plugin *m_plugin;
	paf::ui::Widget *m_parentPage;
	paf::ui::Widget *m_pageRoot;
	paf::ui::ListView *m_listView;
	paf::ui::Widget *m_backButton;
	paf::string m_iconPath;
	paf::intrusive_ptr<paf::graph::Surface> m_iconSurface;
	SaveDataDetailCloseCallback m_closeCb;
	void *m_closeUserData;
};

struct SaveDataFormattedSystemMessage {
	paf::wstring text;
	CommonGuiDialogLayout layout;
	SceInt32 soundId;

	SaveDataFormattedSystemMessage() : soundId(0)
	{
		layout.page = NULL;
		layout.parts = NULL;
		layout.buttons = NULL;
	}
};

class SaveDataDialog {
public:
	SaveDataDialog(const SceSaveDataDialogParam *param,
		SaveDataDialogResultCallback callback, void *userData);
	SaveDataDialog(const ScePspSaveDataDialogParam *param,
		SaveDataDialogResultCallback callback, void *userData);
	~SaveDataDialog();

	SceInt32 UpdateVitaParam(const SceSaveDataDialogParam *param,
		SaveDataDialogResultCallback callback, void *userData);
	SceInt32 UpdatePspParam(const ScePspSaveDataDialogParam *param,
		SaveDataDialogResultCallback callback, void *userData);

	__attribute__((noinline)) SceInt32 ShowUserMessage(const paf::wstring &message, SceUInt32 buttonType);
	SceInt32 ShowSystemMessage(SceSaveDataDialogSystemMessageType sysMsgType,
		SceUInt32 value);
	SceInt32 ShowErrorCode(SceInt32 errorCode);
	__attribute__((noinline)) SceInt32 ShowProgressBar(const paf::wstring &message, SceUInt32 barType);
	void IncrementProgressBar(SceSaveDataDialogProgressBarTarget target, SceUInt32 delta);
	void SetProgressBarValue(SceSaveDataDialogProgressBarTarget target, SceUInt32 rate);
	void ResetProgressBar(void);
	void OnSlotUpdated(SceAppUtilSaveDataSlotId slotId);
	void BeginClose(bool isAborted);

	bool IsReadyForMode(SceSaveDataDialogMode mode) const;
	SceInt32 FormatSystemMessage(SceSaveDataDialogType dispType,
		SceSaveDataDialogSystemMessageType sysMsgType, SceUInt32 value,
		SaveDataFormattedSystemMessage *outMsg);
	SceInt32 FormatProgressMessage(SceSaveDataDialogType dispType,
		SceSaveDataDialogSystemMessageType sysMsgType,
		const SceChar8 *userMsg, SaveDataFormattedSystemMessage *outMsg);

	void HandleGuiDialogButton(SceInt32 dialogValue, SceInt32 button);
	void HandleGuiDialogOpened(SceInt32 dialogId);
	void HandleListItemAction(paf::ui::ListItem *item, SceInt32 actionType,
		const SaveDataListEntry *entry);
	void HandleDetailClosed(SceInt32 result, paf::ui::Widget *sourceWidget);

	SceSaveDataDialogMode GetMode(void) const { return m_mode; }
	SceSaveDataDialogType GetDispType(void) const { return m_dispType; }

private:
	void InitCommonState(SaveDataDialogResultCallback callback, void *userData);
	void OpenMainPages(void);
	void AdjustHeaderTitleForSdk(void);
	void SetHeaderTitleText(const char *customTitle);
	void UpdateFixedSlotTexts(const SaveDataDialogSlotResultInfo *slotInfo);
	void UpdatePspFixedSlotTexts(const SaveDataDialogSlotResultInfo *slotInfo);
	void ClearFixedSlotIcon(void);
	void StartSlotIconDecode(paf::ui::Widget *iconWidget, const paf::string &iconPath,
		const void *iconBuf, SceSize iconBufSize, SceInt32 partIndex,
		const paf::intrusive_ptr<paf::graph::Surface> &fallback);
	void LoadFixedSlotIcon(const SaveDataDialogSlotResultInfo *slotInfo);
	void SetSlotInfoPanelVisible(bool visible);
	void ShowGuiDialogPart(SceInt32 partId);
	void AnimateBusyOrSlotPanel(void);
	void ShowEmptyListBanner(void);
	void EnsureListView(const paf::common::SharedPtr<SaveDataSlotList> &list);
	void UpdateViewState(SceInt32 viewState);
	void CloseGuiDialog(SceInt32 expectedDialogId);
	SceInt32 ShowLayoutGuiDialog(const paf::wstring &message,
		const CommonGuiDialogLayout &layout);
	void AdjustDialogBoxForSlotPanel(SceInt32 dialogId);
	void SendSystemMessageNotification(SceSaveDataDialogSystemMessageType sysMsgType);
	void SendErrorCodeNotification(SceInt32 errorCode);
	void NotifyResult(SceInt32 result, SceInt32 buttonAction);

	static void OnVitaInfoLoaded(SceInt32 result,
		const SaveDataDialogSlotResultInfo &slotInfo, void *userData);
	static void OnVitaListLoaded(SceInt32 result,
		paf::common::SharedPtr<SaveDataSlotList> list, void *userData);
	static void OnSlotParamUpdated(SceInt32 result,
		const SaveDataDialogSlotResultInfo &slotInfo, void *userData);
	static void OnPspInfoLoaded(SceInt32 result,
		const SaveDataDialogSlotResultInfo &slotInfo, void *userData);
	static void OnPspListLoaded(SceInt32 result,
		paf::common::SharedPtr<SaveDataSlotList> list, void *userData);
	static void OnPspDetailInfoLoaded(SceInt32 result,
		const SaveDataDialogSlotResultInfo &slotInfo, void *userData);
	static void OnListItemActionStatic(paf::ui::ListItem *item, SceInt32 actionType,
		const SaveDataListEntry *entry, void *userData);
	static void OnDetailClosedStatic(SceInt32 result, paf::ui::Widget *sourceWidget,
		void *userData);
	static void OnCancelButtonClickedStatic(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);

	SaveDataDialogResultCallback m_callback;
	void *m_callbackUserData;
	SceBool m_isPsp;
	SceBool m_pspMountInitialized;
	SceSaveDataDialogMode m_mode;
	SceSaveDataDialogType m_dispType;
	SceAppUtilMountPoint m_mountPoint;
	char m_pspMountRoot[16];
	SceAppUtilSaveDataSlotId m_targetSlotId;
	paf::string m_targetDirName;
	paf::string m_appSrcDir;
	paf::string m_appDstDir;
	SceInt32 m_mountIndex;
	paf::ui::Widget *m_bgPage;
	paf::ui::Widget *m_pageWidget;
	paf::ui::Widget *m_overlayPage;
	SaveDataListView *m_listView;
	SaveDataDetailView *m_detailView;
	paf::intrusive_ptr<paf::graph::Surface> m_pendingDetailIcon;
	paf::common::SharedPtr<SaveDataSlotList> m_slotList;
	SaveDataDialogSlotResultInfo m_selectedSlot;
	SceInt32 m_guiDialogId;
	SceInt32 m_guiDialogReady;
	SceUInt32 m_progressRate;
	bool m_isClosing;
};

SceInt32 SaveDataCheckSdkVersion(SceUInt32 sdkVersion);
SceInt32 SaveDataGetSdkLevel(void);

SceInt32 OpenVitaSaveDataDialog(const SceSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData);
SceInt32 OpenPspSaveDataDialog(const ScePspSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData);
SceInt32 CloseSaveDataDialog(bool isAborted);
SceInt32 DestroySaveDataDialog(void);
SaveDataDialog *GetSaveDataDialogInstance(void);

#endif /* SAVEDATA_DIALOG_H */
