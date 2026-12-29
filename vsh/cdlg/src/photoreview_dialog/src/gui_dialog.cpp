/*
 * The image dialogs' SceCommonGuiDialog dialogs: a waiting dialog with the layout it was made
 * with, a small one without buttons, a confirmation and a message, each telling its listeners
 * how it closed. Names ours; see gui_dialog.h.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <plugin.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#ifdef GUI_DIALOG_IMAGE
#include <graphics/drawobj/plane_obj.h>
#include <widget/w_plane.h>
#endif
#include "event_dispatcher.h"
#include "gui_dialog.h"

using namespace paf;

/* a handler that calls its function once */
class GuiDialogHandler : public CommonGuiDialogHandler {
public:
	GuiDialogHandler(CommonGuiDialogFunction func, void *arg) : m_func(func), m_arg(arg)
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (m_func != NULL) {
			m_func(value, button, m_arg);
			m_func = NULL;
		}
	}

	CommonGuiDialogFunction m_func;
	void *m_arg;
};

/* a GuiDialogParam button as SceCommonGuiDialog takes it */
static inline SceInt32 GuiDialogButton(SceInt32 button)
{
	if (button == 0)
		return 0;
	return button == 1 ? 1 : 2;
}

/* the dialog's text: its own, else the string of its ID */
static inline const wchar_t *GuiDialogText(const GuiDialogParam &param)
{
	if (param.text.length() != 0)
		return param.text.c_str();
	return param.plugin->GetString(param.textId);
}

GuiDialog::GuiDialog(const CommonGuiDialogLayout *layout)
	: m_layout(layout), m_closeOnResult(true), m_dialogId(-1)
{
}

#ifdef GUI_DIALOG_NOINLINE_DTOR
__attribute__((noinline))
#endif
GuiDialog::~GuiDialog()
{
}

int GuiDialog::Open(const GuiDialogParam &param)
{
	int dialogId;

	if (param.plugin == NULL)
		return -1;
	if (IsOpen())
		return -1;
#ifdef GUI_DIALOG_IMAGE
	m_param.name = param.name;
#endif
	const wchar_t *text = GuiDialogText(param);

	dialogId = SceCommonGuiDialog_6CE14F66(param.plugin, wstring(), wstring(text), m_layout,
					       ResultCB, this);
	if (dialogId < 0)
		return dialogId;
	m_dialogId = dialogId;
	return 0;
}

void GuiDialog::Close()
{
	if (m_dialogId != -1)
		SceCommonGuiDialog_BC311DC0(m_dialogId);
	m_dialogId = -1;
}

bool GuiDialog::IsOpen()
{
	return m_dialogId != -1;
}

#ifdef GUI_DIALOG_PANORAMA
__attribute__((noinline)) bool GuiDialog::GetCloseOnResult() const
{
	return m_closeOnResult;
}
#endif

void GuiDialog::ResultCB(SceInt32 value, SceInt32 button, void *arg)
{
	((GuiDialog *)arg)->OnResult(value, button);
}

#ifndef GUI_DIALOG_IMAGE
GuiWaitDialog::GuiWaitDialog() : GuiDialog(&SceCommonGuiDialog_2A68B4A4)
{
}

int GuiWaitDialog::Open(const GuiDialogParam &param)
{
	int dialogId;

	if (param.plugin == NULL)
		return -1;
	if (IsOpen())
		return -1;
	const wchar_t *text = GuiDialogText(param);
	CommonGuiLayoutDialogParam layoutParam;

	layoutParam.resourcePlugin = param.plugin;
	layoutParam.layout = SceCommonGuiDialog_2A68B4A4;
	layoutParam.text = text;
	if (param.color.extract_x() >= 0.0f)
		memcpy(layoutParam.dimmerColor, &param.color, sizeof(layoutParam.dimmerColor));
	dialogId = SceCommonGuiDialog_CCFCD9A6(&layoutParam);
	if (dialogId < 0)
		return dialogId;
	m_dialogId = dialogId;
	return 0;
}

void GuiWaitDialog::OnResult(SceInt32 value, SceInt32 button)
{
}

GuiConfirmDialog::GuiConfirmDialog() : GuiDialog(&SceCommonGuiDialog_92752DE2)
{
}

void GuiConfirmDialog::OnResult(SceInt32 value, SceInt32 button)
{
	bool decided = button != GUI_DIALOG_BUTTON_CANCEL;
	int32_t event = button == GUI_DIALOG_BUTTON_CANCEL ? GUI_DIALOG_EVENT_CLOSED :
							       GUI_DIALOG_EVENT_DECIDED;

	if (IsOpen()) {
		if (m_closeOnResult)
			Close();
		GuiDialogResult result;

		result.name = m_param.name;
		result.decided = decided;
		Notify(event, &result);
	}
}
#endif

