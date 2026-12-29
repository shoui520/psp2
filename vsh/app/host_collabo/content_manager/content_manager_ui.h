/*
 * content_manager_ui.h: Core UI helpers, page navigation, and widget utilities
 * for SceContentManager (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL 0x8100d38c..0x8100f7d6).
 */
#ifndef CONTENT_MANAGER_UI_H
#define CONTENT_MANAGER_UI_H

#include <scetypes.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <graphics/surface/surface.h>
#include <versatileparam/idparam.h>
#include <math/math.h>
#include <std/memory>
#include <std/string>

struct CmPageInfo {
	paf::IDParam id;
	int flags;
};

enum CmFooterButton {
	CM_FOOTER_BUTTON_OK = 1,
	CM_FOOTER_BUTTON_CANCEL = 2,
	CM_FOOTER_BUTTON_THIRD = 3,
};

struct CmPageEventEntry;
class CmMediaIconLoadJob;

extern const paf::InitEventFunctionEntry g_cmPageInitEventHandlers[9];
extern paf::Plugin *g_cmPlugin;
extern paf::ui::Scene *g_cmHeaderScene;
extern paf::ui::Scene *g_cmFooterScene;
extern paf::ui::Widget *g_cmBusyIndicator;
extern paf::ui::Scene *g_cmCurrentPage;
extern paf::ui::Scene *g_cmPrevPage;
extern paf::IDParam g_cmCurrentPageId;
extern paf::IDParam g_cmPrevPageId;
extern paf::math::v4 g_cmScreenSize;
extern paf::wstring g_cmTitleText;
extern int g_cmHostType;
extern int g_cmTransferDir;
extern char g_cmCurrentPath[0x40];
extern bool g_cmHasSavedScrollY;
extern float g_cmSavedScrollY;
extern int g_cmPageMode;

extern paf::intrusive_ptr<paf::graph::Surface> g_cmSurfNPXS10009;
extern paf::intrusive_ptr<paf::graph::Surface> g_cmSurfNPXS10004;
extern paf::intrusive_ptr<paf::graph::Surface> g_cmSurfNPXS10010;

int cmLoadAppIconSurface(const char *titleId, paf::intrusive_ptr<paf::graph::Surface> *outSurf);
int cmLoadSurfaceFromUrl(const paf::string &url, paf::intrusive_ptr<paf::graph::Surface> *outSurf);
void cmOnAppIconLoaded(int32_t result, const char *titleId, uint32_t idHash, CmMediaIconLoadJob *job);
void cmOnPageCreated(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData);
void cmLookupPageTitleForId(const paf::IDParam &id, paf::wstring *outTitle);
paf::ui::Widget *cmShowBackButton(float delay);
paf::ui::Widget *cmHideBackButton(float delay);
paf::ui::Widget *cmGetFooterButton(int buttonId);
void cmHideFooterButton(paf::ui::Widget *button);
void cmHideFooterButtonImmediate(paf::ui::Widget *button);
void cmShowFooterButtonImmediate(paf::ui::Widget *button);
void cmShowFooterButton(paf::ui::Widget *button);
void cmReleaseFooterFocus(void);
void cmFitTextFontSize(paf::ui::Text *text, float *outFontSize);
void cmUpdateTextAutoFit(paf::ui::Text *text, float *outFontSize);
void cmSetTextAndAutoFit(paf::ui::Text *text, const paf::wstring &str, float *outFontSize);
void cmSetTextAutoFitDeferred(paf::ui::Text *text, float *outFontSize);
void cmUpdateTitleForWidget(const paf::IDParam &id);
void cmSetTitleTextId(const paf::IDParam &id);
void cmApplyHostTypeUi(int hostType);
void cmSetTransferState(int hostType, int transferDir, const char *path);
void cmShowWidgetHeld(paf::ui::Widget *widget);
void cmHideWidgetHeld(paf::ui::Widget *widget);
void cmShrinkTextToFitOnce(paf::ui::Text *text);
void cmRefreshBackupBannerIcon(paf::ui::Widget *root);
void cmOpenPageCore(const paf::IDParam &pageId, int transitionMode);
void cmCloseCurrentPageCore(int transitionMode);
void cmSwitchPage(const paf::IDParam &pageId, int transitionMode);
void cmSwitchBackToPrevPage(int transitionMode);
void cmResetAndOpenRootPage(int transitionMode);
void cmShowBusyIndicator(float time, float delay);
void cmHideBusyIndicator(float time);

#endif /* CONTENT_MANAGER_UI_H */
