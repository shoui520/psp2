/*
 * SceSaveDataDialogPlugin: SaveDataDetailView (save-data slot detail panel).
 */
#ifndef SAVEDATA_DETAIL_VIEW_H
#define SAVEDATA_DETAIL_VIEW_H

#include <scetypes.h>
#include <std/string>
#include <plugin.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_list_view.h>
#include "savedata_job.h"

typedef void (*SaveDataDetailCloseCallback)(SceInt32 result,
	void *unusedParam, void *userData);

/*
 * Detail view showing a slot's icon, title, subtitle, detail text, modified date, and size.
 * Binary size: 196 bytes (0xC4).
 */
class SaveDataDetailView {
public:
	SaveDataDetailView(paf::Plugin *plugin, paf::ui::Widget *parentWidget,
		SaveDataDetailCloseCallback closeCb, void *closeUserData);
	virtual ~SaveDataDetailView();

	void LoadDetailIcon(paf::ui::Widget *iconWidget);
	void BuildDetailList(void);
	void InitVitaLabels(void);
	void AttachPageWidgets(paf::ui::Widget *listPage);
	paf::ui::Widget *Show(void);
	void Close(void);
	void SetVitaSlot(SceInt32 unused, const SaveDataVitaSlotEntry *entry);
	void SetIconSurface(const paf::intrusive_ptr<paf::graph::Surface> &surface,
		const char *iconPath);
	void SetPspSlot(SceInt32 unused, const SceAppUtilPspSaveDataParamSfo *paramSfo,
		const SaveDataPspStatInfo *statInfo);

	static void UpdateRightFocusLink(bool enable, paf::Plugin *plugin);
	void UpdateCancelLeftFocusLink(bool enable);

	static void OnDetailTextSizeChanged(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);
	static void OnBackButtonDecide(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);
	static void OnIconDecoded(SceInt32 result, Job_ImageDecode *job,
		paf::intrusive_ptr<paf::graph::Surface> surface, void *userData);

	paf::string m_labels[5];
	paf::string m_values[5];
	SceInt32 m_rowCount;
	const SaveDataVitaSlotEntry *m_vitaEntry;
	void *m_unusedArg;
	paf::Plugin *m_plugin;
	paf::ui::Widget *m_parentWidget;
	void *m_unusedWidget;
	paf::ui::ListView *m_listView;
	void *m_unusedFactory;
	paf::ui::Button *m_backButton;
	void *m_unusedPtr;
	paf::string m_iconPath;
	paf::intrusive_ptr<paf::graph::Surface> m_iconSurface;
	SceInt32 m_unusedState;
	SceInt32 m_unusedFlag;
	SaveDataDetailCloseCallback m_closeCb;
	void *m_closeUserData;
};

#endif /* SAVEDATA_DETAIL_VIEW_H */
