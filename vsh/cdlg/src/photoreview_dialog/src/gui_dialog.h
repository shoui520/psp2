/*
 * The image dialogs' SceCommonGuiDialog dialogs as EventDispatchers: a dialog opened from a
 * GuiDialogParam tells its listeners how it closed. The photo apps and the image dialogs
 * (libcdlg_photoreview, libcdlg_cameraimport, libcdlg_photoimport, libcdlg_calendar_review, ...)
 * build the same code; no binary names it, so the classes, their methods and this file's name
 * are ours.
 */
#ifndef PHOTOREVIEW_DIALOG_GUI_DIALOG_H
#define PHOTOREVIEW_DIALOG_GUI_DIALOG_H

#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <std/string>
#include <math/using_vectormath/v4.h>
#include <versatileparam/idparam.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "event_dispatcher.h"

/* what a dialog tells its listeners as it closes, with a GuiDialogResult */
enum {
	GUI_DIALOG_EVENT_CLOSED = 1,	/* closed or cancelled */
	GUI_DIALOG_EVENT_DECIDED = 2	/* the confirmation's first button */
};

/* the button the library reports for a cancel */
#define GUI_DIALOG_BUTTON_CANCEL	2

/* what a dialog shows: SceCommonGuiDialog's parameters, in the form the dialogs take them */
class GuiDialogParam {
public:
	GuiDialogParam(const paf::IDParam &id = paf::IDParam())
		: plugin(NULL), textId(id), type(0), defaultButton(0), cancelButton(2),
		  color(-1.0f, -1.0f, -1.0f, -1.0f), modal(true), buttonCount(0), option()
#ifdef GUI_DIALOG_IMAGE
		  , standalone(false)
#endif
	{
	}

	paf::Plugin *plugin;
	/* the text, by its ID in the plugin's resource when text is empty */
	paf::IDParam textId;
	paf::wstring text;
	/* given back in the dialog's GuiDialogResult */
	paf::string name;
	/* a message dialog's type (the error it shows) */
	SceInt32 type;
	/* a message dialog's buttons: 0, 1, or 2 for anything else */
	SceInt32 defaultButton;
	SceInt32 cancelButton;
	/* a layout dialog's dimmer colour; its own while x is negative */
	paf::math::v4 color;
	bool modal;
	SceInt32 buttonCount;
	CommonGuiMessageDialogOption option;
#ifdef GUI_DIALOG_IMAGE
	/* an image dialog's heading and texture, by their IDs in the plugin's resource */
	paf::IDParam headingId;
	paf::IDParam textureId;
	/* no reader found (name ours) */
	bool standalone;
#endif
};

/* the argument a dialog's event comes with */
class GuiDialogResult {
public:
	paf::string name;
	/* the dialog closed with another button than cancel */
	SceInt32 decided;
};

/* a dialog with the given layout: Open shows it as a waiting dialog */
class GuiDialog : public EventDispatcher {
public:
	GuiDialog(const CommonGuiDialogLayout *layout);
	virtual ~GuiDialog();

	virtual int Open(const GuiDialogParam &param);
	virtual void Close();
	virtual bool IsOpen();
#ifdef GUI_DIALOG_PANORAMA
	bool GetCloseOnResult() const;
#endif
	/* a button was pressed */
	virtual void OnResult(SceInt32 value, SceInt32 button) = 0;

	/* OnResult on the dialog arg */
	static void ResultCB(SceInt32 value, SceInt32 button, void *arg);

	GuiDialogParam m_param;
	const CommonGuiDialogLayout *m_layout;
	/* OnResult closes the dialog */
	bool m_closeOnResult;
	/* the open dialog, or -1 */
	int m_dialogId;
};

#ifndef GUI_DIALOG_IMAGE
/* a small waiting dialog without buttons (SceCommonGuiDialog_2A68B4A4) */
class GuiWaitDialog : public GuiDialog {
public:
	GuiWaitDialog();
#ifdef GUI_DIALOG_NOINLINE_SUBDTOR
	__attribute__((noinline)) virtual ~GuiWaitDialog() {}
#endif

	virtual int Open(const GuiDialogParam &param);
	virtual void OnResult(SceInt32 value, SceInt32 button);
};

