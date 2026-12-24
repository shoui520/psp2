/*
 * ViewTransition and the transitions between the views (0x81051288..0x81051CC4).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <timer/timer.h>
#include <widget/core/widget.h>
#include "view/include/header_footer_view.h"
#include "view/include/view_stack.h"
#include "view/include/widget_util.h"

using namespace paf;
using namespace paf::common;

namespace mail {

/* where a page and its header stay */
static const math::v4 kPageBasePos(0.0f, -16.0f, 0.0f, 1.0f);
static const math::v4 kHeaderBasePos(0.0f, -32.0f, 0.0f, 1.0f);

void ViewTransition::AnimateHeaderWidget(ui::Widget *header, int32_t animType)
{
	if (header == NULL)
		return;

	math::v4 size = *header->GetSize(1);
	math::v4 endPos = kHeaderBasePos;
	math::v4 startPos = kHeaderBasePos;

	Timer *timer = NULL;
	switch (animType) {
	case 0:
	case 1:
	case 2:
	case 3:
		timer = new Timer(450.0f);
		break;
	case 4:
	case 5:
		timer = new Timer(200.0f);
		break;
	case 6:
	default:
		return;
	}

	if (timer == NULL)
		return;

	switch (animType) {
	case 0:
		header->Show(transition::Type_Reset, NULL, NULL, 0.0f);
		startPos.set_x(-size.extract_x());
		header->SetPos(startPos);
		header->SetPos(endPos, timer);
		break;
	case 1:
		header->Show(transition::Type_Reset, NULL, NULL, 0.0f);
		startPos.set_x(size.extract_x());
		header->SetPos(startPos);
		header->SetPos(endPos, timer);
		break;
	case 2:
		endPos.set_x(-size.extract_x());
		header->SetPos(startPos);
		header->SetPos(endPos, timer);
		header->Hide(timer->GetTotalTime() * 1000.0f, 0.0f);
		break;
	case 3:
		endPos.set_x(size.extract_x());
		header->SetPos(startPos);
		header->SetPos(endPos, timer);
		break;
	case 4:
		header->SetPos(kHeaderBasePos);
		ScePafCommon_6CF3A3C8(0.0f, header, transition::Type_SlideFromRight2, false, true);
		header->Show(transition::Type_Reset, timer, NULL, 0.0f);
		break;
	case 5:
		header->SetPos(kHeaderBasePos);
		header->Hide(transition::Type_Reset, timer, NULL, 0.0f);
		break;
	case 6:
	default:
		break;
	}
}

void PageSlideInTransition::Start(MailView *view)
{
	if (view == NULL)
		return;

	ui::Widget *page = view->m_page;
	transition::Type type = transition::Type_SlideFromTop3;
	switch (m_dir) {
	case 0:
		type = transition::Type_SlideFromLeft1;
		break;
	case 1:
		type = transition::Type_SlideFromTop3;
		break;
	case 2:
		type = transition::Type_SlideFromRight2;
		break;
	case 3:
		type = transition::Type_SlideFromBottom4;
		break;
	}

	page->SetPos(kPageBasePos);
	float dur = ScePafCommon_6CF3A3C8(0.0f, page, type, false, false);

	ui::HandlerCB cb = (m_mode == 0) ? MailView::OnTimerOpenDoneCb
					 : MailView::OnTimerCloseDoneCb;
	page->SetTimerListener(0x1000000, dur, new ui::EventCBListener(cb, view));
}

void PageSlideOutTransition::Start(MailView *view)
{
	if (view == NULL)
		return;

	ui::Widget *page = view->m_page;
	transition::Type type = transition::Type_SlideFromTop3;
	switch (m_dir) {
	case 0:
		type = transition::Type_SlideFromLeft1;
		break;
	case 1:
		type = transition::Type_SlideFromTop3;
		break;
	case 2:
		type = transition::Type_SlideFromRight2;
		break;
	case 3:
		type = transition::Type_SlideFromBottom4;
		break;
	}

	float dur = ScePafCommon_B48C9BDC(0.0f, page, type, false, false);

	ui::HandlerCB cb = (m_mode == 0) ? MailView::OnTimerOpenDoneCb
					 : MailView::OnTimerCloseDoneCb;
	page->SetTimerListener(0x1000000, dur, new ui::EventCBListener(cb, view));
}

void FadeTransition::Start(MailView *view)
{
	if (view == NULL)
		return;

	ui::Widget *page = view->m_page;
	page->SetMetaAlpha(1.0f - m_targetAlpha, NULL, 0x10003, 0, 0.0f, NULL, NULL);

	Timer *timer = new Timer(200.0f);
	if (timer == NULL)
		return;

	ui::AnimCB cb = (m_mode == 0) ? MailView::OnFadeInDoneCb
				      : MailView::OnFadeOutDoneCb;
	page->SetMetaAlpha(m_targetAlpha, timer, 0x10003, 0, 0.0f, cb, view);

	ui::Widget *header = view->GetHeaderWidget();
	if (header != NULL) {
		if (m_targetAlpha == 0.0f) {
			Timer *headerTimer = new Timer(200.0f);
			if (headerTimer != NULL)
				header->Hide(transition::Type_Reset, headerTimer, NULL, 0.0f);
		} else {
			Timer *headerTimer = new Timer(200.0f);
			if (headerTimer != NULL) {
				header->SetPos(kHeaderBasePos);
				header->Show(transition::Type_Reset, headerTimer, NULL, 0.0f);
			}
		}
	}
}

void FlipInTransition::Start(MailView *view)
{
	if (view == NULL)
		return;

	ui::Widget *page = view->m_page;
	transition::Type type = transition::Type_3D_SlideFromFront;
	switch (m_dir) {
	case 0:
		type = transition::Type_3D_SlideFromFront;
		break;
	case 1:
		type = transition::Type_3D_SlideToBack1;
		break;
	case 2:
		type = transition::Type_3D_SlideToBackStep;
		break;
	case 3:
		type = transition::Type_3D_SlideToBack2;
		break;
	}

	float dur = ScePafCommon_6CF3A3C8(0.0f, page, type, false, m_reverse);

	ui::HandlerCB cb = (m_mode == 0) ? MailView::OnTimerOpenDoneCb
					 : MailView::OnTimerCloseDoneCb;
	page->SetTimerListener(0x1000000, dur, new ui::EventCBListener(cb, view));

	ui::Widget *header = view->GetHeaderWidget();
	if (header != NULL)
		AnimateHeaderWidget(header, m_headerAnim);
}

void FlipOutTransition::Start(MailView *view)
{
	if (view == NULL)
		return;

	ui::Widget *page = view->m_page;
	transition::Type type = transition::Type_3D_SlideFromFront;
	switch (m_dir) {
	case 0:
		type = transition::Type_3D_SlideFromFront;
		break;
	case 1:
		type = transition::Type_3D_SlideToBack1;
		break;
	case 2:
		type = transition::Type_3D_SlideToBackStep;
		break;
	case 3:
		type = transition::Type_3D_SlideToBack2;
		break;
	}

	float dur = ScePafCommon_B48C9BDC(0.0f, page, type, false, m_reverse);

	ui::HandlerCB cb = (m_mode == 0) ? MailView::OnTimerOpenDoneCb
					 : MailView::OnTimerCloseDoneCb;
	page->SetTimerListener(0x1000000, dur, new ui::EventCBListener(cb, view));

	ui::Widget *header = view->GetHeaderWidget();
	if (header != NULL)
		AnimateHeaderWidget(header, m_headerAnim);
}

} /* namespace mail */
