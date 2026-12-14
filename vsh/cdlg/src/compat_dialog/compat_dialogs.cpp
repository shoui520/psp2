/*
 * SceCompatDialogPlugin: standalone CommonGuiDialog popups for modes 2..8
 * (0x81026292..0x81027AEA).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/string.h>
#include <common/char_encoding.h>
#include <common/shared_ptr.h>
#include <graphics/text/text_style.h>
#include <job/job.h>
#include <math/math.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_busyindicator.h>
#include <widget/w_text.h>
#define COMMON_GUI_DIALOG_DIRECT_BASE_INIT
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "compat_dialog_plugin.h"
#include "compat_menu_root.h"
#include "compat_dialogs.h"

using namespace paf;

static const SceInt32 kCompatErrIo = (-2147418107);		/* 0x80010005 */

static const SceUInt32 kStrErrIo = 0xC1DD3600u;			/* -1042467328 */
static const SceUInt32 kStrInfoHeading = 0x667DD236u;		/* 1719521846 */
static const SceUInt32 kStrInfoAdhoc = 0xAE65C7CDu;		/* -1369061427 */
static const SceUInt32 kStrInfoInfra = 0x46394767u;		/* 1178158951 */
static const SceUInt32 kStrNoticeMsg = 0x073B4655u;		/* 121325141 */
static const SceUInt32 kStrManualPart1 = 0xCE4DEDE8u;		/* -833753624 */
static const SceUInt32 kStrManualPart2 = 0x14227099u;		/* 337801369 */
static const SceUInt32 kStrManualPart3 = 0x00631A41u;		/* 6494785 */
static const SceUInt32 kStrManualPart4 = 0x5D3813FEu;		/* 1563956222 */
static const SceUInt32 kStrManualPart5 = 0xD50604BCu;		/* -721025860 */
static const SceUInt32 kStrMode6Body = 0x006A5F82u;		/* 6971266 */
static const SceUInt32 kStrConfirmBtn12 = 0xC3426E99u;		/* -1019056487 */
static const SceUInt32 kStrConfirmBtn13 = 0xB3756864u;		/* -1284151196 */
static const SceUInt32 kStrDisconnecting = 0x250EB7A0u;		/* 621721504 */

static SceInt32 s_noticeDialogId = -1;
static SceInt32 s_confirmDialogId = -1;
static SceInt32 s_disconnectDialogId = -1;

/* 0x8105BFB4 / 0x81049B00 */
class CompatErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 eventId)
	{
		(void)eventId;
		SceCommonGuiDialog_BC311DC0(dialogId);
		SceBool aborted = SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_COMPAT);
		CompatMenuAbort(aborted);
	}
};

/* 0x8105C048 / 0x81049ED0 */
class CompatInfoDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 eventId)
	{
		(void)eventId;
		SceCommonGuiDialog_BC311DC0(dialogId);
		SceBool aborted = SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_COMPAT);
		CompatMenuAbort(aborted);
	}
};

/* 0x8105BFC8 / 0x81049B38 */
class CompatMessageDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 eventId)
	{
		(void)dialogId;
		(void)eventId;
		g_compatSettings.dialogConfirmResult = 0;
		g_compatSettings.dialogNoticeAck = 1;
		g_compatPlugin->SetLocale(static_cast<Locale>(-1));
		SceCommonGuiDialog_BC311DC0(s_noticeDialogId);
		s_noticeDialogId = -1;
		SceBool aborted = SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_COMPAT);
		CompatMenuAbort(aborted);
	}
};

/* 0x8105BFDC / 0x81049BA4 */
class CompatConfirmDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 eventId)
	{
		(void)dialogId;
		g_compatSettings.dialogConfirmResult = 0;
		if (eventId > 4) {
			if (eventId <= 5)
				g_compatSettings.dialogConfirmResult = 0;
		} else {
			g_compatSettings.dialogConfirmResult = (eventId > 3) ? 1 : 0;
		}
		g_compatPlugin->SetLocale(static_cast<Locale>(-1));
		SceCommonGuiDialog_BC311DC0(s_confirmDialogId);
		s_confirmDialogId = -1;
		SceBool aborted = SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_COMPAT);
		CompatMenuAbort(aborted);
	}
};

/* 0x8105C034 / 0x81049EA8 */
class CompatDisconnectNoopHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 eventId)
	{
		(void)dialogId;
		(void)eventId;
	}
};

