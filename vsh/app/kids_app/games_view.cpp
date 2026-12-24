/*
 * GamesView (games_view.h).
 */
#include <stddef.h>
#include <appmgr.h>
#include <std/new>
#include <std/stdlib.h>
#include <common/transition.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/surface/surface.h>
#include <system/system.h>
#include <timer/timer.h>
#include <widget/core/environment.h>
#include <widget/w_box.h>
#include <widget/w_plane.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "msg_dialog_util.h"
#include "games_view.h"
#include "kids_app_ratings.h"
#include "kids_app_util.h"
#include "parental_control.h"

using namespace paf;
using namespace paf::common;

extern "C" int sceAppMgrDestroyOtherApp(void);

#define ID_TEMPLATE		0xCB0C5CD2
#define ID_BASE			0xCF4A6F90
#define ID_SCROLL_VIEW		0xF644A53D
#define ID_SLIDE_BAR		0xA10082D4
#define ID_LEVEL_TEXT		0xFF9EC84C
#define ID_LEVEL_ICON		0xC0B43AD3
#define ID_LEVEL_BOX		0x5B5753B9
#define ID_MARK_BOX		0xA51CDEBD
#define ID_MARK_GROUP		0x41B78DA2
#define ID_SPACE_ABOVE		0xB0AF36C3
#define ID_SPACE_BELOW		0x6985139E
#define ID_BUTTON_HINT		0x0A3B3195
#define ID_FOOTER		0x2F0A7E63
#define ID_TEMPLATE_RATING	0x7E0CC342
#define ID_BUTTON_RATING	0x79C0609C
#define ID_LABEL_GROUP		0xA5A8BA31
#define ID_LABEL_OFF		0x03051853	/* text_off */
#define ID_TEX_ALLOWED		0x9EE807EC
#define ID_TEX_RESTRICTED	0xB1812B03

#define ID_MSG_TITLE		0x4E6B06E0	/* msg_games */
#define ID_MSG_LEVEL_AGE	0x165FC81E	/* "Level %1: Age %2 or Older" */
#define ID_MSG_LEVEL		0x3C165504	/* msg_level_variable: "Level %1" */
#define ID_MSG_NOT_RESTRICTED	0xB6D777DC	/* "Not Restricted" */
#define ID_MSG_HINT		0xE2C12B9A

/* the slide bar's values: the levels 1 to 11 from 0, a gap, and off */
#define LEVEL_MAX		11
#define SLIDE_VALUE_GAP		11
#define SLIDE_VALUE_OFF		12
#define SLIDE_VALUE_COUNT	13

/* the level whose text is the longest */
#define LONGEST_TEXT_LEVEL	9

#define SYSTEM_TEXT_ENLARGED	1

#define MARK_FADE_TIME		150.0f
#define GLOW_TIME		200.0f
#define GLOW_FADE_TIME		1000.0f
#define GLOW_DIM_ALPHA		0.2f
/* the slider's glow comes and goes until it is moved */
#define GLOW_ANIM		0x20300
#define GLOW_ANIM_REPEAT	0x10000000
#define GLOW_TIMER_FUNC		21

#define LEVEL_BOX_MARGIN	120.0f
#define OFLC_MARK_SPACE		14.0f
#define NO_MARKS_SPACE_ABOVE	64.0f
#define NO_MARKS_SPACE_BELOW	84.0f
#define FOOTER_BUTTON_WIDTH	172.0f
#define RATING_FOCUS_SHAPE	2
#define LABEL_GROUP_MARGIN	20.0f
#define LABEL_OFF_WIDTH		110.0f
#define LABEL_GROUP_WIDTH	780.0f

#define LEGAL_URL		"http://legaldoc.dl.playstation.net/ps3-eula/psn/"
#define LEGAL_PAGE_RATING	"rating"

/* a button of the front panel or the controller, pressed and held (ui::Handler's events), and the
   up button */
#define CB_KEY_PRESSED		0x10001
#define CB_KEY_REPEATED		0x10003
#define KEY_UP			2

