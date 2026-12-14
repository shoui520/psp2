/*
 * paf::ui::wutil, as far as converted C++ uses it: the widget system's setup
 * and the listeners it hands out. Names after ScePaf-RE.
 */
#ifndef PAF_WIDGET_WUTIL_H
#define PAF_WIDGET_WUTIL_H

#include <stdint.h>
#include <graphics/gutil.h>
#include <graphics/surface/surface.h>
#include <std/string>
#include <common/string_util.h>
#include <math/using_vectormath/v4.h>

namespace paf {

class Plugin;

namespace ui {

class Environment;
class Handler;
#ifdef PAF_BUILD_2014
class SceneResolution;
#endif
class TextBoxEditListener;
class TextBoxEditMenuListener;

/* told when a plugin starts, before its own start function; an abstract class of sixteen
   virtual methods (all but the first named by their slot, ours) */
#ifdef PAF_BUILD_2014
struct WebSslCertInfo;
#endif

/* what a message dialog is asked with: its owner, its texts (names ours) */
struct MessageDialogParam {
	void *owner;
	int32_t values[5];
	common::String title;
	common::String message;
	common::String button;
#ifndef PAF_BUILD_2014
	/* the owner's, given back when the dialog closes */
	void *user_data;
#endif

#ifdef PAF_BUILD_2014
	void Clear()
	{
		owner = NULL;
		values[0] = 0;
		values[1] = 0;
		values[2] = 0;
		values[3] = 0;
		values[4] = 0;
		title = common::String(L"");
		message = common::String(L"");
		button = common::String(L"");
	}
#endif
};

/* the four texts a dialog is opened with (the web view's: the two lines of its request, the
   user name and the password; names ours) */
struct MessageDialogTexts {
	MessageDialogTexts(const string &line_primary, const string &line_secondary, const string &username,
		const string &password)
		: line_primary(line_primary), line_secondary(line_secondary), username(username), password(password)
	{
	}

	common::String line_primary;
	common::String line_secondary;
	common::String username;
	common::String password;
};

class MessageDialogListener {
public:
	MessageDialogListener();
	virtual ~MessageDialogListener();
	virtual void PluginOnStart(Plugin *plugin) = 0;
	virtual void *Method3() = 0;
	virtual void Method4(bool value) = 0;
	/* whether the page's input is to be stopped while the dialog is open (WebView sends
	   setting 0x1031 off when it is) */
	virtual bool Method5() = 0;
	virtual void Method6(const wstring &text) = 0;
	/* the text of the dialog's text field at the index */
	virtual const wstring *Method7(int index) = 0;
#ifdef PAF_BUILD_2014
	/* 2014 WebViewBase dialog hooks at slots 8..14 (+32..+56). */
	virtual int OpenJsDialog(MessageDialogParam *param) = 0;
	virtual int OpenNavigationWarningDialog(MessageDialogParam *param) = 0;
	virtual void OnDialogIdle() = 0;
	virtual int OpenBadCertificateDialog(MessageDialogParam *param) = 0;
	virtual int OpenBadCertificateDetailDialog(MessageDialogParam *param,
						   WebSslCertInfo *cert_info) = 0;
	virtual int OpenBasicAuthDialog(MessageDialogParam *param,
					const MessageDialogTexts &texts) = 0;
	virtual int OpenNormalDialog(MessageDialogParam *param) = 0;
#else
	/* whether a dialog is open */
	virtual bool Method8() = 0;
	/* opens the dialog asked for */
	virtual int Method9(MessageDialogParam *param) = 0;
	/* opens the dialog of the kind asked for; negative when it cannot */
	virtual int Method10(MessageDialogParam *param) = 0;
	virtual int Method11(MessageDialogParam *param) = 0;
	/* opens the bad SSL certificate dialog asked for; negative when it cannot */
	virtual int Method12(MessageDialogParam *param) = 0;
	/* opens the bad SSL certificate detail dialog asked for */
	virtual int Method13(MessageDialogParam *param, void *texts, int arg) = 0;
	/* opens the dialog asked for with four texts (the web view's user name and password) */
	virtual int Method14(MessageDialogParam *param, const MessageDialogTexts &texts) = 0;
	/* asks whether the origin may have the device's location */
	virtual int Method15(MessageDialogParam *param, const common::String &origin) = 0;
	virtual int Method16(MessageDialogParam *param) = 0;
	/* the owner's dialog closed */
	virtual int Method17(MessageDialogParam *param) = 0;
#endif
};

namespace wutil {

/* what the widget system is made with; Init keeps the listeners for the getters */
class InitParam {
public:
	InitParam();