/* 0x8105BFF0 / 0x81049C24 */
class CompatDisconnectOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	virtual void operator()(SceInt32 dialogId)
	{
		if (g_compatMenuRoot == NULL)
			return;

		ui::Widget *frame = SceCommonGuiDialog_8947FC23(dialogId, 4);
		if (frame != NULL) {
			math::v4 size = *frame->GetSize(0);
			size.set_x(size.extract_x() + 100.0f);
			frame->SetSize(size, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		}

		ui::Widget *textWidget = SceCommonGuiDialog_8947FC23(dialogId, 1);
		if (textWidget != NULL) {
			math::v2 bounds;
			static_cast<ui::Text *>(textWidget)->GetBounds(bounds);

			IDParam indId("disconnect_busy_indicator");
			IDParam styleId("style_busyindicator");
			ui::Widget *ind = g_compatPlugin->CreateWidget(
				textWidget, ui::BusyIndicator::TypeName(), indId, styleId);
			if (ind != NULL) {
				math::v4 indSize(32.0f, 32.0f, 0.0f, 0.0f);
				ind->SetSize(indSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
				math::v4 indPos(bounds.extract_x() * -0.5f - 24.0f, 0.0f, 0.0f, 0.0f);
				ind->SetPos(indPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
				static_cast<ui::BusyIndicator *>(ind)->Start();
			}
		}
	}
};

static inline __attribute__((always_inline)) wstring LoadPluginResWString(SceUInt32 hash)
{
	IDParam id(hash);
	const wchar_t *raw = g_compatPlugin->GetString(id);
	wstring res;
	if (raw != NULL)
		res.assign(raw, sce_paf_wcslen(raw));
	return res;
}

static inline __attribute__((always_inline)) void AppendUtf8(wstring &dst, const char *utf8)
{
	string s(utf8);
	wstring tmp;
	common::Utf8ToUtf16(s, &tmp, 0);
	dst.append(tmp.c_str(), tmp.length());
}

static inline __attribute__((always_inline)) void SetConfirmDialogButtonLabels(SceInt32 dialogId)
{
	ui::Widget *btn12 = SceCommonGuiDialog_8947FC23(dialogId, 12);
	if (btn12 != NULL) {
		wstring label = LoadPluginResWString(kStrConfirmBtn12);
		btn12->SetString(label, 0);
	}
	ui::Widget *btn13 = SceCommonGuiDialog_8947FC23(dialogId, 13);
	if (btn13 != NULL) {
		wstring label = LoadPluginResWString(kStrConfirmBtn13);
		btn13->SetString(label, 0);
	}
}

/* 0x8102799E */
static __attribute__((noinline)) void OnDisconnectTimeout(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;

	g_compatPlugin->SetLocale(static_cast<Locale>(-1));
	if (s_disconnectDialogId != -1) {
		SceCommonGuiDialog_BC311DC0(s_disconnectDialogId);
		s_disconnectDialogId = -1;
	}
	SceBool aborted = SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_COMPAT);
	CompatMenuAbort(aborted);
}

/* 0x81026292 */
void CompatShowErrorDialog(SceInt32 errorCode)
{
	CommonGuiMessageDialogParam param(errorCode);
	param.option.flags = 1;
	param.buttonType = -2;
	param.buttonCount = 2;
	param.defaultButton = 2;
	param.cancelButton = 0;
	param.messageId = 0;
	param.closeOnSelect = false;
	param.modal = true;
	param.useLayout = false;
	param.resourcePlugin = g_compatPlugin;
	sce_paf_memset(&param.layout, 0, sizeof(param.layout));

	if (errorCode == kCompatErrIo) {
		param.buttonCount = 0;
		param.defaultButton = 0;
		param.title.format = LoadPluginResWString(kStrErrIo);
	}
	param.handler = new CompatErrorDialogHandler();
	SceCommonGuiDialog_20B141F1(&param);
}

/* 0x81026446 */
void CompatShowInfoDialog(SceInt32 mode)
{
	CommonGuiListDialogParam param;
	param.resourcePlugin = g_compatPlugin;
	param.handler = new CompatInfoDialogHandler();

	SceUInt32 itemHash = (mode == 4) ? kStrInfoAdhoc : kStrInfoInfra;
	param.heading = LoadPluginResWString(kStrInfoHeading);
	wstring itemText = LoadPluginResWString(itemHash);
	SceCommonGuiDialog_D44D1EFB(&param, 0, 1, itemText);

	SceInt32 dlgId = SceCommonGuiDialog_BACBA7F2(&param);
	ui::Widget *part10 = SceCommonGuiDialog_8947FC23(dlgId, 10);
	if (part10 != NULL) {
		ui::Widget *found = part10->FindChild(IDParam("dialog_item_hbox"), 0);
		if (found != NULL && found->IsInherit(ui::Box::TypeName())) {
			ui::Widget *child = found->GetChild(1);
			ui::Text *text = NULL;
			if (child != NULL && child->IsInherit(ui::Text::TypeName()))
				text = static_cast<ui::Text *>(child);
			wstring currentText;
			if (text != NULL && text->GetString(currentText, 0) == 0) {
				math::v4 color(109.0f / 255.0f, 107.0f / 255.0f,
					117.0f / 255.0f, 0.33f);
				text->SetStyleAttribute(graph::TextStyleAttribute_Color,
					0, currentText.length(), color);
			}
		}
	}
}

/* 0x8102686C */
void CompatShowMessageDialog(void)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;
	param.text = LoadPluginResWString(kStrNoticeMsg);
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new CompatMessageDialogHandler();
	s_noticeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x810269EE */
void CompatShowManualConfirmDialog(void)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;

	param.text = LoadPluginResWString(kStrManualPart1);
	AppendUtf8(param.text, "\n");
	AppendUtf8(param.text, "\xE3\x83\xBB");
	{
		wstring part2 = LoadPluginResWString(kStrManualPart2);
		param.text.append(part2.c_str(), part2.length());
	}
	AppendUtf8(param.text, "\n");
	AppendUtf8(param.text, "\xE3\x83\xBB");
	{
		wstring part3 = LoadPluginResWString(kStrManualPart3);
		param.text.append(part3.c_str(), part3.length());
	}
	AppendUtf8(param.text, "\n");
	AppendUtf8(param.text, "\xE3\x83\xBB");
	{
		wstring part4 = LoadPluginResWString(kStrManualPart4);
		param.text.append(part4.c_str(), part4.length());
	}
	AppendUtf8(param.text, "\n");
	AppendUtf8(param.text, "\n");
	{
		wstring part5 = LoadPluginResWString(kStrManualPart5);
		param.text.append(part5.c_str(), part5.length());
	}

	string tokenUtf8("%1");
	wstring tokenWide;
	common::Utf8ToUtf16(tokenUtf8, &tokenWide, 0);
	(void)param.text.find(tokenWide.c_str(), 0, tokenWide.length());

	param.layout = SceCommonGuiDialog_6CD802FC;
	param.handler = new CompatConfirmDialogHandler();
	s_confirmDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	SetConfirmDialogButtonLabels(s_confirmDialogId);
}