/* the slide bar's labels, by value */
static IDParam s_levelTextIds[SLIDE_VALUE_COUNT] = {
	IDParam((uint32_t)0x747B1C46),
	IDParam((uint32_t)0xEA53995E),
	IDParam((uint32_t)0xD16DE02E),
	IDParam((uint32_t)0x6C4AE78C),
	IDParam((uint32_t)0x7A619B8D),
	IDParam((uint32_t)0x1B50F8D6),
	IDParam((uint32_t)0xEDDC07C6),
	IDParam((uint32_t)0xC8F2AD25),
	IDParam((uint32_t)0xA869E82A),
	IDParam((uint32_t)0x94B9641D),
	IDParam((uint32_t)0x21BB8ED4),
	IDParam((uint32_t)0x2BD3F835),
	IDParam((uint32_t)0x03051853)
};

/* the levels by age: Australia's, Japan's, America's and the others' */
static const KidsAppAge s_agesAu[] = {
	{ "au_0", 0, 1 },
	{ "au_3", 3, 2 },
	{ "au_3", 6, 3 },
	{ "au_10", 10, 4 },
	{ "au_12", 12, 5 },
	{ "au_15", 15, 8 },
	{ "au_18", 18, 9 },
	{ NULL, 0, 0 }
};

static const KidsAppAge s_agesJp[] = {
	{ "jp_0", 0, 1 },
	{ "jp_3", 3, 2 },
	{ "jp_6", 6, 3 },
	{ "jp_10", 10, 4 },
	{ "jp_12", 12, 5 },
	{ "jp_15", 15, 7 },
	{ "jp_17", 17, 8 },
	{ "jp_18", 18, 9 },
	{ NULL, 0, 0 }
};

static const KidsAppAge s_agesAm[] = {
	{ "am_0", 0, 1 },
	{ "am_3", 3, 2 },
	{ "am_6", 6, 3 },
	{ "am_10", 10, 4 },
	{ "am_12", 12, 5 },
	{ "am_15", 15, 7 },
	{ "am_17", 17, 9 },
	{ NULL, 0, 0 }
};

static const KidsAppAge s_agesOt[] = {
	{ "ot_0", 0, 1 },
	{ "ot_3", 3, 2 },
	{ "ot_6", 6, 3 },
	{ "ot_10", 10, 4 },
	{ "ot_12", 12, 5 },
	{ "ot_15", 15, 7 },
	{ "ot_18", 18, 9 },
	{ NULL, 0, 0 }
};

/* a country's marks and ages */
class KidsAppRegion {
public:
	const char *country;
	const KidsAppRating *ratings;
	const KidsAppAge *ages;
};

