/*
 * kids_app_util.h's functions.
 */
#include <stddef.h>
#include <stdint.h>
#include <std/math.h>
#include <std/new>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string>
#include <common/char_encoding.h>
#include <graphics/text/text_layout.h>
#include <graphics/text/text_style.h>
#include <appmgr.h>
#include "web_browser.h"
#include "kids_app_util.h"

using namespace paf;

/* how the browser opens the page: beside the application (name ours) */
#define WEB_BROWSER_LAUNCH_MODE	1

#define KIDS_APP_NAME	"NPXS10094"

vector<wstring> SplitText(const wstring &text, wchar_t separator)
{
	vector<wstring> parts;
	size_t begin = 0;

	for (;;) {
		size_t end = text.find_first_of(separator, begin);

		if (end == wstring::npos)
			break;
		parts.push_back(text.substr(begin, end - begin));
		begin = end + 1;
	}
	parts.push_back(text.substr(begin, text.length() - begin));
	return parts;
}

bool FitTextLayout(const common::SharedPtr<graph::TextLayout> &layout, const math::v2 &size,
		   uint32_t maxLines, float margin, float minPoint)
{
	uint32_t lines;

	layout->GetLineCount(lines);
	if (lines <= maxLines)
		return true;

	math::v2 wide = size;

	wide.set_x(size.extract_x() + margin);
	layout->SetLayoutAttribute(graph::TextLayoutAttribute_Size, wide);
	layout->Update(NULL, NULL, NULL);
	layout->GetLineCount(lines);
	if (lines <= maxLines)
		return true;
	layout->SetLayoutAttribute(graph::TextLayoutAttribute_Size, size);

	float point = 0.0f;

	layout->GetStyleAttribute(graph::TextStyleAttribute_Point, 0, point);
	if (minPoint == 0.0f || minPoint >= point)
		return false;
	layout->SetStyleAttribute(graph::TextStyleAttribute_Point, 0, 0, minPoint);
	return FitTextLayout(common::SharedPtr<graph::TextLayout>(layout), math::v2(size), maxLines,
			     margin, minPoint);
}

wstring FormatDuration(int32_t seconds, bool sign)
{
	char text[32] = { '\0' };
	const char *format;
	float value;

	if (sign) {
		if (seconds < 0) {
			value = -seconds / 60.0f;
			format = "- %02d:%02d";
		} else {
			value = seconds / 60.0f;
			if (seconds == 0)
				format = "%02d:%02d";
			else
				format = "+ %02d:%02d";
		}
	} else {
		value = seconds / 60.0f;
		format = "%02d:%02d";
	}

	int minutes = (int)sce_paf_ceilf(value);

	sce_paf_snprintf(text, sizeof(text), format, minutes / 60, minutes % 60);
	return ToWide(string(text));
}

static inline int32_t ToInt(const wstring &text)
{
	string narrow;

	common::Utf16ToUtf8(text, &narrow);
	return sce_paf_atoi(narrow.c_str());
}

void ParseDuration(const wstring &text, int32_t *hours, int32_t *minutes)
{
	*hours = 0;
	*minutes = 0;

	vector<wstring> parts = SplitText(text, L':');

	if (parts.size() != 2)
		return;
	*hours = ToInt(parts.at(0));
	*minutes = ToInt(parts.at(1));
}

int32_t LaunchWebBrowser(const string &url)
{
	SceAppUtilWebBrowserParam param = {
		(const SceChar8 *)url.c_str(), url.length(), WEB_BROWSER_LAUNCH_MODE, 0
	};

	return WebBrowserLaunch(&param);
}

/* a text object's attributes, given to a layout or a style of its own */
template<class T>
static inline T GetLayoutAttribute(graph::TextObj *text, graph::TextLayoutAttribute attribute)
{
	T value;

	text->GetLayoutAttribute(attribute, value);
	return value;
}

template<class T>
static inline T GetStyleAttribute(graph::TextObj *text, graph::TextStyleAttribute attribute)
{
	T value = 0;

	text->GetStyleAttribute(attribute, 0, value);
	return value;
}

static inline void CopyStyle(graph::TextStyle &style, graph::TextObj *text)
{
	style.SetStyleAttribute(graph::TextStyleAttribute_Point,
				GetStyleAttribute<float>(text, graph::TextStyleAttribute_Point));
	style.SetStyleAttribute(graph::TextStyleAttribute_Bold,
				GetStyleAttribute<bool>(text, graph::TextStyleAttribute_Bold));
	style.SetStyleAttribute(graph::TextStyleAttribute_EnlargeFontSize,
				GetStyleAttribute<bool>(text,
							graph::TextStyleAttribute_EnlargeFontSize));
}

static inline math::v2 GetObjectSize(graph::TextObj *text)
{
	return math::v2(text->m_size.extract_x(), text->m_size.extract_y());
}

