/*
 * content_manager_dialogs.cpp: CommonGuiDialog wrappers for error, notice, waiting,
 * list, and PS Plus dialogs in SceContentManager
 * (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL 0x810032b8..0x810039d8, 0x81003ee2..0x8100405a).
 */
#include "content_manager_dialogs.h"
#include "content_manager_ui.h"

#include <plugin.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <graphics/text/text_layout.h>
#include <graphics/text/text_style.h>
#include <widget/w_text.h>
#include <std/string.h>

SceInt32 g_cmActiveDialogId = -1;
SceInt32 g_cmPsPlusDialogId = -1;
static void (*s_psPlusClosedCB)(int) = NULL;

static const paf::ui::Dialog::PartsList s_backupDetailParts[] = {
	{ 12, paf::IDParam(0x5049F5E4u) },
	{ 13, paf::IDParam(0xBD559A97u) },
	{ 23, paf::IDParam(0x153EB3E9u) },
	{ 24, paf::IDParam(0xD9E39A8Eu) },
	{ 0, paf::IDParam() },
};

static const CommonGuiDialogPage s_backupDetailPage = {
	{ 0x3A918C2Cu, 0x438C7285u, 0x93870A66u }
};

static const CommonGuiDialogButton s_backupDetailButtons[] = {
	{ 12, 0xA060AED9u, 5, 0xC17D7980u },
	{ 13, 0x18A9DA04u, 4, 0x20413274u },
	{ 0, 0, 0, 0 },
};

static const CommonGuiDialogLayout s_backupDetailLayout = {
	&s_backupDetailPage, s_backupDetailParts, s_backupDetailButtons
};

/* vtable 0x810c8f08 */
class CmDefaultDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~CmDefaultDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (g_cmActiveDialogId == value)
			g_cmActiveDialogId = -1;
		SceCommonGuiDialog_BC311DC0(value);
		(void)button;
	}
};

/* vtable 0x810c8f1c */
class CmPsPlusDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~CmPsPlusDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (g_cmPsPlusDialogId == value)
			g_cmPsPlusDialogId = -1;
		SceCommonGuiDialog_BC311DC0(value);
		if (s_psPlusClosedCB != NULL)
			s_psPlusClosedCB(button);
	}
};

void cmCloseDialog(SceInt32 dialogId)
{
	if (dialogId != -1)
		SceCommonGuiDialog_BC311DC0(dialogId);
}

/* 0x8100400a */
static void cmOnWaitDialogButton(SceInt32 dialogId, SceInt32 button, void *userData)
{
	if (g_cmActiveDialogId == dialogId)
		g_cmActiveDialogId = -1;
	if (g_cmPsPlusDialogId == dialogId)
		g_cmPsPlusDialogId = -1;
	SceCommonGuiDialog_2CA16BBF(dialogId, button);
	SceCommonGuiDialog_BC311DC0(dialogId);
	void (*cb)(int) = reinterpret_cast<void (*)(int)>(userData);
	if (cb != NULL)
		cb(button);
}

/* 0x8100307c */
void cmCloseActiveDialog(void)
{
	if (g_cmActiveDialogId != -1) {
		SceCommonGuiDialog_BC311DC0(g_cmActiveDialogId);
		g_cmActiveDialogId = -1;
	}
}

/* 0x810030a2 */
int cmShowMessageDialogParam(const paf::wstring &message, const void *buttonTable,
			     const char *name)
{
	(void)name;
	cmCloseActiveDialog();
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_cmPlugin;
	param.handler = new CmDefaultDialogHandler();
	param.layout = *static_cast<const CommonGuiDialogLayout *>(buttonTable);
	param.text = message;
	cmCloseActiveDialog();
	g_cmActiveDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	return SceCommonGuiDialog_D2381B88(g_cmActiveDialogId);
}

#if FW_TYPE_TOOL
/* 0x81003202 */
void cmShowTestKitDialog(void)
{
	const wchar_t *msg = g_cmPlugin->m_locale == 0
		? L"TestKit/DevKitでは使用できません"
		: L"Cannot execute on TestKit/DevKit.";
	paf::wstring text;
	text.assign(msg, sce_paf_wcslen(msg));
	cmShowMessageDialogParam(text, &SceCommonGuiDialog_AF75CA6D, NULL);
}
#endif