/* 0x81027332 */
void CompatShowNoticeConfirmDialog(void)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;
	{
		IDParam id(kStrMode6Body);
		const wchar_t *raw = CompatGetPluginString(id);
		if (raw != NULL)
			param.text.assign(raw, sce_paf_wcslen(raw));
	}

	string tokenUtf8("%1");
	wstring tokenWide;
	common::Utf8ToUtf16(tokenUtf8, &tokenWide, 0);
	(void)param.text.find(tokenWide.c_str(), 0, tokenWide.length());

	param.layout = SceCommonGuiDialog_6CD802FC;
	param.handler = new CompatConfirmDialogHandler();
	s_confirmDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	SetConfirmDialogButtonLabels(s_confirmDialogId);
}

/* 0x810276CA */
void CompatShowDisconnectDialog(void)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;
	{
		string emptyUtf8("");
		wstring emptyWide;
		common::Utf8ToUtf16(emptyUtf8, &emptyWide, 0);
		param.text = emptyWide;
	}
	{
		wstring body = LoadPluginResWString(kStrDisconnecting);
		param.text.append(body.c_str(), body.length());
	}
	param.layout = SceCommonGuiDialog_5C8A2999;
	param.openHandler = new CompatDisconnectOpenHandler();
	param.handler = new CompatDisconnectNoopHandler();
	s_disconnectDialogId = SceCommonGuiDialog_CCFCD9A6(&param);

	common::SharedPtr<job::JobItem> item(
		new CompatWaitJob(20000.0f, OnDisconnectTimeout, NULL));
	job::JobQueue::default_queue->Enqueue(item);
}
