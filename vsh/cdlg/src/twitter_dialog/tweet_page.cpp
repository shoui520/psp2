/*
 * SceTwitterDialogPlugin: TwitterLoginSubPage and TweetPage UI controller.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <math/using_vectormath/v3.h>
#include <math/using_vectormath/v4.h>
#include <timer/timer.h>
#include <thread/thread.h>
#include <common/shared_ptr.h>
#include <common/encoded_string.h>
#include <common/string_util.h>
#include <graphics/surface/surface.h>
#include <graphics/drawobj/plane_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/text/text_style.h>
#include <widget/core/widget.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/w_button.h>
#include <widget/core/event.h>
#include "tw_image_loader.h"
#include "twitter_dialog.h"

using namespace paf;

static math::v4 s_defaultTextClip(706.0f, 137.0f, 0.0f, 0.0f);

/* Spec for CreateTextObjWithSpec */
struct TwTextObjSpec {
	float fontSize;
	bool bold;
	bool shadow;
	bool underline;
	bool strike;
	bool wordWrap;
	bool ellipsis;
	uint8_t pad[2];
	int32_t alignX;
	int32_t alignY;
	int32_t textAlign;
	math::v4 textColor;
	math::v4 shadowColor;
};

static graph::TextObj *CreateTextObjWithSpec(const TwTextObjSpec &spec)
{
	graph::TextObj *obj = new graph::TextObj(graph::TextObjStyle());

	if (obj == NULL)
		return NULL;

	obj->SetLayoutAttribute((graph::TextLayoutAttribute)0, spec.alignX);
	obj->SetLayoutAttribute((graph::TextLayoutAttribute)1, spec.alignY);
	obj->SetLayoutAttribute((graph::TextLayoutAttribute)2, spec.textAlign);
	obj->SetLayoutAttribute((graph::TextLayoutAttribute)9, spec.bold);
	obj->SetLayoutAttribute((graph::TextLayoutAttribute)10, spec.shadow);
	obj->SetLayoutAttribute((graph::TextLayoutAttribute)13, spec.underline);
	obj->SetLayoutAttribute((graph::TextLayoutAttribute)15, spec.strike);

	graph::TextStyle style;

	style.SetStyleAttribute((graph::TextStyleAttribute)1, spec.fontSize);
	style.SetStyleAttribute((graph::TextStyleAttribute)2, spec.textColor);
	style.SetStyleAttribute((graph::TextStyleAttribute)3, spec.shadowColor);
	style.SetStyleAttribute((graph::TextStyleAttribute)7, spec.wordWrap);
	style.SetStyleAttribute((graph::TextStyleAttribute)12, spec.ellipsis);
	obj->SetStyle(0, 0, style);
	return obj;
}

/* Member-function EventListener adapter matching Sony's TweetPage callbacks */
template <typename T>
class TwMemberEventListener : public ui::EventListener {
public:
	typedef void (T::*Method)();

	TwMemberEventListener(T *obj, Method fn) : m_obj(obj), m_fn(fn) {}
	virtual ~TwMemberEventListener() {}
	virtual int32_t Do(int32_t type, ui::Handler *self, ui::Event *e)
	{
		(void)type;
		(void)self;
		(void)e;
		if (m_killed)
			return (int32_t)0x80AF4101;
		(m_obj->*m_fn)();
		return 0;
	}

	T *m_obj;
	Method m_fn;
};

__attribute__((noinline)) static graph::TextObj *CreateTweetBodyTextObj()
{
	static TwTextObjSpec s_bodySpec = {
		20.0f, false, true, false, false, true, false, { 0, 0 },
		2, 2, 2,
		math::v4(1.0f, 1.0f, 1.0f, 1.0f),
		math::v4(0.0f, 0.0f, 0.0f, 0.5f)
	};

	return CreateTextObjWithSpec(s_bodySpec);
}

__attribute__((noinline)) static graph::TextObj *CreateScreenNameTextObj()
{
	static TwTextObjSpec s_nameSpec = {
		20.0f, false, true, false, false, true, false, { 0, 0 },
		0, 0, 0,
		math::v4(1.0f, 1.0f, 1.0f, 1.0f),
		math::v4(0.0f, 0.0f, 0.0f, 0.5f)
	};

	return CreateTextObjWithSpec(s_nameSpec);
}

/* TwitterLoginSubPage */
TwitterLoginSubPage::TwitterLoginSubPage()
	: m_owner(NULL), m_pageWidget(NULL), m_mode(0), m_colorFlag(0), m_dimHeader(0)
{
	sce_paf_memset(&m_bgColor, 0, sizeof(m_bgColor));
	sce_paf_memset(&m_textColor, 0, sizeof(m_textColor));
}

TwitterLoginSubPage::~TwitterLoginSubPage()
{
}

void TwitterLoginSubPage::OnPageInit(ui::Widget *pageWidget)
{
	m_pageWidget = pageWidget;

	TwLoginSubParam param;

	sceClibMemset(&param, 0, sizeof(param));
	param.sdkVersion = 0x03650011U;
	param.commonParam.magic =
		SCE_COMMON_DIALOG_MAGIC_NUMBER + (SceUInt32)(uintptr_t)&param.commonParam;
	param.mode = m_mode;
	param.textColor = m_textColor;
	param.colorFlag = m_colorFlag;
	param.dimHeader = m_dimHeader;
	SceCommonDialog_463DB9ED(&param);
}

void TwitterLoginSubPage::OnFinished()
{
	sceTwLoginDialogTerm();
	if (m_owner != NULL)
		m_owner->ClosePage(TW_PAGE_LOGIN_SUB_ID);
}

void TwitterLoginSubPage::OnFailed(SceInt32 resultCode)
{
	sceTwLoginDialogTerm();
	if (m_owner != NULL) {
		m_owner->ClosePage(TW_PAGE_LOGIN_SUB_ID);
		m_owner->FinishDialog(resultCode);
	}
}