GuiMessageDialog::GuiMessageDialog() : GuiDialog(&SceCommonGuiDialog_7AEA192C)
{
}

int GuiMessageDialog::Open(const GuiDialogParam &param)
{
	int dialogId;

	if (param.plugin == NULL)
		return -1;
	if (IsOpen())
		return -1;
#ifdef GUI_DIALOG_IMAGE
	m_param.name = param.name;
#endif
	CommonGuiMessageDialogParam messageParam;

	messageParam.resourcePlugin = param.plugin;
	messageParam.type = param.type;
	messageParam.messageId = param.textId.GetIDHash();
	messageParam.defaultButton = GuiDialogButton(param.defaultButton);
	messageParam.cancelButton = GuiDialogButton(param.cancelButton);
	if (param.text.length() != 0)
		messageParam.title.format = param.text;
	messageParam.handler = new GuiDialogHandler(ResultCB, this);
	messageParam.modal = param.modal;
	messageParam.buttonCount = GuiDialogButton(param.buttonCount);
	messageParam.option.flags = param.option.flags;
	messageParam.option.reserved = param.option.reserved;
	dialogId = SceCommonGuiDialog_20B141F1(&messageParam);
	if (dialogId < 0)
		return dialogId;
	m_dialogId = dialogId;
	return 0;
}

void GuiMessageDialog::OnResult(SceInt32 value, SceInt32 button)
{
	bool decided = button != GUI_DIALOG_BUTTON_CANCEL;

	if (IsOpen()) {
		if (m_closeOnResult)
			Close();
		GuiDialogResult result;

		result.name = m_param.name;
		result.decided = decided;
		Notify(GUI_DIALOG_EVENT_CLOSED, &result);
	}
}

#ifdef GUI_DIALOG_IMAGE
/* the dialog's sound, by its ID in the common resource, and the part its image is */
#define GUI_IMAGE_DIALOG_SOUND	0xD74A54E5	/* _common_snd13 */
#define GUI_IMAGE_DIALOG_IMAGE	3

/* a handler that calls a method of an object */
template<class T>
class GuiMemberDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (T::*Method)(SceInt32 value, SceInt32 button);

	GuiMemberDialogHandler(T *object, Method method) : m_object(object), m_method(method)
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (m_object != NULL && m_method != NULL)
			(m_object->*m_method)(value, button);
	}

	T *m_object;
	Method m_method;
};

/* a dialog's part when it is of the type */
#define GUI_DIALOG_FIND_PART(dialogId, part, type)						\
	(SceCommonGuiDialog_8947FC23(dialogId, part) != NULL &&					\
	 SceCommonGuiDialog_8947FC23(dialogId, part)->IsInherit(type::TypeName()) ?		\
	 static_cast<type *>(SceCommonGuiDialog_8947FC23(dialogId, part)) : NULL)

GuiImageDialog::GuiImageDialog() : GuiDialog(&SceCommonGuiDialog_7AEA192C)
{
}

int GuiImageDialog::Open(const GuiDialogParam &param)
{
	int dialogId;

	if (param.plugin == NULL)
		return -1;
	if (IsOpen())
		return -1;
	const wchar_t *heading = param.plugin->GetString(param.headingId);
	const wchar_t *text = GuiDialogText(param);
	CommonGuiLayoutDialogParam layoutParam;

	layoutParam.resourcePlugin = param.plugin;
	layoutParam.heading = heading;
	layoutParam.text = text;
	math::v4 color = param.color;
	bool modal = param.modal;
	if (color.extract_x() >= 0.0f)
		*(math::v4 *)layoutParam.dimmerColor = color;
	if (modal) {
		layoutParam.handler = new GuiMemberDialogHandler<GuiDialog>(this,
									    &GuiDialog::OnResult);
		layoutParam.layout = SceCommonGuiDialog_B04C8C1A;
	} else {
		layoutParam.layout = SceCommonGuiDialog_52A53037;
	}
	layoutParam.soundId = GUI_IMAGE_DIALOG_SOUND;
	dialogId = SceCommonGuiDialog_CCFCD9A6(&layoutParam);
	if (dialogId < 0)
		return dialogId;
	m_dialogId = dialogId;
	if (param.textureId != IDParam()) {
		ui::Plane *image = GUI_DIALOG_FIND_PART(dialogId, GUI_IMAGE_DIALOG_IMAGE, ui::Plane);

		if (image != NULL) {
			image->SetTexture(param.plugin->GetTexture(param.textureId));
			image->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));

			graph::PlaneObj *obj = image->GetDrawObj(0) != NULL &&
				image->GetDrawObj(0)->IsInherit(graph::PlaneObj::DrawObjType()) ?
				static_cast<graph::PlaneObj *>(image->GetDrawObj(0)) : NULL;

			if (obj != NULL)
				obj->SetScaleMode(graph::PlaneObj::SCALE_SURFACE,
						  graph::PlaneObj::SCALE_SURFACE);
		}
	}
	return 0;
}

