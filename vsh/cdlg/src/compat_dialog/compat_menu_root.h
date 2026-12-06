/*
 * SceCompatDialogPlugin (vs0:sys/external/libcdlg_compat.suprx):
 * CompatMenuRoot, WaitJob, QA combo listener, and page stack controller
 * (0x810003DC..0x810037DC).
 */
#ifndef COMPAT_MENU_ROOT_H
#define COMPAT_MENU_ROOT_H

#include <scetypes.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <inputdevice/inputdevice.h>
#include <job/job.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/w_list_view.h>
#include "compat_dialog_plugin.h"
#include "compat_page_stack.h"

typedef void (*CompatWaitCallback)(int32_t eventId, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userData);

class CompatWaitJob : public paf::job::JobItem {
public:
	CompatWaitJob(float waitMs, CompatWaitCallback cb, void *userData);
	virtual ~CompatWaitJob();

	virtual int32_t Run();
	virtual void Finish(int32_t result);

private:
	SceInt32 m_sleepMs;		/* +0x1C */
	CompatWaitCallback m_cb;	/* +0x20 */
	void *m_userData;		/* +0x24 */
};

typedef char CompatWaitJobSizeCheck[sizeof(CompatWaitJob) == 40 ? 1 : -1];

class CompatMenuRoot {
public:
	CompatMenuRoot(const CompatDialogParam *param, CompatDialogDoneCallback callback);
	~CompatMenuRoot();

	void SetupBackgroundAndHeader(const wchar_t *title);
	void SetupTopMenuContent(void);
	void PushWidgetToFurl(paf::ui::Widget *parent, const paf::string &childName);
	void BuildTopMenu(void);
	void FadeTopPageWidgets(bool hide);
	void PopPageWithAnimation(PageHistoryEntry *poppedEntry);

	CompatDialogDoneCallback m_callback;	/* +0x00 */
	PageHistoryStack *m_pageStack;		/* +0x04 */
	const CompatDialogParam *m_param;	/* +0x08 */
	SceInt32 m_screenModePopupId;		/* +0x0C */
	paf::ui::Widget *m_screenModeListItem;	/* +0x10 */
	SceInt32 m_backTouchPopupId;		/* +0x14 */
	paf::ui::Widget *m_customScreenGroup;	/* +0x18 */
	SceUInt8 m_customScreenKeepAspect;	/* +0x1C */
	SceUInt8 m_aspectAlign[3];
	paf::ui::Widget *m_customScreenPlane;	/* +0x20 */
	SceInt32 m_backTouchZone;		/* +0x24 */
};

typedef char CompatMenuRootSizeCheck[sizeof(CompatMenuRoot) == 40 ? 1 : -1];

extern CompatMenuRoot *g_compatMenuRoot;
extern CompatSettings g_compatSettings;
extern CompatQaInfo g_compatQaInfo;
extern CompatRuntimeConfig g_compatConfig;
extern SceBool g_compatQaRevealed;
extern paf::common::SharedPtr<paf::inputdevice::InputListener> g_ps1CustomInputListener;

SceInt32 CompatMenuInitState(void);
SceInt32 CompatMenuOpen(const CompatDialogParam *param, CompatDialogDoneCallback callback);
SceInt32 CompatMenuTerm(void);
SceInt32 CompatMenuAbort(SceBool isAborted);
void CompatMenuCloseAllPages(void);
void CompatMenuOnCloseButton(int32_t eventId, paf::ui::Handler *handler,
			     paf::ui::Event *event, void *userData);
SceInt32 CompatMenuSetBilinearFilter(SceUInt8 enabled);
void CompatMenuOnBilinearCheckBox(int32_t eventId, paf::ui::Widget *widget);
SceUInt8 CompatMenuGetBilinearFilter(void);
SceBool CompatMenuIsPspQaRevealed(void);
void CompatMenuResetListItemsAlpha(paf::ui::ListView *listView);
void CompatMenuDimOtherListItems(SceInt32 activeIndex, paf::ui::ListView *listView);
const wchar_t *CompatGetPluginString(const paf::IDParam &id);

#endif /* COMPAT_MENU_ROOT_H */