/* TweetPage */
TweetPage::TweetPage()
	: m_owner(NULL), m_pageWidget(NULL), m_initialText(), m_initialMediaPath(),
	  m_colorFlag(0), m_disablePhotoImport(0), m_requireText(0), m_requirePhoto(0),
	  m_hideRemoveButton(0), m_reservedFlag(0), m_photoFilter(0),
	  m_contentRoot(NULL), m_textBox(NULL), m_headerBox(NULL), m_scrollBox(NULL),
	  m_previewImage(NULL), m_removeBtn(NULL), m_photoBtn(NULL),
	  m_charsPerMedia(21), m_shortUrlLen(22), m_shortUrlHttpsLen(23),
	  m_textLineCount(0), m_textBoxHeight(89.0f),
	  m_mediaPath(), m_previewWidth(0.0f), m_previewHeight(0.0f), m_tweetUtf8()
{
	m_bgColor.r = 0;
	m_bgColor.g = 0;
	m_bgColor.b = 0;
	m_bgColor.a = 0;
	m_textColor.r = 0;
	m_textColor.g = 0;
	m_textColor.b = 0;
	m_textColor.a = 0;
}

TweetPage::~TweetPage()
{
	m_contentRoot = NULL;
	m_previewImage = NULL;
	m_removeBtn = NULL;
}

const char *TweetPage::GetTweetText() const
{
	return m_tweetUtf8.CStr();
}

const char *TweetPage::GetMediaPath() const
{
	return m_mediaPath.c_str();
}

void TweetPage::SetParams(const TwitterDialogParam &param)
{
	common::EncodedString enc;

	ScePafMisc_C11CB5E4(&enc, param.initialMediaPath, common::EncodedString::Encoding_Utf8);
	const char *mediaUtf8 = ScePafMisc_A7C6AF5C(&enc);
	m_initialMediaPath.assign(mediaUtf8, (mediaUtf8 != NULL) ? sce_paf_strlen(mediaUtf8) : 0);
	ScePafMisc_B45A7521(&enc);

	ScePafMisc_C11CB5E4(&enc, param.initialText, common::EncodedString::Encoding_Utf8);
	const wchar_t *textUtf16 = ScePafMisc_53948F03(&enc);
	m_initialText.assign(textUtf16, (textUtf16 != NULL) ? sce_paf_wcslen(textUtf16) : 0);
	ScePafMisc_B45A7521(&enc);

	if (param.commonParam.bgColor != NULL) {
		m_bgColor.r = param.commonParam.bgColor->r;
		m_bgColor.g = param.commonParam.bgColor->g;
		m_bgColor.b = param.commonParam.bgColor->b;
		m_bgColor.a = 0xFF;
	}
	m_textColor.r = param.textColor.r;
	m_textColor.g = param.textColor.g;
	m_textColor.b = param.textColor.b;
	m_textColor.a = 0xFF;
	m_colorFlag = param.colorFlag;
	m_disablePhotoImport = param.disablePhotoImport;
	m_requireText = param.requireText;
	m_requirePhoto = param.requirePhoto;
	m_hideRemoveButton = param.hideRemoveButton;
	m_reservedFlag = param.reservedFlag;
	m_photoFilter = param.photoFilter;
}

void TweetPage::UpdateScrollPosition()
{
	if (m_contentRoot == NULL || m_textBox == NULL || m_scrollBox == NULL)
		return;

	float targetY = 32.0f;

	if (!m_mediaPath.empty()) {
		float boxH = m_scrollBox->GetSize(1)->extract_y();

		if (boxH > 270.0f)
			targetY = (boxH + 32.0f) - 270.0f;
	}

	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	math::v4 curPos = m_contentRoot->GetPos(1, NULL, zero);
	float boxH = m_scrollBox->GetSize(1)->extract_y();
	int animCurve = 25;
	float overflow = 0.0f;

	if (m_textBox->IsEditing()) {
		targetY = (boxH + 64.0f) - 16.0f;
		if (!m_mediaPath.empty())
			targetY -= (m_previewHeight + 16.0f);
		overflow = (boxH - targetY) - 266.0f;
		animCurve = 32;

		ui::Widget *hint = m_contentRoot->FindChild(IDParam("", TW_WIDGET_GUIDE_TEXT_ID), 0);

		if (hint != NULL) {
			math::v4 dim(0.35f, 0.35f, 0.35f, 0.0f);

			hint->SetColor(dim, new Timer(0.0f, 0, 0, -1, NULL), 0x10001, 2, 0.0f,
				       NULL, NULL);
		}
	} else {
		uint32_t textLen = 0;

		m_textBox->GetLength(textLen);
		overflow = (boxH - targetY) - 266.0f;

		ui::Widget *hint = m_contentRoot->FindChild(IDParam("", TW_WIDGET_GUIDE_TEXT_ID), 2);

		if (hint != NULL) {
			math::v4 col(0.35f, 0.35f, 0.35f, (textLen != 0) ? 0.0f : 1.0f);

			hint->SetColor(col, new Timer(0.0f, 0, 0, -1, NULL), 0x10001, 2, 0.0f,
				       NULL, NULL);
		}
	}

	if (overflow > 0.0f)
		targetY += overflow;

	if (curPos.extract_y() != targetY) {
		if (targetY + 55.0f + 40.0f > 256.0f)
			targetY = 161.0f;
		m_contentRoot->KillAnim(0x10000);
		math::v4 newPos(0.0f, targetY, 0.0f, 0.0f);

		m_contentRoot->SetPos(newPos, new Timer(0.25f, animCurve, 0, -1, NULL), 0x10000,
				      2, 0.0f, NULL, NULL);
	}
}