void GuiImageDialog::OnResult(SceInt32 value, SceInt32 button)
{
	SceInt32 decided = GUI_IMAGE_DIALOG_CLOSED;

	if (button == GUI_DIALOG_BUTTON_CANCEL)
		decided = GUI_IMAGE_DIALOG_CANCELLED;
	int32_t event = decided == GUI_IMAGE_DIALOG_CANCELLED ? GUI_DIALOG_EVENT_CLOSED : 0;

	if (IsOpen()) {
		if (m_closeOnResult)
			Close();
		GuiDialogResult result;

		result.name = m_param.name;
		result.decided = decided;
		Notify(event, &result);
	}
}
#endif

#ifdef GUI_DIALOG_PANORAMA
GuiSimpleWaitDialog::GuiSimpleWaitDialog() : GuiDialog(&SceCommonGuiDialog_2A68B4A4)
{
}

GuiSimpleWaitDialog::~GuiSimpleWaitDialog()
{
}

int GuiSimpleWaitDialog::Open(const GuiDialogParam &param)
{
	if (param.plugin == NULL || IsOpen())
		return -1;
	m_param.name = param.name;
	const wchar_t *text = GuiDialogText(param);
	CommonGuiLayoutDialogParam layoutParam;

	layoutParam.resourcePlugin = param.plugin;
	layoutParam.layout = SceCommonGuiDialog_2A68B4A4;
	layoutParam.text = text;
	if (param.color.extract_x() >= 0.0f)
		*(math::v4 *)layoutParam.dimmerColor = param.color;
	int dialogId = SceCommonGuiDialog_CCFCD9A6(&layoutParam);

	if (dialogId < 0)
		return dialogId;
	m_dialogId = dialogId;
	return 0;
}

void GuiSimpleWaitDialog::OnResult(SceInt32 value, SceInt32 button)
{
}

GuiCancelDialog::GuiCancelDialog() : GuiDialog(&SceCommonGuiDialog_F8B2D7E1)
{
}

GuiCancelDialog::~GuiCancelDialog()
{
}

void GuiCancelDialog::OnResult(SceInt32 value, SceInt32 button)
{
	SceInt32 decided = (button == 3) ? 0 : -1;
	int32_t event = (decided == 0) ? 2 : 0;

	if (IsOpen()) {
		if (m_closeOnResult)
			Close();
		GuiDialogResult result;

		result.name = m_param.name;
		result.decided = decided;
		Notify(event, &result);
	}
}

GuiOkDialog::GuiOkDialog() : GuiDialog(&SceCommonGuiDialog_AF75CA6D)
{
}

GuiOkDialog::~GuiOkDialog()
{
}

void GuiOkDialog::OnResult(SceInt32 value, SceInt32 button)
{
	SceInt32 decided = (button == 2) ? 0 : -1;
	int32_t event = (decided == 0) ? 1 : 0;

	if (IsOpen()) {
		if (m_closeOnResult)
			Close();
		GuiDialogResult result;

		result.name = m_param.name;
		result.decided = decided;
		Notify(event, &result);
	}
}

GuiYesNoDialog::GuiYesNoDialog() : GuiDialog(&SceCommonGuiDialog_6CD802FC)
{
}

GuiYesNoDialog::~GuiYesNoDialog()
{
}

void GuiYesNoDialog::OnResult(SceInt32 value, SceInt32 button)
{
	SceInt32 decided = (button != 4) ? 1 : 0;
	int32_t event = (decided != 0) ? 4 : 3;

	if (IsOpen()) {
		if (m_closeOnResult)
			Close();
		GuiDialogResult result;

		result.name = m_param.name;
		result.decided = decided;
		Notify(event, &result);
	}
}

GuiModeHintDialog::GuiModeHintDialog() : GuiDialog(&SceCommonGuiDialog_7AEA192C)
{
}

GuiModeHintDialog::~GuiModeHintDialog()
{
}

int GuiModeHintDialog::Open(const GuiDialogParam &param)
{
	return GuiDialog::Open(param);
}

