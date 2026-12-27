/*
 * fake_package_installer: FurlStack-backed page stack with fade/slide transitions
 * (0x81017F80..0x81018690).
 */
#include <scetypes.h>
#include <inputdevice/inputdevice.h>
#include <timer/timer.h>
#include <widget/core/widget.h>
#include <widget/core/animlistener.h>
#include <common/transition.h>
#include "fpkg_common.h"

static void OnFadeOutFinish(paf::Timer *timer, paf::ui::AnimListener *listener,
			    void *userdata, void *unused1, void *unused2)
{
	(void)timer;
	(void)userdata;
	(void)unused1;
	(void)unused2;
	listener->m_widget->DestroyWidget();
}

void FpkgViewStackCreate(paf::Plugin *plugin, paf::ui::Widget *rootBg)
{
	g_fpkgViewStack = new FpkgViewStack(plugin, rootBg);
}

void FpkgViewStackDestroy(void)
{
	if (g_fpkgViewStack != NULL)
		delete g_fpkgViewStack;
}

void FpkgViewStackPush(FpkgViewStack *viewStack, paf::ui::Widget *widget)
{
	ScePafMisc_CAABF0B0(0x7F, 200.0f);
	if (viewStack->stack.GetCount() == 1) {
		if (g_fpkgBackButton != NULL)
			ScePafWidget_44B22ACA(g_fpkgBackButton,
					      static_cast<paf::common::transition::Type>(13),
					      0.0f, 0, NULL);
		if (g_fpkgOptionButton != NULL)
			ScePafWidget_44B22ACA(g_fpkgOptionButton,
					      static_cast<paf::common::transition::Type>(13),
					      0.0f, 0, NULL);
		if (g_fpkgTitleBar != NULL)
			g_fpkgTitleBar->Show(0xFF, new paf::Timer(350.0f),
					     static_cast<paf::ui::AnimCB>(NULL), 0.0f);
	}
	widget->SetMetaAlpha(0.0f, NULL, paf::ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	widget->SetMetaAlpha(1.0f, new paf::Timer(200.0f), paf::ui::Widget::ANIM_META_ALPHA, 0,
			     0.0f, NULL, NULL);
	viewStack->stack.Push(widget);
}

void FpkgViewStackPop(FurlStack *stack, FpkgViewStack *viewStack)
{
	(void)viewStack;
	if (stack->GetCount() <= 2) {
		if (g_fpkgBackButton != NULL)
			ScePafWidget_F1176ACC(g_fpkgBackButton,
					      static_cast<paf::common::transition::Type>(13),
					      0.0f, 0, NULL);
		if (g_fpkgOptionButton != NULL)
			ScePafWidget_F1176ACC(g_fpkgOptionButton,
					      static_cast<paf::common::transition::Type>(13),
					      0.0f, 0, NULL);
		if (g_fpkgTitleBar != NULL)
			g_fpkgTitleBar->Hide(350.0f, 0.0f);
	}
	paf::ui::Widget *widget = stack->Pop();
	if (widget != NULL)
		widget->SetMetaAlpha(0.0f, new paf::Timer(200.0f),
				     paf::ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
				     OnFadeOutFinish, NULL);
}

void FpkgViewStackBack(FpkgViewStack *viewStack)
{
	if (viewStack->stack.GetCount() > 1)
		FpkgViewStackPop(&viewStack->stack, viewStack);
}

void FpkgViewStackPopToRoot(FpkgViewStack *viewStack)
{
	FurlStack *stack = &viewStack->stack;
	SceSize count = stack->GetCount();

	while (count > 1) {
		paf::ui::Widget *widget = stack->Pop();
		if (widget != NULL)
			widget->SetMetaAlpha(0.0f, new paf::Timer(32.0f),
					     paf::ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
					     OnFadeOutFinish, NULL);
		count--;
	}
	if (g_fpkgBackButton != NULL)
		g_fpkgBackButton->Show(0xFF, new paf::Timer(350.0f),
				       static_cast<paf::ui::AnimCB>(NULL), 0.0f);
	if (g_fpkgOptionButton != NULL)
		g_fpkgOptionButton->Show(0xFF, new paf::Timer(350.0f),
					 static_cast<paf::ui::AnimCB>(NULL), 0.0f);
	if (g_fpkgTitleBar != NULL)
		g_fpkgTitleBar->Show(0xFF, new paf::Timer(350.0f),
				     static_cast<paf::ui::AnimCB>(NULL), 0.0f);
}

paf::ui::Widget *FpkgViewStackTop(FpkgViewStack *viewStack)
{
	return viewStack->stack.GetWidget(viewStack->stack.GetCount() - 1);
}

paf::string FpkgViewStackMakeListId(FpkgViewStack *viewStack)
{
	char buf[128];
	sce_paf_snprintf(buf, sizeof(buf), "view_%p_%p_%p_%u",
			 viewStack->plugin, viewStack->rootBg,
			 viewStack, viewStack->stack.GetCount());
	return paf::string(buf);
}