void TweetPage::UpdateLayout()
{
	if (m_contentRoot == NULL || m_scrollBox == NULL || m_textBox == NULL)
		return;

	bool hasMedia = !m_mediaPath.empty();
	float textH = m_textBoxHeight + 15.0f;

	if (hasMedia) {
		if (textH < 44.0f)
			textH = 44.0f;
		if (textH > 120.0f)
			textH = 120.0f;
	} else {
		if (textH < 120.0f)
			textH = 120.0f;
		if (textH > 144.0f)
			textH = 144.0f;
	}

	float totalH = textH;

	if (hasMedia) {
		totalH = m_previewHeight + 26.0f + 22.0f + textH;
		if (totalH < 192.0f)
			totalH = 192.0f;
		if (totalH > 354.0f)
			totalH = 354.0f;
	} else {
		if (totalH < 116.0f)
			totalH = 116.0f;
		if (totalH > 154.0f)
			totalH = 154.0f;
	}

	math::v4 boxSize = *m_scrollBox->GetSize(1);
	math::v4 tbSize = *m_textBox->GetSize(1);
	float boxDiff = boxSize.extract_y() - totalH;

	if (boxDiff != 0.0f) {
		boxSize.set_y(totalH);
		m_scrollBox->SetSize(boxSize, new Timer(0.25f, 21, 0, -1, NULL), 0x10004, 2, 0.0f,
				     NULL, NULL);
		for (int i = 0; i < 2; ++i) {
			m_scrollBox->SetObjAnim(i, 0x20200, boxSize,
						new Timer(0.25f, 21, 0, -1, NULL), 2);
		}
		if (m_scrollOverlay != NULL) {
			m_scrollOverlay->SetSize(boxSize, new Timer(0.25f, 21, 0, -1, NULL),
						 0x10004, 0, 0.0f, NULL, NULL);
		}
	}

	float tbDiff = tbSize.extract_y() - textH;

	if (tbDiff != 0.0f) {
		tbSize.set_y(textH);
		m_textBox->SetSize(tbSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	}

	if (boxDiff != 0.0f || tbDiff != 0.0f) {
		if (m_previewImage != NULL) {
			math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			math::v4 tbPos = m_textBox->GetPos(0, NULL, zero);
			math::v4 tbSz0 = *m_textBox->GetSize(0);
			float previewY = (tbPos.extract_y() - tbSz0.extract_y()) - 26.0f;
			math::v4 prevPos = m_previewImage->GetPos(0, NULL, zero);

			if (prevPos.extract_y() != previewY) {
				prevPos.set_y(previewY);
				m_previewImage->SetPos(prevPos,
						       new Timer(0.25f, 21, 0, -1, NULL),
						       0x10000, 0, 0.0f, NULL, NULL);
				if (m_removeBtn != NULL) {
					math::v4 rmPos = m_removeBtn->GetPos(0, NULL, zero);

					rmPos.set_x(prevPos.extract_x() - 8.0f);
					rmPos.set_y(prevPos.extract_y() + 8.0f);
					m_removeBtn->SetPos(rmPos,
							    new Timer(0.25f, 21, 0, -1, NULL),
							    0x10000, 0, 0.0f, NULL, NULL);
				}
			}
		}
		UpdateScrollPosition();
	}
}

SceUInt32 TweetPage::ComputeTweetLength(const LxWString &text) const
{
	static const LxWString s_httpPrefix(L"http", sce_paf_wcslen(L"http"));
	static const LxWString s_httpScheme(L"http://", sce_paf_wcslen(L"http://"));
	static const LxWString s_httpsScheme(L"https://", sce_paf_wcslen(L"https://"));
	static const wchar_t s_urlBoundaryChars[] =
		L"\\-/\"'!=_@\xFF20#\xFF03.";

	const wchar_t *str = text.CStr();
	SceSize len = text.Length();
	SceUInt32 effectiveLen = (SceUInt32)len;
	SceSize pos = 0;

	while (pos < len) {
		SceSize idx = text.Find(s_httpPrefix.CStr(), pos, s_httpPrefix.Length());

		if (idx == (SceSize)-1)
			break;
		pos += s_httpPrefix.Length();
		if (idx > 0) {
			wchar_t prev = str[idx - 1];

			if ((prev >= L'0' && prev <= L'9') ||
			    (prev >= L'a' && prev <= L'z') ||
			    (prev >= L'A' && prev <= L'Z') ||
			    (prev >= 0x202A && prev <= 0x202E) ||
			    sce_paf_wcschr(s_urlBoundaryChars, prev) != NULL)
				continue;
		}

		SceUInt32 shortLen = 0;
		SceSize schemeLen = 0;

		if (sce_paf_wcscmp(text.Substr(idx, s_httpScheme.Length()).CStr(),
				   s_httpScheme.CStr()) == 0) {
			shortLen = (SceUInt32)m_shortUrlLen;
			schemeLen = s_httpScheme.Length();
		} else if (sce_paf_wcscmp(text.Substr(idx, s_httpsScheme.Length()).CStr(),
					  s_httpsScheme.CStr()) == 0) {
			shortLen = (SceUInt32)m_shortUrlHttpsLen;
			schemeLen = s_httpsScheme.Length();
		} else {
			continue;
		}

		pos = idx + schemeLen;
		while (pos < len) {
			wchar_t ch = str[pos];
			bool isUrlChar = (ch >= 0x23 && ch <= 0x3B) ||
					 (ch >= 0x3F && ch <= 0x5D) ||
					 (ch >= 0x61 && ch <= 0x7A) ||
					 ch == L'!' || ch == L'=' || ch == L'_' || ch == L'~';

			if (!isUrlChar)
				break;
			pos++;
		}
		SceUInt32 urlLen = (SceUInt32)(pos - idx);

		if (urlLen > shortLen)
			effectiveLen -= (urlLen - shortLen);
	}
	return effectiveLen;
}

void TweetPage::UpdateCharCounter(SceUInt32 charCount, bool disableTweetBtn)
{
	math::v4 overLimitColor(0.9f, 0.25f, 0.22f, 1.0f);
	ui::Widget *tweetBtn = m_contentRoot->FindChild(IDParam("", TW_WIDGET_TWEET_BTN_ID), 0);

	if (tweetBtn != NULL) {
		ui::ButtonBase *btn = (ui::ButtonBase *)tweetBtn;

		if (!disableTweetBtn && charCount != 0 && charCount <= TW_MAX_TWEET_CHARS)
			btn->Enable(false);
		else
			btn->Disable(false);
	}

	if (charCount <= TW_MAX_TWEET_CHARS) {
		intrusive_ptr<graph::Surface> surf = m_owner->GetTexture(0x997721D9u);

		m_charGaugeObj->SetTexture(surf, 0);
	} else {
		intrusive_ptr<graph::Surface> surf = m_owner->GetTexture(0xBFBFC9DAu);

		m_charGaugeObj->SetTexture(surf, 0);
	}

	float ratio = (float)charCount / 140.0f;

	if (ratio > 1.0f)
		ratio = 1.0f;
	float barWidth = ratio * 418.0f - 4.0f;

	if (barWidth < 0.0f)
		barWidth = 0.0f;
	math::v4 gaugeSize(barWidth, 10.0f, 0.0f, 0.0f);

	m_headerBox->SetObjAnim(2, 0x20200, gaugeSize,
				new Timer(160.0f, 0, false, -1, NULL), 2);
	math::v4 gaugePos(barWidth * 0.5f + 102.0f, 1.0f, 0.0f, 0.0f);

	m_headerBox->SetObjAnim(2, 0x20100, gaugePos,
				new Timer(160.0f, 0, false, -1, NULL), 2);

	graph::DrawObj *counterDraw = m_headerBox->GetDrawObj(4);

	if (counterDraw != NULL) {
		graph::TextObj *counterText = (graph::TextObj *)counterDraw;
		SceInt32 remaining = (SceInt32)(TW_MAX_TWEET_CHARS - charCount);

		if (remaining >= 0) {
			math::v4 normalColor((float)m_textColor.r / 255.0f,
					     (float)m_textColor.g / 255.0f,
					     (float)m_textColor.b / 255.0f,
					     (float)m_textColor.a / 255.0f);

			m_headerBox->SetObjAnim(4, 0x20300, normalColor,
						new Timer(160.0f, 0, false, -1, NULL), 2);
		} else {
			m_headerBox->SetObjAnim(4, 0x20300, overLimitColor,
						new Timer(160.0f, 0, false, -1, NULL), 2);
		}

		char buf[32];

		sce_paf_snprintf(buf, sizeof(buf), "%d", remaining);
		LxString countUtf8(buf);
		wstring countWide;

		LxUtf8ToPafWString(countWide, countUtf8);
		counterText->SetString(countWide);
	}
	m_lastCharCount = charCount;
}

void TweetPage::RefreshTextState()
{
	if (m_contentRoot == NULL || m_textBox == NULL)
		return;
	wstring text;

	m_textBox->GetString(text);
	LxWString lxText(text.c_str(), text.length());
	LxString utf8;

	LxWStringToUtf8(utf8, lxText);
	SceUInt32 charCount = ComputeTweetLength(lxText);

	if (!m_mediaPath.empty())
		charCount += (SceUInt32)m_charsPerMedia;

	bool allSpaces = true;

	for (SceSize i = 0; i < text.length(); ++i) {
		if (text.c_str()[i] != L' ') {
			allSpaces = false;
			break;
		}
	}

	bool disableBtn = false;

	if (m_requireText != 0)
		disableBtn = allSpaces;
	else if (m_mediaPath.empty())
		disableBtn = allSpaces;
	if (m_requirePhoto != 0 && m_mediaPath.empty())
		disableBtn = true;

	UpdateCharCounter(charCount, disableBtn);
}

void TweetPage::OnPageInit(ui::Widget *pageWidget)
{
	math::v4 textCol((float)m_textColor.r / 255.0f,
			 (float)m_textColor.g / 255.0f,
			 (float)m_textColor.b / 255.0f,
			 (float)m_textColor.a / 255.0f);

	m_pageWidget = pageWidget;

	ui::Widget *guideText = pageWidget->FindChild(IDParam("", TW_WIDGET_GUIDE_TEXT_ID), 0);

	if (guideText != NULL && (sceKernelGetModelForCDialog() & 0x20000) != 0) {
		IDParam tvGuideId(string("msg_twi_tweet_guide_tv"));
		const wchar_t *tvGuideStr = m_owner->GetString(tvGuideId);
		wstring ws;

		ws.assign(tvGuideStr, (tvGuideStr != NULL) ? sce_paf_wcslen(tvGuideStr) : 0);
		guideText->SetString(ws);
	}

	{
		LxWString initW(m_initialText.c_str(), m_initialText.length());
		LxString initUtf8;

		LxWStringToUtf8(initUtf8, initW);
	}

	m_mediaPath.assign(NULL, 0);
	if (!m_initialMediaPath.empty())
		m_mediaPath.assign(m_initialMediaPath.c_str(),
				   sce_paf_strlen(m_initialMediaPath.c_str()));

	ui::Widget *bgPlane = pageWidget->FindChild(IDParam("", TW_WIDGET_BG_PLANE_ID), 0);

	if (bgPlane != NULL) {
		math::v4 bgCol((float)m_bgColor.r / 255.0f,
			       (float)m_bgColor.g / 255.0f,
			       (float)m_bgColor.b / 255.0f,
			       (float)m_bgColor.a / 255.0f);

		bgPlane->SetColor(bgCol, NULL, 0x10001, 0, 0.0f, NULL, NULL);
	}

	m_contentRoot = pageWidget->FindChild(IDParam("", TW_WIDGET_CONTENT_ROOT_ID), 0);
	if (m_contentRoot != NULL) {
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);

		m_contentRoot->SetColor(zero, NULL, 0x10001, 0, 0.0f, NULL, NULL);
	}

	m_headerBox = m_contentRoot->FindChild(IDParam("", TW_WIDGET_HEADER_BOX_ID), 0);

	ui::Widget *previewImg = m_contentRoot->FindChild(IDParam("", TW_WIDGET_PREVIEW_IMG_ID), 2);

	if (previewImg != NULL) {
		math::v4 clearWhite(1.0f, 1.0f, 1.0f, 0.0f);
		math::v4 zeroSize(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 initPos(-328.0f, -57.0f, 0.0f, 0.0f);

		previewImg->SetColor(clearWhite, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		previewImg->SetSize(zeroSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		previewImg->SetPos(initPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		m_previewImage = previewImg;
	}

	ui::Widget *removeBtn = m_contentRoot->FindChild(IDParam("", TW_WIDGET_REMOVE_BTN_ID), 2);

	if (removeBtn != NULL) {
		math::v4 clearWhite(1.0f, 1.0f, 1.0f, 0.0f);
		math::v4 zeroSize(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 initPos(-336.0f, -41.0f, 0.0f, 0.0f);

		removeBtn->SetColor(clearWhite, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		removeBtn->SetSize(zeroSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		removeBtn->SetPos(initPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		removeBtn->AddEventListener(
			TW_EV_BUTTON_DECIDE,
			new TwMemberEventListener<TweetPage>(this, &TweetPage::OnRemoveMediaClick),
			true);
		removeBtn->EnableFocusEvent(false);
		if (m_hideRemoveButton != 0)
			removeBtn->Hide(0xff, NULL, NULL, 0.0f);
		m_removeBtn = removeBtn;
	}

	if (!m_mediaPath.empty())
		new TwJobItem((void *)(intptr_t)TWEET_JOB_IMAGE, this, this, "TweetPageJob_Image");

	ui::Widget *photoWidget = m_contentRoot->FindChild(IDParam("", TW_WIDGET_PHOTO_BTN_ID), 0);

	if (photoWidget != NULL) {
		if (m_disablePhotoImport != 0) {
			math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);

			photoWidget->SetColor(zero, NULL, 0x10001, 0, 0.0f, NULL, NULL);
			photoWidget->SetSize(zero, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			((ui::ButtonBase *)photoWidget)->Disable(false);
			photoWidget->EnableFocusEvent(false);
			m_photoBtn = NULL;
		} else {
			photoWidget->AddEventListener(
				TW_EV_BUTTON_DECIDE,
				new TwMemberEventListener<TweetPage>(
					this, &TweetPage::OnPhotoBtnFocus),
				false);
			m_photoBtn = (ui::ButtonBase *)photoWidget;
			if (m_colorFlag != 0) {
				graph::DrawObj *drawObj = photoWidget->GetDrawObj(0);

				drawObj->SetColor(textCol);
			}
			if (m_photoBtn != NULL) {
				if (!m_mediaPath.empty())
					m_photoBtn->Disable(false);
				else
					m_photoBtn->Enable(false);
			}
		}
	}

	graph::PlaneObj *faceBg = new graph::PlaneObj(graph::PlaneObjStyle());

	if (faceBg != NULL) {
		faceBg->SetSize(math::v3(80.0f, 80.0f, 0.0f));
		faceBg->SetPos(math::v3(40.0f, 0.0f, 0.0f));
		intrusive_ptr<graph::Surface> bgTex = m_owner->GetTexture(TW_TEX_FACEICON_BG_ID);

		faceBg->SetTexture(bgTex, 0);
		common::SharedPtr<graph::DrawObj> drawObj(faceBg);

		m_headerBox->SwapDrawObj(drawObj, 1);
	}

	new TwJobItem((void *)(intptr_t)TWEET_JOB_FACEICON, this, this, "TweetPageJob_Faceicon");

	m_charGaugeObj = new graph::PlaneObj(graph::PlaneObjStyle());
	if (m_charGaugeObj != NULL) {
		m_charGaugeObj->SetSize(math::v3(0.0f, 0.0f, 0.0f));
		m_charGaugeObj->SetPos(math::v3(100.0f, 1.0f, 0.0f));
		intrusive_ptr<graph::Surface> barTex = m_owner->GetTexture(TW_TEX_BAR_NORMAL_ID);

		m_charGaugeObj->SetTexture(barTex, 0);
		common::SharedPtr<graph::DrawObj> drawObj(m_charGaugeObj);

		m_headerBox->SwapDrawObj(drawObj, 2);
	}

	graph::PlaneObj *barFrame = new graph::PlaneObj(graph::PlaneObjStyle());

	if (barFrame != NULL) {
		barFrame->SetSize(math::v3(418.0f, 14.0f, 0.0f));
		barFrame->SetPos(math::v3(309.0f, 1.0f, 0.0f));
		intrusive_ptr<graph::Surface> frameTex = m_owner->GetTexture(TW_TEX_BAR_FRAME_ID);

		barFrame->SetTexture(frameTex, 0);
		common::SharedPtr<graph::DrawObj> drawObj(barFrame);

		m_headerBox->SwapDrawObj(drawObj, 3);
	}

	graph::TextObj *countObj = CreateTweetBodyTextObj();

	if (countObj != NULL) {
		countObj->SetPos(math::v3(488.0f, -26.0f, 0.0f));
		countObj->SetSize(math::v3(60.0f, 0.0f, 0.0f));
		countObj->SetStyleAttribute((graph::TextStyleAttribute)1, 0, 0, 20.0f);
		countObj->SetStyleAttribute((graph::TextStyleAttribute)7, 0, 0, true);
		math::v4 shadowCol(0.0f, 0.0f, 0.0f, 0.14f);

		countObj->SetStyleAttribute((graph::TextStyleAttribute)3, 0, 0, shadowCol);
		countObj->SetStyleAttribute((graph::TextStyleAttribute)12, 0, 0, true);
		common::SharedPtr<graph::DrawObj> drawObj(countObj);

		m_headerBox->SwapDrawObj(drawObj, 4);
	}

	m_scrollBox = m_contentRoot->FindChild(IDParam("", TW_WIDGET_SCROLL_BOX_ID), 0);
	if (m_scrollBox != NULL) {
		graph::PlaneObj *scrollBg = new graph::PlaneObj(graph::PlaneObjStyle());

		if (scrollBg != NULL) {
			intrusive_ptr<graph::Surface> scrollTex =
				m_owner->GetTexture(TW_TEX_SCROLL_FRAME_ID);

			scrollBg->SetTexture(scrollTex, 0);
			scrollBg->SetSize(math::v3(706.0f, 89.0f, 0.0f));
			scrollBg->SetDivCenterPos(-300.0f);
			common::SharedPtr<graph::DrawObj> drawObj(scrollBg);

			m_scrollBox->SwapDrawObj(drawObj, 1);
		}
	}

	m_textBox = (ui::TextBox *)m_contentRoot->FindChild(IDParam("", TW_WIDGET_TEXTBOX_ID), 0);
	if (m_textBox != NULL) {
		m_textBox->DisableEvent(0xFFF0);
		if (m_requireText != 0)
			m_textBox->SetEditMode(false);
		m_textBox->AddEventListener(
			0x10000007,
			new TwMemberEventListener<TweetPage>(this, &TweetPage::OnTextBoxImeOpen),
			true);
		m_textBox->AddEventListener(
			0x10000008,
			new TwMemberEventListener<TweetPage>(this, &TweetPage::OnTextBoxImeClose),
			true);
		m_textBox->AddEventListener(
			0x1000000C,
			new TwMemberEventListener<TweetPage>(this, &TweetPage::RefreshTextState),
			true);
		m_textBox->AddEventListener(
			0x1000000B,
			new TwMemberEventListener<TweetPage>(this, &TweetPage::EndTextBoxEdit),
			true);
		m_textBox->AddEventListener(
			0x20100004,
			new TwMemberEventListener<TweetPage>(this, &TweetPage::OnTextBoxLineChange),
			true);
		m_textBox->SetSize(s_defaultTextClip, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		wstring initText;

		initText.assign(m_initialText.c_str(),
				(m_initialText.c_str() != NULL)
					? sce_paf_wcslen(m_initialText.c_str())
					: 0);
		m_textBox->SetString(initText);
	}

	m_scrollOverlay =
		m_contentRoot->FindChild(IDParam("", TW_WIDGET_SCROLL_OVERLAY_ID), 0);
	if (m_scrollOverlay != NULL) {
		if (m_requireText != 0)
			((ui::ButtonBase *)m_scrollOverlay)->Disable(false);
		math::v4 overlaySz(706.0f, 89.0f, 0.0f, 0.0f);

		m_scrollOverlay->SetSize(overlaySz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		m_scrollOverlay->SetHitBox(0, s_defaultTextClip, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		m_scrollOverlay->AddEventListener(
			TW_EV_BUTTON_DECIDE,
			new TwMemberEventListener<TweetPage>(this, &TweetPage::OnTextBoxFocusIn),
			false);
	}

	ui::Widget *tweetBtn = pageWidget->FindChild(IDParam("", TW_WIDGET_TWEET_BTN_ID), 0);

	if (tweetBtn != NULL) {
		tweetBtn->AddEventListener(
			TW_EV_BUTTON_DECIDE,
			new TwMemberEventListener<TweetPage>(this, &TweetPage::OnTweetClick),
			false);
		if (m_colorFlag != 0) {
			graph::DrawObj *drawObj = tweetBtn->GetDrawObj(0);

			drawObj->SetColor(textCol);
		}
	}

	ui::Widget *cancelBtn = pageWidget->FindChild(IDParam("", TW_WIDGET_CANCEL_BTN_ID), 0);

	if (cancelBtn != NULL) {
		cancelBtn->EnableEvent(0xFFF0);
		cancelBtn->AddEventCallback(TW_EV_BUTTON_DECIDE, OnCancelClick, this);
		m_cancelBtn = cancelBtn;
		if (m_colorFlag != 0) {
			graph::DrawObj *drawObj = cancelBtn->GetDrawObj(0);

			drawObj->SetColor(textCol);
		}
	}

	TwInfobar infobar;

	infobar.Show();
	UpdateScrollPosition();
	RefreshTextState();
	UpdateLayout();
}

void TweetPage::LaunchPhotoImport()
{
	ScePhotoImportDialogParam param;
	PhotoImportDialogInitArg initArg;

	sceClibMemset(&param, 0, sizeof(param));
	param.sdkVersion = 0xFFFFFFFFU;
	param.commonParam.magic =
		SCE_COMMON_DIALOG_MAGIC_NUMBER + (SceUInt32)(uintptr_t)&param.commonParam;
	sceClibMemset(&initArg, 0, sizeof(initArg));
	param.mode = SCE_PHOTOIMPORT_DIALOG_MODE_DEFAULT;
	param.visibleCategory = (m_photoFilter != 0) ? SCE_PHOTOIMPORT_DIALOG_CATEGORY_ALBUM_SCREENSHOT
						     : SCE_PHOTOIMPORT_DIALOG_CATEGORY_DEFAULT;
	param.itemCount = SCE_PHOTOIMPORT_DIALOG_MAX_ITEM_NUM;
	param.itemData = &m_importedPhoto;
	initArg.priority = 60;
	SceCommonDialog_FCDA2F0D(&param, &initArg);
}

__attribute__((noinline)) void TweetPage::HideAttachedPreview()
{
	if (m_previewImage != NULL) {
		math::v4 fadeColor(1.0f, 1.0f, 1.0f, 0.0f);

		m_previewImage->SetColor(fadeColor, new Timer(160.0f, 0, false, -1, NULL),
					 0x10001, 0, 0.0f, NULL, NULL);
		math::v4 zeroSize(0.0f, 0.0f, 0.0f, 0.0f);

		m_previewImage->SetSize(zeroSize, new Timer(160.0f, 21, false, -1, NULL),
					0x10004, 0, 0.0f, NULL, NULL);
	}
	if (m_removeBtn != NULL) {
		math::v4 fadeColor(1.0f, 1.0f, 1.0f, 0.0f);

		m_removeBtn->SetColor(fadeColor, new Timer(160.0f, 0, false, -1, NULL),
				      0x10001, 0, 0.0f, NULL, NULL);
		math::v4 zeroSize(0.0f, 0.0f, 0.0f, 0.0f);

		m_removeBtn->SetSize(zeroSize, new Timer(160.0f, 21, false, -1, NULL),
				     0x10004, 0, 0.0f, NULL, NULL);
	}
}

void TweetPage::OnPhotoImportFinished(const ScePhotoImportDialogResult &result)
{
	if (result.result == 0) {
		char path[SCE_PHOTOIMPORT_DIALOG_MAX_FS_PATH];

		sce_paf_strncpy(path, (const char *)m_importedPhoto.fileData.fileName,
				sizeof(path));
		m_mediaPath = path;
		new TwJobItem((void *)(intptr_t)TWEET_JOB_IMAGE, this, this,
			      "TweetPageJob_Image");
	}
	m_previewState = 0;
	if (m_mediaPath.empty()) {
		HideAttachedPreview();
		UpdateLayout();
	}
	RefreshTextState();
	if (m_photoBtn != NULL) {
		if (!m_mediaPath.empty())
			m_photoBtn->Disable(false);
		else
			m_photoBtn->Enable(false);
	}
}

__attribute__((noinline)) void TweetPage::OnInitDialog()
{
}

__attribute__((noinline)) void TweetPage::OnFaceIconJobDone(SceInt32 result)
{
	(void)result;
}

__attribute__((noinline)) void TweetPage::OnPhotoImportEnd()
{
}

TwJobItem *TweetPage::StartAppinfoGetJob()
{
	return new TwJobItem((void *)(intptr_t)TWEET_JOB_APPINFO_GET, this, this,
			     "TweetPageJob_AppinfoGet");
}

TwJobItem *TweetPage::StartAppinfoUpdateJob()
{
	return new TwJobItem((void *)(intptr_t)TWEET_JOB_APPINFO_UPDATE, this, this,
			     "TweetPageJob_AppinfoUpdate");
}

TwJobItem *TweetPage::StartTokenJob()
{
	return new TwJobItem((void *)(intptr_t)TWEET_JOB_TOKEN, this, this,
			     "TweetPageJob_Token");
}

TwJobItem *TweetPage::StartMediaConfigJob()
{
	return new TwJobItem((void *)(intptr_t)TWEET_JOB_MEDIA_CONFIG, this, this,
			     "TweetPageJob_Media");
}

TwJobItem *TweetPage::StartTweetJob()
{
	return new TwJobItem((void *)(intptr_t)TWEET_JOB_TWEET, this, this,
			     "TweetPageJob_Tweet");
}

SceInt32 TweetPage::LoadAttachedImage(TwJobItem *job)
{
	SceInt32 ret = 0;
	intrusive_ptr<graph::Surface> surf;

	if (m_previewImage != NULL) {
		thread::RMutex::main_thread_mutex.Lock();
		graph::DrawObj *drawObj = m_previewImage->GetDrawObj(0);

		thread::RMutex::main_thread_mutex.Unlock();
		if (drawObj != NULL) {
			graph::Surface::LoadOption opt;

			opt.scale.w = 194;
			opt.scale.h = 194;
			opt.keep_aspect = true;
			opt.resize_type = image::ImageResizeType_NearestNeighbor;
			opt.image_order = (ImageOrder)-1;
			ret = TwLoadImageSurface(surf, m_mediaPath.c_str(), opt, job);
			if (ret >= 0 && surf.get() != NULL) {
				thread::RMutex::main_thread_mutex.Lock();
				m_previewWidth = (float)surf->GetWidth();
				m_previewHeight = (float)surf->GetHeight();
				m_previewImage->SetTexture(surf, 0, 0);
				math::v4 imgSize(m_previewWidth, m_previewHeight, 0.0f, 0.0f);

				m_previewImage->SetSize(imgSize,
							new Timer(0.25f, 21, 0, -1, NULL),
							0x10004, 0, 0.0f, NULL, NULL);
				math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);

				m_previewImage->SetColor(white, new Timer(0.0f, 0, 0, -1, NULL),
							 0x10001, 0, 0.0f, NULL, NULL);
				thread::RMutex::main_thread_mutex.Unlock();
			}
		}
	}

	if (m_removeBtn != NULL && ret >= 0 && surf.get() != NULL) {
		if (m_hideRemoveButton == 0 ||
		    sce_paf_strcmp(m_mediaPath.c_str(), m_initialMediaPath.c_str()) != 0) {
			thread::RMutex::main_thread_mutex.Lock();
			math::v4 btnSize(46.0f, 46.0f, 0.0f, 0.0f);

			m_removeBtn->SetSize(btnSize, new Timer(0.25f, 21, 0, -1, NULL), 0x10004,
					     0, 0.0f, NULL, NULL);
			math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);

			m_removeBtn->SetColor(white, new Timer(0.0f, 0, 0, -1, NULL), 0x10001, 0,
					      0.0f, NULL, NULL);
			m_removeBtn->Show(0xff, NULL, NULL, 0.0f);
			thread::RMutex::main_thread_mutex.Unlock();
		} else {
			thread::RMutex::main_thread_mutex.Lock();
			m_removeBtn->Hide(0xff, NULL, NULL, 0.0f);
			thread::RMutex::main_thread_mutex.Unlock();
		}
	}
	return ret;
}

SceInt32 TweetPage::OnFaceIconLoaded(TwJobItem *job,
				     intrusive_ptr<graph::Surface> &surface,
				     const char *screenName)
{
	(void)job;
	if (m_headerBox != NULL) {
		graph::PlaneObj *plane = new graph::PlaneObj(graph::PlaneObjStyle());

		if (plane != NULL) {
			plane->SetSize(math::v3(78.0f, 78.0f, 0.0f));
			plane->SetPos(math::v3(40.0f, 0.0f, 0.0f));
			if (m_owner != NULL) {
				intrusive_ptr<graph::Surface> defTex =
					m_owner->GetTexture(TW_TEX_FACEICON_DEFAULT_ID);

				plane->SetTexture(defTex, 0);
				intrusive_ptr<graph::Surface> frameTex =
					m_owner->GetTexture(TW_TEX_FACEICON_FRAME_ID);

				plane->SetTexture(frameTex, 1);
			}
			plane->SetAlign(graph::PlaneObj::ALIGN_NONE, graph::PlaneObj::ALIGN_NONE);
			if (surface.get() != NULL)
				plane->SetTexture(surface, 0);

			common::SharedPtr<graph::DrawObj> drawObj(plane);

			m_headerBox->SwapDrawObj(drawObj, 0);
		}
	}

	if (screenName != NULL && m_headerBox != NULL) {
		graph::TextObj *nameObj = CreateScreenNameTextObj();

		if (nameObj != NULL) {
			nameObj->SetPos(math::v3(309.0f, 26.0f, 0.0f));
			nameObj->SetSize(math::v3(418.0f, 0.0f, 0.0f));
			nameObj->SetStyleAttribute((graph::TextStyleAttribute)1, 0, 0, 1.0f);
			nameObj->SetStyleAttribute((graph::TextStyleAttribute)7, 0, 0, true);
			math::v4 shadowCol(0.0f, 0.0f, 0.0f, 0.14f);

			nameObj->SetStyleAttribute((graph::TextStyleAttribute)3, 0, 0, shadowCol);
			nameObj->SetStyleAttribute((graph::TextStyleAttribute)12, 0, 0, true);

			common::SharedPtr<graph::DrawObj> drawObj(nameObj);

			m_headerBox->SwapDrawObj(drawObj, 5);

			LxString nameUtf8(screenName);
			wstring nameWide;

			LxUtf8ToPafWString(nameWide, nameUtf8);
			nameObj->SetString(nameWide);
			math::v4 textCol((float)m_textColor.r / 255.0f,
					 (float)m_textColor.g / 255.0f,
					 (float)m_textColor.b / 255.0f,
					 (float)m_textColor.a / 255.0f);

			nameObj->SetColor(textCol);
		}
	}
	return 0;
}

SceInt32 TweetPage::OnConfigLoaded(TwJobItem *job, SceInt32 charsPerMedia,
				   SceInt32 shortUrlLen, SceInt32 shortUrlHttpsLen)
{
	(void)job;
	m_charsPerMedia = charsPerMedia;
	m_shortUrlLen = shortUrlLen;
	m_shortUrlHttpsLen = shortUrlHttpsLen;
	return 0;
}

void TweetPage::OnImageJobDone(SceInt32 result)
{
	(void)result;
	if (m_photoBtn != NULL) {
		if (!m_mediaPath.empty())
			m_photoBtn->Disable(false);
		else
			m_photoBtn->Enable(false);
	}
	RefreshTextState();
}

void TweetPage::OnTweetJobDone(SceInt32 result)
{
	if (result == 0 && m_owner != NULL) {
		TwInfobar infobar;

		infobar.Hide();
		m_owner->ClosePage(TW_PAGE_TWEET_ID);
		m_owner->FinishDialog(0);
	}
}

void TweetPage::OnTextBoxFocusIn()
{
	if (m_textBox != NULL)
		m_textBox->BeginEdit();
}

void TweetPage::OnTextBoxImeOpen()
{
	if (m_contentRoot == NULL)
		return;
	UpdateScrollPosition();
	m_scrollOverlay->SetHitBox(3, math::v4(0.0f, 0.0f, 0.0f, 0.0f),
				   math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	m_scrollOverlay->Hide(0xff, NULL, NULL, 0.0f);
}

void TweetPage::OnTextBoxImeClose()
{
	UpdateScrollPosition();
	m_scrollOverlay->Show(0xff, NULL, NULL, 0.0f);
	m_scrollOverlay->SetHitBox(3, s_defaultTextClip, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
}

void TweetPage::EndTextBoxEdit()
{
	if (m_textBox != NULL)
		m_textBox->EndEdit();
}

void TweetPage::OnTextBoxLineChange()
{
	if (m_contentRoot == NULL || m_textBox == NULL)
		return;
	graph::DrawObj *drawObj = m_textBox->GetDrawObj(0);

	if (drawObj != NULL) {
		graph::TextObj *textObj = (graph::TextObj *)drawObj;
		uint32_t lineCount = 0;

		textObj->GetLineCount(lineCount);
		if (m_textLineCount != lineCount) {
			ui::AdjustParam adjust = (m_textBox->m_adjust_param != NULL)
							 ? *m_textBox->m_adjust_param
							 : ui::AdjustParam();

			if (adjust.m_bottom_margin != 10.0f) {
				adjust.m_bottom_margin = 10.0f;
				ScePafWidget_B1C23134(m_textBox, adjust);
			}
			m_textLineCount = lineCount;
			m_textBoxHeight = (float)lineCount * 24.0f - 4.0f;
			UpdateLayout();
		}
	}
}

void TweetPage::OnPhotoBtnFocus()
{
	EndTextBoxEdit();
	m_owner->OnPhotoImportStart();
}

void TweetPage::OnCancelClick(int event, ui::Handler *handler, ui::Event *ev, void *userData)
{
	(void)event;
	(void)handler;
	(void)ev;
	TweetPage *self = (TweetPage *)userData;

	if (self != NULL && self->m_owner != NULL) {
		TwInfobar infobar;

		infobar.Hide();
		self->m_owner->ClosePage(TW_PAGE_TWEET_ID);
		self->m_owner->FinishDialog(1);
	}
}

void TweetPage::OnTweetClick()
{
	if (m_lastCharCount == 0 || m_lastCharCount > TW_MAX_TWEET_CHARS)
		return;
	if (m_textBox != NULL) {
		wstring text;

		m_textBox->GetString(text);
		LxWString lxText(text.c_str(), text.length());

		LxWStringToUtf8(m_tweetUtf8, lxText);
	}
	if (m_owner != NULL)
		m_owner->MarkTweetPending();
	StartAppinfoGetJob();
}

void TweetPage::OnRemoveMediaClick()
{
	m_mediaPath.clear();
	HideAttachedPreview();
	RefreshTextState();
	UpdateLayout();
	if (m_photoBtn != NULL)
		m_photoBtn->Enable(false);
}