static const KidsAppRegion s_regions[] = {
	{ "jp", s_ratingsCero, s_agesJp },
	{ "us", s_ratingsEsrb, s_agesAm },
	{ "ca", s_ratingsEsrb, s_agesAm },
	{ "mx", s_ratingsEsrb, s_agesAm },
	{ "br", s_ratingsEsrb, s_agesAm },
	{ "cl", s_ratingsEsrb, s_agesAm },
	{ "pe", s_ratingsEsrb, s_agesAm },
	{ "ar", s_ratingsEsrb, s_agesAm },
	{ "co", s_ratingsEsrb, s_agesAm },
	{ "pa", s_ratingsEsrb, s_agesAm },
	{ "cr", s_ratingsEsrb, s_agesAm },
	{ "ec", s_ratingsEsrb, s_agesAm },
	{ "gt", s_ratingsEsrb, s_agesAm },
	{ "sv", s_ratingsEsrb, s_agesAm },
	{ "py", s_ratingsEsrb, s_agesAm },
	{ "hn", s_ratingsEsrb, s_agesAm },
	{ "bo", s_ratingsEsrb, s_agesAm },
	{ "uy", s_ratingsEsrb, s_agesAm },
	{ "ni", s_ratingsEsrb, s_agesAm },
	{ "gb", s_ratingsPegi, s_agesOt },
	{ "ie", s_ratingsPegi, s_agesOt },
	{ "be", s_ratingsPegi, s_agesOt },
	{ "lu", s_ratingsPegi, s_agesOt },
	{ "nl", s_ratingsPegi, s_agesOt },
	{ "fr", s_ratingsPegi, s_agesOt },
	{ "de", s_ratingsUsk, s_agesOt },
	{ "at", s_ratingsPegi, s_agesOt },
	{ "ch", s_ratingsPegi, s_agesOt },
	{ "it", s_ratingsPegi, s_agesOt },
	{ "pt", s_ratingsPegiPt, s_agesOt },
	{ "dk", s_ratingsPegi, s_agesOt },
	{ "fi", s_ratingsPegi, s_agesOt },
	{ "no", s_ratingsPegi, s_agesOt },
	{ "se", s_ratingsPegi, s_agesOt },
	{ "au", s_ratingsCb, s_agesAu },
	{ "nz", s_ratingsOflc, s_agesOt },
	{ "es", s_ratingsPegi, s_agesOt },
	{ "ru", s_ratingsPcpb, s_agesOt },
	{ "ae", s_ratingsPegi, s_agesOt },
	{ "za", s_ratingsPegi, s_agesOt },
	{ "pl", s_ratingsPegi, s_agesOt },
	{ "gr", s_ratingsPegi, s_agesOt },
	{ "sa", s_ratingsPegi, s_agesOt },
	{ "cz", s_ratingsPegi, s_agesOt },
	{ "tr", s_ratingsPegi, s_agesOt },
	{ "in", s_ratingsPegi, s_agesOt },
	{ "hr", s_ratingsPegi, s_agesOt },
	{ "si", s_ratingsPegi, s_agesOt },
	{ "kw", s_ratingsPegi, s_agesOt },
	{ "il", s_ratingsPegi, s_agesOt },
	{ "ua", s_ratingsPegi, s_agesOt },
	{ "bg", s_ratingsPegi, s_agesOt },
	{ "ro", s_ratingsPegi, s_agesOt },
	{ "hu", s_ratingsPegi, s_agesOt },
	{ "qa", s_ratingsPegi, s_agesOt },
	{ "sk", s_ratingsPegi, s_agesOt },
	{ "bh", s_ratingsPegi, s_agesOt },
	{ "lb", s_ratingsPegi, s_agesOt },
	{ "om", s_ratingsPegi, s_agesOt },
	{ "mt", s_ratingsPegi, s_agesOt },
	{ "is", s_ratingsPegi, s_agesOt },
	{ "cy", s_ratingsPegi, s_agesOt },
	{ "hk", s_ratingsIdb, s_agesOt },
	{ "tw", s_ratingsIdb, s_agesOt },
	{ "sg", s_ratingsMda, s_agesOt },
	{ "my", s_ratingsIdb, s_agesOt },
	{ "id", s_ratingsIdb, s_agesOt },
	{ "th", s_ratingsIdb, s_agesOt },
	{ "kr", s_ratingsGrb, s_agesOt },
	{ NULL, NULL, NULL }
};

GamesView::GamesView(Plugin *plugin)
	: AppView(plugin), m_resourcePlugin(plugin), m_slideBar(NULL), m_levelText(NULL),
	  m_hintButton(NULL), m_level(0), m_previousLevel(0), m_ages(NULL), m_glowing(false)
{
}

GamesView::~GamesView()
{
}

wstring GamesView::GetLevelText(uint32_t level)
{
	if (m_ages != NULL) {
		int32_t age = 0;

		for (const KidsAppAge *entry = m_ages; entry->name != NULL; ++entry) {
			if ((uint32_t)entry->level > level)
				break;
			age = entry->age;
		}
		return MsgDialogFormat(
			wstring(m_resourcePlugin->GetString(IDParam((uint32_t)ID_MSG_LEVEL_AGE))).c_str(),
			FormatNumber(level).c_str(), FormatNumber(age).c_str());
	}
	return MsgDialogFormat(
		wstring(m_resourcePlugin->GetString(IDParam((uint32_t)ID_MSG_LEVEL))).c_str(),
		FormatNumber(level).c_str());
}