/* 0x81003288 */
int cmShowMessageDialog(const paf::wstring &message)
{
	return cmShowMessageDialogParam(message, &SceCommonGuiDialog_AF75CA6D, "OK");
}

/* 0x810032b8 */
int cmMapErrorToMessage(SceInt32 error, int hostType, CommonGuiMessageDialogParam *param)
{
	param->buttonCount = 0;
	param->defaultButton = 0;
	switch (error) {
	case CM_ERROR_CONNECT_INTERNET:
		param->messageId = (hostType == 1) ? 0xCDDE78FDu : 0x20D39C19u;
		return 0;
	case CM_ERROR_CONNECT_SERVER:
		param->messageId = 0x59D5975Fu;
		return 0;
	case CM_ERROR_SERVER_TIMEOUT:
		param->messageId = 0xADAF0EBAu;
		return 0;
	case CM_ERROR_SERVER_MAINTENANCE:
		param->messageId = 0xCFA85A67u;
		return 0;
	case CM_ERROR_UPDATE_HOST_REQUIRED:
		if (hostType == 1)
			param->messageId = 0x54B013F8u;
		else if (hostType == 2)
			param->messageId = 0x546D7C0Eu;
		else if (hostType == 3)
			param->messageId = 0x590737FFu;
		return 0;
	case CM_ERROR_PC_DISCONNECTED:
		param->messageId = 0x4CC21C81u;
		return 0;
	case CM_ERROR_PS3_DISCONNECTED:
		param->messageId = 0xE6446368u;
		return 0;
	case CM_ERROR_HOST_REJECTED:
		return 0;
	case CM_ERROR_HOST_DB_ERROR:
		if (hostType == 2)
			param->messageId = 0xEF8264A0u;
		else if (hostType == 3)
			param->messageId = 0x8ACFBFAAu;
		return 0;
	case CM_ERROR_UPDATE_CMA_REQUIRED:
		param->messageId = 0x546D7C0Eu;
		return 0;
	case CM_ERROR_UPDATE_PS3_REQUIRED:
		param->messageId = 0x54B013F8u;
		return 0;
	case CM_ERROR_HOST_CONNECT_FAILED:
		param->messageId = (hostType == 3) ? 0xA10A32B5u : 0xB28EEB5Du;
		return 0;
	case CM_ERROR_PC_CONNECT_FAILED:
		param->messageId = 0xB28EEB5Du;
		return 0;
	case CM_ERROR_COPY_READ_ONLY:
	case CM_ERROR_COPY_READ_ONLY_ALT:
		param->messageId = 0xBEE5E469u;
		return 0;
	case CM_ERROR_HOST_STORAGE_ERROR:
		param->messageId = 0x4C221479u;
		return 0;
	case CM_ERROR_UPDATE_NASNE_REQUIRED:
		param->messageId = 0x590737FFu;
		return 0;
	case CM_ERROR_NASNE_CONNECT_FAILED:
		param->messageId = 0xA10A32B5u;
		return 0;
	case CM_ERROR_NASNE_DISCONNECTED:
		param->messageId = 0xF23551C7u;
		return 0;
	default:
		param->buttonCount = 1;
		param->defaultButton = 1;
		return 1;
	}
}

/* 0x81003472 */
int cmShowErrorDialog(SceInt32 error, int hostType)
{
	CommonGuiMessageDialogParam param(error);
	cmMapErrorToMessage(error, hostType, &param);
	if (g_cmActiveDialogId != -1) {
		SceCommonGuiDialog_BC311DC0(g_cmActiveDialogId);
		g_cmActiveDialogId = -1;
	}
	param.resourcePlugin = g_cmPlugin;
	param.handler = new CmDefaultDialogHandler();
	g_cmActiveDialogId = SceCommonGuiDialog_20B141F1(&param);
	return SceCommonGuiDialog_D2381B88(g_cmActiveDialogId);
}

