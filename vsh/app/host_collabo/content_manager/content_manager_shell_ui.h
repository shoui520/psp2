/*
 * content_manager_shell_ui.h: Shell scenes (bg/top/body/footer), notice banner,
 * text layout sizing, and app icon loader for SceContentManager
 * (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL 0x8100f7d6..0x810114a8, 0x81012bc0..0x8101301a).
 */
#ifndef CONTENT_MANAGER_SHELL_UI_H
#define CONTENT_MANAGER_SHELL_UI_H

#include <scetypes.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <graphics/surface/surface.h>
#include <std/memory>
#include <std/string>

extern paf::ui::Scene *g_cmBgScene;
extern paf::ui::Scene *g_cmBodyScene;
extern int g_cmBaseDrawPriority;
extern bool g_cmIsKorea;
extern const void *g_cmPageEventTable;
extern paf::ui::HandlerCB g_cmOnPageCreatedCB;

void cmInitUiEventHandlers(paf::Plugin *plugin, const void *eventTable, bool isKorea);
void cmOpenShellScenes(void *onReady);
void cmCloseAllPages(void);
paf::ui::Widget *cmOpenFooter(paf::ui::Widget *root, float delay);
void cmCloseFooter(float delay);
void cmUpdateFooterFocusLinks(bool hasThirdButton);
void cmResizeSelectAllButton(void);
void cmResizeOkCancelButtons(void);
void cmSetTextAndFitHeight(paf::ui::Text *text, const paf::wstring &str);
void cmShowFooterNotice(const paf::wstring &msg);
void cmHideFooterNotice(void);
void cmMeasureWrappedTextHeight(paf::Plugin *plugin, paf::ui::Widget *root,
				uint32_t widgetHash, uint32_t msgHash, float *outHeight);
void cmLinkBackButtonToButtonBox(void);
void cmAdjustSingleLineTextFontSizeCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData);
void cmRestoreScrollFocusCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData);

#endif /* CONTENT_MANAGER_SHELL_UI_H */