void GamesView::UpdateLevelText()
{
	math::v4 restrictedColor(0.42745098f, 1.0f, 0.047058824f, 1.0f);
	math::v4 allowedColor(1.0f, 1.0f, 1.0f, 1.0f);

	if (m_level == 0) {
		m_levelText->SetString(wstring(
			m_resourcePlugin->GetString(IDParam((uint32_t)ID_MSG_NOT_RESTRICTED))));

		ui::Widget *icon = m_levelText->FindChild(IDParam((uint32_t)ID_LEVEL_ICON), 0);

		if (icon != NULL) {
			icon->SetTexture(m_resourcePlugin->GetTexture(IDParam((uint32_t)ID_TEX_ALLOWED)));
			m_levelText->SetColor(allowedColor, NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL,
					      NULL);
		}
		if (m_hintButton != NULL)
			ScePafWidget_F1176ACC(m_hintButton, transition::Type_Popup3, 0.0f, NULL, NULL);
	} else {
		m_levelText->SetString(GetLevelText(m_level));

		ui::Widget *icon = m_levelText->FindChild(IDParam((uint32_t)ID_LEVEL_ICON), 0);

		if (icon != NULL) {
			icon->SetTexture(m_resourcePlugin->GetTexture(IDParam((uint32_t)ID_TEX_RESTRICTED)));
			m_levelText->SetColor(restrictedColor, NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL,
					      NULL);
		}
		if (m_hintButton != NULL)
			ScePafWidget_44B22ACA(m_hintButton, transition::Type_Popup3, 0.0f, NULL, NULL);
	}
}

void GamesView::UpdateMarks()
{
	for (uint32_t i = 0; i < m_marks.size(); ++i) {
		ui::Widget *widget = m_marks[i].widget;

		if (m_level == 0 || m_marks[i].level <= m_level)
			widget->Show(0xff, new paf::Timer(MARK_FADE_TIME), NULL, 0.0f);
		else
			widget->Hide(0xff, new paf::Timer(MARK_FADE_TIME), NULL, 0.0f);
	}
}

void GamesView::FindRatings(string country, const KidsAppRating **ratings, const KidsAppAge **ages)
{
	*ratings = NULL;
	*ages = NULL;
	for (int32_t i = 0; s_regions[i].country != NULL; ++i) {
		if (string(s_regions[i].country) == country) {
			*ratings = s_regions[i].ratings;
			*ages = s_regions[i].ages;
			break;
		}
	}
}

void GamesView::StartGlow(ui::Widget *slideBar)
{
	if (!m_glowing || slideBar == NULL)
		return;

	graph::DrawObj *glow = slideBar->GetDrawObj(ui::SlideBar::OBJ_SLIDER_GLOW);

	if (glow == NULL)
		return;
	glow->SetVisible(true);

	math::v4 bright = glow->GetColor();
	math::v4 dim = bright;

	bright.set_w(1.0f);
	dim.set_w(GLOW_DIM_ALPHA);
	slideBar->SetObjAnim(ui::SlideBar::OBJ_SLIDER_GLOW, GLOW_ANIM_REPEAT | GLOW_ANIM, bright,
			     new paf::Timer(GLOW_TIME, GLOW_TIMER_FUNC), 0);
	slideBar->SetObjAnim(ui::SlideBar::OBJ_SLIDER_GLOW, GLOW_ANIM_REPEAT | GLOW_ANIM, dim,
			     new paf::Timer(GLOW_FADE_TIME), 0);
}

void GamesView::OnKeyCB(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	GamesView *view = (GamesView *)userdata;

	if (view->m_scrollView != NULL && e != NULL && (uint8_t)e->GetDetail() == KEY_UP)
		view->m_scrollView->ScePafWidget_AD706F2A(math::v2(0.0f, -1.0f), NULL);
}