/* 0x810035d2 */
int cmShowErrorDialogWithMessage(SceInt32 error, int hostType, const paf::wstring &message)
{
	CommonGuiMessageDialogParam param(error);
	if (cmMapErrorToMessage(error, hostType, &param) != 0)
		param.title.format = message;
	if (g_cmActiveDialogId != -1) {
		SceCommonGuiDialog_BC311DC0(g_cmActiveDialogId);
		g_cmActiveDialogId = -1;
	}
	param.resourcePlugin = g_cmPlugin;
	param.handler = new CmDefaultDialogHandler();
	g_cmActiveDialogId = SceCommonGuiDialog_20B141F1(&param);
	return SceCommonGuiDialog_D2381B88(g_cmActiveDialogId);
}

/* 0x81003740 */
int cmShowSimpleMessageDialog(const paf::wstring &message)
{
	CommonGuiMessageDialogParam param(0);
	param.message = message;
	param.buttonCount = 0;
	param.defaultButton = 0;
	if (g_cmActiveDialogId != -1) {
		SceCommonGuiDialog_BC311DC0(g_cmActiveDialogId);
		g_cmActiveDialogId = -1;
	}
	param.resourcePlugin = g_cmPlugin;
	param.handler = new CmDefaultDialogHandler();
	g_cmActiveDialogId = SceCommonGuiDialog_20B141F1(&param);
	return SceCommonGuiDialog_D2381B88(g_cmActiveDialogId);
}

/* 0x8100389c */
int cmShowWaitDialog(void)
{
	const wchar_t *msg = g_cmPlugin->GetString(paf::IDParam(0x632B6733u));
	paf::wstring text;
	if (msg != NULL)
		text.assign(msg, sce_paf_wcslen(msg));
	if (g_cmActiveDialogId != -1) {
		SceCommonGuiDialog_BC311DC0(g_cmActiveDialogId);
		g_cmActiveDialogId = -1;
	}
	paf::wstring heading;
	int id = SceCommonGuiDialog_6CE14F66(g_cmPlugin, heading, text,
					     &SceCommonGuiDialog_2A68B4A4,
					     cmOnWaitDialogButton, NULL);
	g_cmActiveDialogId = id;
	return id;
}

/* 0x810039d8 */
int cmShowWaitDialogWithCallback(const paf::wstring &message, void (*cb)(int))
{
	if (g_cmActiveDialogId != -1) {
		SceCommonGuiDialog_BC311DC0(g_cmActiveDialogId);
		g_cmActiveDialogId = -1;
	}
	paf::wstring heading;
	int id = SceCommonGuiDialog_6CE14F66(g_cmPlugin, heading, message,
					     &SceCommonGuiDialog_2A68B4A4,
					     cmOnWaitDialogButton,
					     reinterpret_cast<void *>(cb));
	g_cmActiveDialogId = id;
	return id;
}

/* 0x810032a0 */
int cmShowYesNoDialog(const paf::wstring &message)
{
	return cmShowMessageDialogParam(message, &SceCommonGuiDialog_6CD802FC, "YesNo");
}

/* 0x81003a76 */
static void cmMeasureTextHeight(paf::ui::Widget *widget, float *outHeight,
				const paf::wstring &str)
{
	if (widget == NULL || !widget->IsInherit(paf::ui::Text::TypeName()))
		return;
	paf::ui::Text *text = static_cast<paf::ui::Text *>(widget);
	bool bold = false;
	text->GetStyleAttribute(paf::graph::TextStyleAttribute_Bold, 0, bold);
	float pointSize = 0.0f;
	text->GetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, pointSize);
	float linePitch = 0.0f;
	text->GetLayoutAttribute(paf::graph::TextLayoutAttribute_LinePitch, linePitch);
	paf::math::v4 *size = text->GetSize(0);
	float width = size->extract_x();
	paf::graph::TextLayout *layout = new paf::graph::TextLayout(NULL, NULL);
	if (layout == NULL)
		return;
	layout->SetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, 0, pointSize);
	layout->SetStyleAttribute(paf::graph::TextStyleAttribute_Bold, 0, 0, bold);
	layout->SetLayoutAttribute(paf::graph::TextLayoutAttribute_LinePitch, linePitch);
	paf::math::v2 bounds(width, 0.0f);
	layout->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, bounds);
	layout->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, false);
	layout->SetLayoutAttribute(paf::graph::TextLayoutAttribute_WordWrap, true);
	layout->SetString(str);
	layout->Update(NULL, NULL, NULL);
	paf::math::v2 measured;
	layout->GetBounds(measured);
	if (outHeight != NULL)
		*outHeight = measured.extract_y();
	delete layout;
}