int GuiModeHintDialog::OpenHint(const GuiHintDialogParam &param)
{
	if (param.plugin == NULL || IsOpen())
		return -1;
	const wchar_t *heading = param.plugin->GetString(param.headingId);
	const wchar_t *text = GuiDialogText(param);
	CommonGuiLayoutDialogParam layoutParam;

	layoutParam.resourcePlugin = param.plugin;
	layoutParam.heading = heading;
	layoutParam.text = text;
	if (param.color.extract_x() >= 0.0f)
		*(math::v4 *)layoutParam.dimmerColor = param.color;
	layoutParam.layout = param.layout;
	layoutParam.handler = new GuiMemberDialogHandler<GuiModeHintDialog>(
		this, &GuiModeHintDialog::OnResult);
	if (param.panelColor.extract_x() >= 0.0f)
		*(math::v4 *)layoutParam.bgColor = param.panelColor;
	if (param.imageColor.extract_x() >= 0.0f)
		layoutParam.textColor = param.imageColor;
	layoutParam.image = param.surface;
	int dialogId = SceCommonGuiDialog_CCFCD9A6(&layoutParam);

	if (dialogId < 0)
		return dialogId;
	m_dialogId = dialogId;
	ui::Plane *image = GUI_DIALOG_FIND_PART(dialogId, 23, ui::Plane);

	if (image != NULL) {
		image->SetTexture(param.plugin->GetTexture(param.iconTextureId));
		image->SetColor(param.imageColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		graph::PlaneObj *obj = image->GetDrawObj(0) != NULL &&
			image->GetDrawObj(0)->IsInherit(graph::PlaneObj::DrawObjType()) ?
			static_cast<graph::PlaneObj *>(image->GetDrawObj(0)) : NULL;

		if (obj != NULL)
			obj->SetScaleMode(graph::PlaneObj::SCALE_SURFACE,
					  graph::PlaneObj::SCALE_SURFACE);
	}
	ui::Widget *textWidget = SceCommonGuiDialog_8947FC23(dialogId, 1);

	if (textWidget != NULL)
		textWidget->SetColor(param.imageColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);
	ui::Widget *part8 = SceCommonGuiDialog_8947FC23(dialogId, 8);

	if (part8 != NULL)
		part8->m_parent_protected = true;
	return 0;
}

void GuiModeHintDialog::OnResult(SceInt32 value, SceInt32 button)
{
	SceInt32 decided = (button == 2) ? 0 : -1;
	int32_t event = (decided == 0) ? 1 : 0;

	if (IsOpen()) {
		if (m_closeOnResult)
			Close();
		GuiDialogResult result;

		result.name = m_param.name;
		result.decided = decided;
		Notify(event, &result);
	}
}

GuiTitleInfoDialog::GuiTitleInfoDialog() : GuiDialog(&SceCommonGuiDialog_7AEA192C)
{
}

GuiTitleInfoDialog::~GuiTitleInfoDialog()
{
}

int GuiTitleInfoDialog::Open(const GuiDialogParam &param)
{
	return GuiDialog::Open(param);
}

int GuiTitleInfoDialog::OpenInfo(const GuiHintDialogParam &param)
{
	if (param.plugin == NULL || IsOpen())
		return -1;
	const wchar_t *heading = param.plugin->GetString(param.headingId);
	const wchar_t *text = GuiDialogText(param);
	CommonGuiLayoutDialogParam layoutParam;

	layoutParam.resourcePlugin = param.plugin;
	layoutParam.heading = heading;
	layoutParam.text = text;
	if (param.color.extract_x() >= 0.0f)
		*(math::v4 *)layoutParam.dimmerColor = param.color;
	layoutParam.layout = param.layout;
	layoutParam.handler = new GuiMemberDialogHandler<GuiTitleInfoDialog>(
		this, &GuiTitleInfoDialog::OnResult);
	layoutParam.soundId = GUI_IMAGE_DIALOG_SOUND;
	int dialogId = SceCommonGuiDialog_CCFCD9A6(&layoutParam);

	if (dialogId < 0)
		return dialogId;
	m_dialogId = dialogId;
	return 0;
}

void GuiTitleInfoDialog::OnResult(SceInt32 value, SceInt32 button)
{
	SceInt32 decided = (button == 2) ? 0 : -1;
	int32_t event = (decided == 0) ? 1 : 0;

	if (IsOpen()) {
		if (m_closeOnResult)
			Close();
		GuiDialogResult result;

		result.name = m_param.name;
		result.decided = decided;
		Notify(event, &result);
	}
}
#endif