void GamesView::Create(ui::Widget *root)
{

	if (root == NULL)
		return;
	AppView::Create(root);
	if (m_base == NULL) {
		m_resourcePlugin->TemplateOpen(root, IDParam((uint32_t)ID_TEMPLATE),
					       Plugin::TemplateOpenParam());
		m_base = APP_FIND_CHILD(root, ui::Plane, ID_BASE);
		if (m_base != NULL)
			m_base->FindChild(IDParam((uint32_t)APP_ID_CLIPPER), 0)->m_clip_children = true;
		m_panel = root->FindChild(IDParam((uint32_t)ID_SCROLL_VIEW), 0);
	} else {
		m_base->Show(0xff, NULL, NULL, 0.0f);
	}
	m_level = ParentalControlGetContentLevel();
	m_scrollView = APP_FIND_CHILD(m_base, ui::ScrollView, ID_SCROLL_VIEW);
	m_slideBar = APP_FIND_CHILD(m_base, ui::SlideBar, ID_SLIDE_BAR);
	if (m_slideBar != NULL) {
		m_slideBar->AddEventListener(ui::SlideBar::CB_SLIDEBAR_CHANGED,
					     NewListener(this, &GamesView::OnSlide));
		m_slideBar->AddEventListener(ui::SlideBar::CB_SLIDEBAR_DRAG_END,
					     NewListener(this, &GamesView::OnDragEnd));
		m_slideBar->SetMaxValue(SLIDE_VALUE_OFF);

		int32_t value = m_level - 1;

		if (value < 0)
			value = SLIDE_VALUE_OFF;
		else if (value == SLIDE_VALUE_GAP)
			value = SLIDE_VALUE_OFF;
		m_slideBar->SetValue(value, false);
		if (!ScePafWidget_529FB877(m_slideBar->m_env, -1)) {
			m_slideBar->CreateSliderGlow();
			m_glowing = true;
			StartGlow(m_slideBar);
		}
		m_slideBar->AddEventCallback(CB_KEY_PRESSED, OnKeyCB, this);
		m_slideBar->AddEventCallback(CB_KEY_REPEATED, OnKeyCB, this);
	}
	m_levelText = APP_FIND_CHILD(m_base, ui::Text, ID_LEVEL_TEXT);
	m_country = KidsAppGetCountry();
	m_language = KidsAppGetLanguage();

	const KidsAppRating *ratings = NULL;

	FindRatings(m_country, &ratings, &m_ages);

	ui::Widget *levelBox = m_base->FindChild(IDParam((uint32_t)ID_LEVEL_BOX), 0);

	if (levelBox != NULL && m_levelText != NULL) {
		math::v4 size = *levelBox->GetSize(0);
		graph::TextObj *text = static_cast<graph::TextObj *>(m_levelText->GetDrawObj(0));

		if (m_ages != NULL)
			text->SetString(GetLevelText(LONGEST_TEXT_LEVEL));
		else
			text->SetString(wstring(
				m_resourcePlugin->GetString(IDParam((uint32_t)ID_MSG_NOT_RESTRICTED))));

		math::v2 bounds = GetTextBounds(text, math::v2(0.0f, 0.0f));
		intrusive_ptr<graph::Surface> icon =
			m_resourcePlugin->GetTexture(IDParam((uint32_t)ID_TEX_RESTRICTED));

		size.set_x(bounds.extract_x() + icon->GetWidth() + LEVEL_BOX_MARGIN);
		levelBox->SetSize(size, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
	if (m_scrollView != NULL) {
		if (ratings != NULL) {
			ui::Box *box = APP_FIND_CHILD(m_scrollView, ui::Box, ID_MARK_BOX);

			if (box != NULL) {
				if (ratings == s_ratingsOflc) {
					ui::Box::LayoutVars vars = box->GetLayoutVars();

					vars.space = OFLC_MARK_SPACE;
					box->SetLayoutVars(vars);
				}
				m_marks.clear();
				for (int32_t i = 0; ratings[i].name != NULL; ++i) {
					ui::Widget *widget = m_resourcePlugin->CreateWidget(
						box, "plane", IDParam(ratings[i].name),
						IDParam("style_plane_surface_size"));

					if (widget != NULL) {
						widget->SetAdjust(2, 2, 2);
						widget->SetTexture(m_resourcePlugin->GetTexture(ratings[i].icon));
						widget->Hide(0xff, NULL, NULL, 0.0f);

						Mark mark = { widget, ratings[i].level };

						m_marks.push_back(mark);
					}
				}
			}
		} else {
			ui::Widget *group = m_scrollView->FindChild(IDParam((uint32_t)ID_MARK_GROUP), 0);

			if (group != NULL)
				group->DestroyWidget();

			ui::Widget *above = m_scrollView->FindChild(IDParam((uint32_t)ID_SPACE_ABOVE), 0);

			if (above != NULL)
				above->SetSize(math::v4(0.0f, NO_MARKS_SPACE_ABOVE, 0.0f, 0.0f), NULL,
					       ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

			ui::Widget *below = m_scrollView->FindChild(IDParam((uint32_t)ID_SPACE_BELOW), 0);

			if (below != NULL)
				below->SetSize(math::v4(0.0f, NO_MARKS_SPACE_BELOW, 0.0f, 0.0f), NULL,
					       ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		}
	}
	for (int32_t i = 0; i < SLIDE_VALUE_COUNT; ++i) {
		const IDParam &id = s_levelTextIds[i];
		ui::Text *label = m_base->FindChild(id, 0) != NULL &&
			m_base->FindChild(id, 0)->IsInherit(ui::Text::TypeName()) ?
			static_cast<ui::Text *>(m_base->FindChild(id, 0)) : NULL;

		if (label == NULL)
			continue;
		if (i == SLIDE_VALUE_OFF) {
			label->AddEventListener(ui::Handler::CB_STATE_READY,
						NewListener(this, &GamesView::FitOffText));
		} else if (i == SLIDE_VALUE_GAP) {
			label->SetString(ToWide(string("")));
		} else {
			label->SetString(FormatNumber(i + 1));
		}
	}
	m_hintButton = APP_FIND_CHILD(m_base, ui::ButtonBase, ID_BUTTON_HINT);
	if (m_hintButton != NULL) {
		if (m_ages != NULL) {
			m_hintButton->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
						       NewListener(this, &GamesView::OpenHint));
		} else {
			m_hintButton->DestroyWidget();
			m_hintButton = NULL;
		}
	}
	UpdateMarks();
	UpdateLevelText();
	CreateHeader(m_base, IDParam((uint32_t)ID_MSG_TITLE));
	CreateFooter(m_base);
	if (ratings != NULL) {
		ui::Plane *footer = APP_FIND_CHILD(m_base, ui::Plane, ID_FOOTER);

		if (footer != NULL) {
			m_resourcePlugin->TemplateOpen(footer, IDParam((uint32_t)ID_TEMPLATE_RATING),
						       Plugin::TemplateOpenParam());

			ui::Button *button = APP_FIND_CHILD(footer, ui::Button, ID_BUTTON_RATING);

			if (button != NULL) {
				button->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
							 NewListener(this, &GamesView::OpenRatingPage));

				ui::FocusShape shape;

				shape.m_shape = RATING_FOCUS_SHAPE;
				ScePafWidget_13B246E0(button, &shape);
				if (m_okButton != NULL && m_cancelButton != NULL) {
					m_okButton->SetFocusDirectionWidget(APP_FOCUS_DIRECTION_LEFT, button);
					m_cancelButton->SetFocusDirectionWidget(APP_FOCUS_DIRECTION_RIGHT,
										button);
				}
			}
		}
	}
	if (m_okButton != NULL) {
		math::v4 size = *m_okButton->GetSize(0);

		size.set_x(FOOTER_BUTTON_WIDTH);
		m_okButton->SetSize(size, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
	if (m_cancelButton != NULL) {
		math::v4 size = *m_cancelButton->GetSize(0);

		size.set_x(FOOTER_BUTTON_WIDTH);
		m_cancelButton->SetSize(size, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
}

void GamesView::Destroy()
{
	m_slideBar = NULL;
	m_level = 0;
	m_levelText = NULL;
	AppView::Destroy();
}

void GamesView::OnCancel()
{
	Notify(APP_VIEW_EVENT_CANCEL, NULL);
}

void GamesView::OnOk()
{
	/* a level no stricter than the saved one takes effect without closing the applications */
	if (m_level == 0 || (ParentalControlReadContentLevel() != 0 &&
			     (uint32_t)m_level >= (uint32_t)ParentalControlReadContentLevel()))
		Notify(APP_VIEW_EVENT_OK, NULL);
	else
		OpenConfirmDialog();
}

void GamesView::OnSlide()
{
	m_glowing = false;

	ui::SlideBar *slideBar = m_slideBar;

	if (slideBar != NULL) {
		graph::DrawObj *glow = slideBar->GetDrawObj(ui::SlideBar::OBJ_SLIDER_GLOW);

		if (glow != NULL && glow->m_flags.m_visible) {
			slideBar->KillObjAnim(ui::SlideBar::OBJ_SLIDER_GLOW, GLOW_ANIM);
			glow->SetVisible(false);
		}
	}
	/* the gap is passed over, to the side the slider did not come from */
	if (m_slideBar->m_value == SLIDE_VALUE_GAP) {
		if (m_previousLevel == 0)
			m_slideBar->SetValue(LEVEL_MAX - 1, true);
		else
			m_slideBar->SetValue(SLIDE_VALUE_OFF, true);
	}

	int32_t level = m_slideBar->m_value + 1;

	if (level > LEVEL_MAX)
		level = 0;
	if (m_level != level) {
		m_level = level;
		ParentalControlSetContentLevel(level);
		UpdateMarks();
		UpdateLevelText();
	}
}

void GamesView::OnDragEnd()
{
	int32_t level = m_slideBar->m_value + 1;

	if (level > LEVEL_MAX)
		level = 0;
	m_previousLevel = level;
}

void GamesView::OpenHint()
{
	CommonGuiListDialogParam param;

	param.resourcePlugin = m_resourcePlugin;
	param.heading = GetLevelText(m_level);
	SceCommonGuiDialog_D44D1EFB(
		&param, 0, 1, wstring(m_resourcePlugin->GetString(IDParam((uint32_t)ID_MSG_HINT))));
	SceCommonGuiDialog_BACBA7F2(&param);
}

void GamesView::GetLegalUrl(string *url, const char *country, const char *page,
			    const char *language)
{
	*url = LEGAL_URL;

	/* the countries that take Taiwan's documents in English */
	const char *asianCountries[] = { "hk", "my", "id", "hk", NULL };

	for (const char **asian = asianCountries; *asian != NULL; ++asian) {
		if (sce_paf_strcmp(*asian, country) == 0) {
			*url += "tw_";
			*url += page;
			*url += "_en.html";
			return;
		}
	}
	*url += country;
	*url += "_";
	*url += page;
	*url += "_";
	*url += language;
	*url += ".html";
}

void GamesView::OpenRatingPage()
{
	string url;

	GetLegalUrl(&url, m_country.c_str(), LEGAL_PAGE_RATING, m_language.c_str());
	LaunchWebBrowser(url);
}

void GamesView::OnConfirmYes()
{
	sceAppMgrDestroyOtherApp();
	Notify(APP_VIEW_EVENT_OK, NULL);
}

void GamesView::OnConfirmNo()
{
}

void GamesView::FitOffText()
{
	if ((ScePafMisc_C51EF81D() & SYSTEM_TEXT_ENLARGED) == 0)
		return;

	ui::Widget *levelBox = m_base->FindChild(IDParam((uint32_t)ID_LEVEL_BOX), 0);
	math::v4 levelSize = *levelBox->GetSize(0);
	ui::Widget *group = m_base->FindChild(IDParam((uint32_t)ID_LABEL_GROUP), 0);
	ui::Widget *off = m_base->FindChild(IDParam((uint32_t)ID_LABEL_OFF), 0);

	if (levelSize.extract_x() + LABEL_GROUP_MARGIN > group->GetSize(0)->extract_x() ||
	    off->GetSize(0)->extract_x() > LABEL_OFF_WIDTH) {
		group->SetAdjust(0);

		math::v4 size = *group->GetSize(0);

		size.set_x(LABEL_GROUP_WIDTH);
		group->SetSize(size, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
}