math::v2 GetTextBounds(graph::TextObj *text, const math::v2 &size)
{
	common::SharedPtr<graph::TextLayout> layout(new graph::TextLayout(NULL, NULL));

	if (size == math::v2(0.0f, 0.0f))
		layout->SetLayoutAttribute(graph::TextLayoutAttribute_Size, GetObjectSize(text));
	else
		layout->SetLayoutAttribute(graph::TextLayoutAttribute_Size, size);
	layout->SetLayoutAttribute(graph::TextLayoutAttribute_MaxLineCount,
				   GetLayoutAttribute<int32_t>(text,
							       graph::TextLayoutAttribute_MaxLineCount));
	layout->SetLayoutAttribute(graph::TextLayoutAttribute_AdjustX,
				   GetLayoutAttribute<bool>(text, graph::TextLayoutAttribute_AdjustX));
	layout->SetLayoutAttribute(graph::TextLayoutAttribute_AdjustY,
				   GetLayoutAttribute<bool>(text, graph::TextLayoutAttribute_AdjustY));
	layout->SetLayoutAttribute(graph::TextLayoutAttribute_Ellipsis,
				   GetLayoutAttribute<bool>(text, graph::TextLayoutAttribute_Ellipsis));
	layout->SetLayoutAttribute(graph::TextLayoutAttribute_WordWrap,
				   GetLayoutAttribute<bool>(text, graph::TextLayoutAttribute_WordWrap));

	graph::TextStyle style;

	CopyStyle(style, text);
	layout->SetStyle(0, 0, style);

	wstring string;

	text->GetString(string);
	layout->SetString(string);
	layout->Update(NULL, NULL, NULL);

	math::v2 bounds;

	layout->GetBounds(bounds);
	return bounds;
}

bool TextFitter::Fit(graph::TextObj *text, const math::v2 &size)
{
	bool ellipsis = false;

	text->GetLayoutAttribute(graph::TextLayoutAttribute_Ellipsis, ellipsis);
	if (ellipsis)
		return true;

	float margin = m_margin;
	float minPoint = m_minPoint;
	int32_t maxLines = m_maxLines;
	int32_t lineCount;

	text->GetLayoutAttribute(graph::TextLayoutAttribute_MaxLineCount, lineCount);

	common::SharedPtr<graph::TextLayout> layout(new graph::TextLayout(NULL, NULL));
	math::v2 fitted(0.0f, 0.0f);

	if (size == math::v2(0.0f, 0.0f))
		layout->SetLayoutAttribute(graph::TextLayoutAttribute_Size, GetObjectSize(text));
	else
		layout->SetLayoutAttribute(graph::TextLayoutAttribute_Size, size);
	layout->SetLayoutAttribute(graph::TextLayoutAttribute_AdjustX, false);
	layout->SetLayoutAttribute(graph::TextLayoutAttribute_AdjustY, true);
	layout->SetLayoutAttribute(graph::TextLayoutAttribute_Ellipsis, false);
	layout->SetLayoutAttribute(graph::TextLayoutAttribute_WordWrap, true);
	layout->SetLayoutAttribute(graph::TextLayoutAttribute_MaxLineCount, 0);

	graph::TextStyle style;
	float point = 0.0f;

	text->GetStyleAttribute(graph::TextStyleAttribute_Point, 0, point);
	style.SetStyleAttribute(graph::TextStyleAttribute_Point, point);
	style.SetStyleAttribute(graph::TextStyleAttribute_Bold,
				GetStyleAttribute<bool>(text, graph::TextStyleAttribute_Bold));
	style.SetStyleAttribute(graph::TextStyleAttribute_EnlargeFontSize,
				GetStyleAttribute<bool>(text,
							graph::TextStyleAttribute_EnlargeFontSize));
	layout->SetStyle(0, 0, style);

	wstring string;

	text->GetString(string);
	layout->SetString(string);
	layout->Update(NULL, NULL, NULL);

	math::v3 objectSize = text->m_size;

	fitted = math::v2(objectSize.extract_x(), objectSize.extract_y());

	bool fits = FitTextLayout(common::SharedPtr<graph::TextLayout>(layout), fitted, lineCount,
				  margin, minPoint);
	math::v2 laidOut;

	layout->GetLayoutAttribute(graph::TextLayoutAttribute_Size, laidOut);
	text->SetSize(math::v3(laidOut.extract_x(), laidOut.extract_y(), 0.0f));
	layout->GetStyleAttribute(graph::TextStyleAttribute_Point, 0, point);
	text->SetStyleAttribute(graph::TextStyleAttribute_Point, 0, 0, point);
	if (!fits) {
		if (maxLines > 0) {
			text->SetLayoutAttribute(graph::TextLayoutAttribute_WordWrap, true);
			text->SetLayoutAttribute(graph::TextLayoutAttribute_MaxLineCount, maxLines);
		}
		text->SetLayoutAttribute(graph::TextLayoutAttribute_Ellipsis, true);
	}
	text->Update();
	return fits;
}

int32_t KidsAppExit()
{
	return sceAppMgrDestroyAppByName(KIDS_APP_NAME);
}