/* a question with OK and cancel (SceCommonGuiDialog_92752DE2) */
class GuiConfirmDialog : public GuiDialog {
public:
	GuiConfirmDialog();

	virtual void OnResult(SceInt32 value, SceInt32 button);
};

#endif

/* a message dialog (SceCommonGuiDialog_7AEA192C) */
class GuiMessageDialog : public GuiDialog {
public:
	GuiMessageDialog();
#ifdef GUI_DIALOG_NOINLINE_SUBDTOR
	__attribute__((noinline)) virtual ~GuiMessageDialog() {}
#endif

	virtual int Open(const GuiDialogParam &param);
	virtual void OnResult(SceInt32 value, SceInt32 button);
};

#ifdef GUI_DIALOG_IMAGE
/* what a closed image dialog's result has in place of a truth value */
enum {
	GUI_IMAGE_DIALOG_CANCELLED = 0,
	GUI_IMAGE_DIALOG_CLOSED = -1
};

/* a dialog with an image, and an OK button when it is modal */
class GuiImageDialog : public GuiDialog {
public:
	GuiImageDialog();

	virtual int Open(const GuiDialogParam &param);
	virtual void OnResult(SceInt32 value, SceInt32 button);
};
#endif

#ifdef GUI_DIALOG_PANORAMA
/* extended dialog parameters used by ScePanorama hint/error dialogs (0x8103111a / 0x81031522) */
class GuiHintDialogParam : public GuiDialogParam {
public:
	GuiHintDialogParam(const paf::IDParam &id = paf::IDParam())
		: GuiDialogParam(id),
		  panelColor(-1.0f, -1.0f, -1.0f, -1.0f),
		  imageColor(-1.0f, -1.0f, -1.0f, -1.0f)
	{
		layout.page = NULL;
		layout.parts = NULL;
		layout.buttons = NULL;
	}

	CommonGuiDialogLayout layout;
	paf::math::v4 panelColor;
	paf::math::v4 imageColor;
	paf::intrusive_ptr<paf::graph::Surface> surface;
	paf::IDParam iconTextureId;
};

/* small waiting dialog without buttons (SceCommonGuiDialog_2A68B4A4, 0x81030642) */
class GuiSimpleWaitDialog : public GuiDialog {
public:
	GuiSimpleWaitDialog();
	virtual ~GuiSimpleWaitDialog() {}

	virtual int Open(const GuiDialogParam &param);
	virtual void OnResult(SceInt32 value, SceInt32 button);
};

/* cancel-only dialog (SceCommonGuiDialog_F8B2D7E1, 0x81030814) */
class GuiCancelDialog : public GuiDialog {
public:
	GuiCancelDialog();
	virtual ~GuiCancelDialog() {}

	virtual void OnResult(SceInt32 value, SceInt32 button);
};

/* OK-only dialog (SceCommonGuiDialog_AF75CA6D, 0x810308be) */
class GuiOkDialog : public GuiDialog {
public:
	GuiOkDialog();
	virtual ~GuiOkDialog() {}

	virtual void OnResult(SceInt32 value, SceInt32 button);
};

/* Yes/No confirmation dialog (SceCommonGuiDialog_6CD802FC, 0x81030968) */
class GuiYesNoDialog : public GuiDialog {
public:
	GuiYesNoDialog();
	virtual ~GuiYesNoDialog() {}

	virtual void OnResult(SceInt32 value, SceInt32 button);
};

/* mode hint dialog with optional image (SceCommonGuiDialog_7AEA192C, 0x810310f2) */
class GuiModeHintDialog : public GuiDialog {
public:
	GuiModeHintDialog();
	virtual ~GuiModeHintDialog() {}

	virtual int Open(const GuiDialogParam &param);
	virtual int OpenHint(const GuiHintDialogParam &param);
	virtual void OnResult(SceInt32 value, SceInt32 button);
};

/* title+message info dialog (SceCommonGuiDialog_7AEA192C, 0x810314fa) */
class GuiTitleInfoDialog : public GuiDialog {
public:
	GuiTitleInfoDialog();
	virtual ~GuiTitleInfoDialog() {}

	virtual int Open(const GuiDialogParam &param);
	virtual int OpenInfo(const GuiHintDialogParam &param);
	virtual void OnResult(SceInt32 value, SceInt32 button);
};
#endif

#endif
