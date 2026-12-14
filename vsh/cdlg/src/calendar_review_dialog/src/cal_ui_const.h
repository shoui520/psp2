/*
 * Sony Calendar Review Dialog screen/content size constants (matches the 4-v4
 * __sti block in calendar_review_dialog_plugin.cpp, calendar_review_dialog.cpp,
 * calendar_review_view.cpp, calendar_view_base.cpp, schedule_detail_view.cpp,
 * and calendar_date_util.cpp).
 */
#ifndef CALENDAR_REVIEW_CAL_UI_CONST_H
#define CALENDAR_REVIEW_CAL_UI_CONST_H

#include <math/using_vectormath/v4.h>

static const paf::math::v4 kCalScreenSizeWithInfobar(960.0f, 512.0f, 0.0f, 0.0f);
static const paf::math::v4 kCalScreenSizeFull(960.0f, 544.0f, 0.0f, 0.0f);
static const paf::math::v4 kCalContentSizeWithInfobar(960.0f, 512.0f - 64.0f, 0.0f, 0.0f);
static const paf::math::v4 kCalContentSizeFull(960.0f, 544.0f - 64.0f, 0.0f, 0.0f);

#endif /* CALENDAR_REVIEW_CAL_UI_CONST_H */