	gutil::WinHandle whandle;
	void *default_shader_addr;
	int32_t default_shader_size;
	void *surf_dev_mem_addr;
	int32_t surf_dev_mem_size;
	void *surf_def_pool_addr;
	int32_t surf_def_pool_size;
#ifdef PAF_BUILD_2014
	void *text_surface_pool_addr;
	int32_t text_surface_pool_size;
	uint32_t pvf_heap_size;
	int32_t locale;
	void *mem_pvf_japanese_addr;
	uint32_t mem_pvf_japanese_size;
	void *mem_pvf_latin_addr;
	uint32_t mem_pvf_latin_size;
	void *mem_pvf_hangul_addr;
	uint32_t mem_pvf_hangul_size;
	void *mem_pvf_chinese_addr;
	uint32_t mem_pvf_chinese_size;
	void *mem_emoji_font_addr;
	uint32_t mem_emoji_font_size;
	bool no_text;
	int32_t screen_width;
	int32_t screen_height;
	int32_t view_width;
	int32_t view_height;
	float fov;
	int32_t env_param_num;
	int32_t default_resolution_id;
	SceneResolution *env_param;
	uint32_t input_device_mode;
	void *input_handler_pad;
	void *input_handler_touch;
	void *input_handler_touch_rear;
	void *input_handler_motion_sensor;
	void *edit_listener;
	void *web_edit_listener;
	void *message_dialog_listener;
	void *webview_listener;
#else
	int32_t surf_def_pool_device_type;
	/* the screen, and the size and field of view the camera projects with */
	int32_t screen_width;
	int32_t screen_height;
	int32_t view_width;
	int32_t view_height;
	float fov;
	/* the text set up with the graphics when not NULL */
	const graph::TextInitParam *text_param;
	uint32_t input_device_mode;
	void *input_handler_pad;
	void *input_handler_touch;
	void *input_handler_touch_rear;
	void *input_handler_motion_sensor;
	void *edit_listener;
	void *web_edit_listener;
	void *message_dialog_listener;
	void *listener_A55215E5;
	void *webview_listener;
	void *listener_E638AA1F;
#endif
};

#ifdef PAF_BUILD_2014
int32_t Init(InitParam &param);
#else
int32_t Init(const InitParam &param);
#endif
int32_t Term();
void DevTerm();
int32_t DevInit(const gutil::DevInitParam &param);
void SetEnv(Environment *env);

/* what the Environment is sent: the event is put in its queue for the next frame */
void PostTouchScreenEvent(Environment *env, int32_t type, int32_t state, int32_t x, int32_t y,
			  int32_t z, int32_t touch_id);
void PostKeycodeEvent(Environment *env, int32_t type, int32_t port, int32_t keydev,
		      int32_t keycode, int32_t modify, int32_t repeat, int32_t mode);
void PostStateEvent(Environment *env, int32_t type, Handler *target);

/* the listeners Init was given, or made (the edit listener) */
TextBoxEditListener *GetEditListener();
void *GetWebEditListener();
MessageDialogListener *GetMessageDialogListener();
void *GetWebViewListener();

namespace debug {

#ifdef PAF_BUILD_2014
gutil::DevInitParam DevInit(uint32_t width, uint32_t height, SceneResolution *env_param,
			    int32_t env_param_num, int32_t default_resolution_id);
#else
gutil::DevInitParam DevInit(uint32_t width, uint32_t height);
#endif
void DevTerm();
/* gives back the memory a program without the Framework had */
int32_t Term(InitParam &param);
int32_t vec4_printf(char *str, const math::v4 &data);
/* the file loaded as a surface of the default surface pool (0, or an error) */
int32_t LoadGimTexture(const string &path, intrusive_ptr<graph::Surface> &surface);
int32_t LoadPngTexture(const string &path, intrusive_ptr<graph::Surface> &surface);

}
}
}
}

extern "C" {
/* the window, the screen size and the field of view, from the window */
#ifdef PAF_BUILD_2014
paf::ui::wutil::InitParam *ScePafWidget_5245A0F2(paf::ui::wutil::InitParam *param,
						 const paf::gutil::WinHandle *whandle,
						 int32_t width, int32_t height,
						 paf::ui::SceneResolution *env_param,
						 int32_t env_param_num,
						 int32_t default_resolution_id);
#else
paf::ui::wutil::InitParam *ScePafWidget_5245A0F2(paf::ui::wutil::InitParam *param,
						 const paf::gutil::WinHandle *whandle);
#endif
/* what a program without the Framework is made with, from its window (the text set up with the
   graphics is the one it keeps) */
paf::ui::wutil::InitParam ScePafWidget_63D72B1C(const paf::gutil::WinHandle *whandle);
/* the edit menu listener, and the two listeners the names of which are not known */
paf::ui::TextBoxEditMenuListener *ScePafWidget_1EE9D37E(void);
void *ScePafWidget_A55215E5(void);
void *ScePafWidget_E638AA1F(void);
/* the frame begun and ended on the root screen, or in the Environment set with SetEnv; the
   input devices updated when asked to */
int32_t ScePafWidget_095117B9(bool update_input);
}

#endif
