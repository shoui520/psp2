/*
 * Texts and their sizes, and the web browser. Names ours.
 */
#ifndef KIDS_APP_UTIL_H
#define KIDS_APP_UTIL_H

#include <stdint.h>
#include <common/char_encoding.h>
#include <std/stdio.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/text/text_layout.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <widget/core/widget.h>
#include "kids_app_exit.h"

/* the text's parts between the separators */
paf::vector<paf::wstring> SplitText(const paf::wstring &text, wchar_t separator);
/* lays the text out in no more than the lines: wider by the margin, or smaller */
bool FitTextLayout(const paf::common::SharedPtr<paf::graph::TextLayout> &layout,
		   const paf::math::v2 &size, uint32_t maxLines, float margin, float minPoint);
/* seconds as hours and minutes, with a sign for a change */
paf::wstring FormatDuration(int32_t seconds, bool sign);
/* FormatDuration's text read again */
void ParseDuration(const paf::wstring &text, int32_t *hours, int32_t *minutes);
int32_t LaunchWebBrowser(const paf::string &url);
/* the size the text takes when it is laid out in the given size, or its own */
paf::math::v2 GetTextBounds(paf::graph::TextObj *text, const paf::math::v2 &size);

/* a widget's size without its depth */
static inline paf::math::v2 GetPlaneSize(const paf::math::v4 &size)
{
	return paf::math::v2(size.extract_x(), size.extract_y());
}

/* the text in UTF-16 */
static inline paf::wstring ToWide(const paf::string &text)
{
	paf::wstring wide;

	paf::common::Utf8ToUtf16(text, &wide, 0);
	return wide;
}

/* the number's digits */
static inline paf::wstring FormatNumber(int64_t number)
{
	char digits[64];

	sce_paf_snprintf(digits, sizeof(digits), "%lld", number);
	return ToWide(paf::string(digits));
}

/* makes a text fit its object, and ends it with an ellipsis where it does not */
class TextFitter {
public:
	TextFitter(float margin, float minPoint, int32_t maxLines)
		: m_margin(margin), m_minPoint(minPoint), m_maxLines(maxLines)
	{
	}

	bool Fit(paf::graph::TextObj *text, const paf::math::v2 &size);

	float m_margin;
	float m_minPoint;
	int32_t m_maxLines;
};

#endif