/* 0x81003b9e */
int cmShowBackupDetailDialog(const paf::wstring &detail)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_cmPlugin;
	param.handler = new CmDefaultDialogHandler();
	param.layout = s_backupDetailLayout;
	if (g_cmActiveDialogId != -1) {
		SceCommonGuiDialog_BC311DC0(g_cmActiveDialogId);
		g_cmActiveDialogId = -1;
	}
	int id = SceCommonGuiDialog_CCFCD9A6(&param);
	g_cmActiveDialogId = id;
	paf::ui::Widget *detailWidget = SceCommonGuiDialog_8947FC23(id, 24);
	if (detailWidget != NULL)
		detailWidget->SetString(detail);
	float titleHeight = 0.0f;
	paf::ui::Widget *titleWidget = SceCommonGuiDialog_8947FC23(id, 23);
	if (titleWidget != NULL) {
		const wchar_t *msg = g_cmPlugin->GetString(paf::IDParam(0x44106B8Bu));
		paf::wstring titleStr;
		if (msg != NULL)
			titleStr.assign(msg, sce_paf_wcslen(msg));
		cmMeasureTextHeight(titleWidget, &titleHeight, titleStr);
	}
	float detailHeight = 0.0f;
	paf::ui::Widget *detailMeasure = SceCommonGuiDialog_8947FC23(id, 24);
	if (detailMeasure != NULL)
		cmMeasureTextHeight(detailMeasure, &detailHeight, detail);
	if (detailHeight > 0.0f && titleHeight > 0.0f &&
	    titleWidget != NULL && detailMeasure != NULL) {
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		paf::math::v4 titlePos = titleWidget->GetPos(0, NULL, zero);
		paf::math::v4 detailPos = detailMeasure->GetPos(0, NULL, zero);
		if (titlePos.extract_y() - titleHeight < detailPos.extract_y() + detailHeight) {
			float pointSize = 0.0f;
			static_cast<paf::ui::Text *>(detailMeasure)->GetStyleAttribute(
				paf::graph::TextStyleAttribute_Point, 0, pointSize);
			detailPos.set_y(detailPos.extract_y() - pointSize);
			detailMeasure->SetPos(detailPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}
	}
	return SceCommonGuiDialog_D2381B88(id);
}

/* 0x81003ee2 */
int cmShowInfoListDialog(const paf::wstring &heading, const paf::wstring &itemText)
{
	CommonGuiListDialogParam param;
	param.handler = new CmDefaultDialogHandler();
	param.heading = heading;
	SceCommonGuiDialog_D44D1EFB(&param, 0, 1, itemText);
	return SceCommonGuiDialog_BACBA7F2(&param);
}

/* 0x81003f62 */
int cmOpenPsPlusDialog(void (*onClosed)(int))
{
	s_psPlusClosedCB = onClosed;
	CommonGuiPlusDialogParam param;
	param.handler = new CmPsPlusDialogHandler();
	int id = SceCommonGuiDialog_D6B6809B(&param);
	g_cmPsPlusDialogId = id;
	return id;
}

/* 0x81003fc2 */
bool cmHasActiveDialog(SceInt32 dialogId)
{
	if (g_cmActiveDialogId < 0)
		return false;
	return (dialogId < 0 || g_cmActiveDialogId == dialogId);
}

/* 0x81003ff2 */
void cmClosePsPlusDialog(void)
{
	if (g_cmPsPlusDialogId != -1)
		SceCommonGuiDialog_BC311DC0(g_cmPsPlusDialogId);
}
