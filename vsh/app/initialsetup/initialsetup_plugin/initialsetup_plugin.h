/*
 * initialsetup_plugin: what the first-boot setup's parts share: the base of its pages, the
 * system language page's model and view, and the first-boot controllers the plugin starts.
 */
#ifndef VSH_APP_INITIALSETUP_INITIALSETUP_PLUGIN_INITIALSETUP_PLUGIN_H
#define VSH_APP_INITIALSETUP_INITIALSETUP_PLUGIN_INITIALSETUP_PLUGIN_H

#include <stdint.h>
#include <rtc.h>
#include <std/map>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>

#include "../initialsetup_main/initialsetup_main.h"

namespace paf {
class Framework;
class HeapAllocBuffer;
class Module;
class Timer;

namespace graph {
class Surface;
}

namespace job {
class JobQueue;
}

namespace ui {
class AnimListener;
class Button;
class Event;
class Handler;
class ListItem;
class ListView;
class PageTurn;
class Plane;
class Scene;
class Widget;
}
}

/* the event callbacks the first-boot controllers tell one another about */
typedef void (*FirstBootCallback)(int32_t event, void *userdata);
typedef void (*InitialSetupFinishCallback)(void *userdata);

/* the base of the setup's pages: its name, and its language page's virtuals */
class FirstBootPageBase {
public:
	explicit FirstBootPageBase(const char *name);
	virtual ~FirstBootPageBase()
	{
	}
	virtual const wchar_t *GetLanguageString(int32_t index) = 0;
	virtual const wchar_t *GetSubString(int32_t index)
	{
		return NULL;
	}
	virtual void SelectLanguage(int32_t index) = 0;

	paf::string m_name;
};

class FirstBootSystemLanguage;

/* the system language page's model: the chosen language in the firmware table */
class SystemLanguageModel {
public:
	SystemLanguageModel();
	~SystemLanguageModel();
	int16_t GetImeIndex(int32_t language);
	int32_t GetSystemLanguageIndex();
	void SetLanguage(int32_t index);
	int32_t GetCount();
	Locale GetLocale(int32_t index);
	const wchar_t *GetLanguageString(int32_t index);
	float GetHeight();
	void ApplyImeLanguage(int32_t index);

private:
	int32_t m_language;
};

/* the system language page's view: its list of languages */
class SystemLanguageView {
public:
	explicit SystemLanguageView(FirstBootPageBase *owner);
	~SystemLanguageView();
	void ResetCells(int32_t count);
	void Build(paf::ui::Widget *parent, int32_t count, int32_t mode, float width);
	void AddCheckMark(paf::ui::Widget *item);
	void RemoveCheckMark(paf::ui::Widget *item);
	void Select(int32_t index);
	void ScrollToSelected();
	void OnItemDecide(paf::ui::Widget *button);
	void AdjustItemText(paf::ui::Widget *box);
	void AddArrow(paf::ui::Widget *button);
	void SetupItem(paf::ui::ListItem *item, int32_t index);

	FirstBootPageBase *m_owner;
	int32_t m_mode;
	paf::ui::ListView *m_listView;
	float m_width;
	float m_maxWidth;
	int32_t m_selected;
	bool m_darkTheme;
};

/* the first-boot background music and its job queue */
class SceFirstBootBgm {
public:
	SceFirstBootBgm();
	~SceFirstBootBgm();
	void Play();
	void Stop();

	FirstBootCallback m_callback;
	void *m_userdata;
	paf::job::JobQueue *m_queue;
};

/* the display area settings widget (0x810442B8) */
class DisplayAreaSetting {
public:
	typedef void (*Callback)(int32_t ratio, void *userdata);

	explicit DisplayAreaSetting(paf::Plugin *plugin);
	~DisplayAreaSetting();
	void SetGuideMessage(const paf::IDParam &messageId);
	void SetBackEnabled(int32_t enabled);
	void Open(int32_t scalingRatio, bool showBack, Callback callback, void *userdata);

private:
	void BuildPage();
	void Cancel();
	static void OnKeyEvent(int32_t eventId, paf::ui::Handler *handler, paf::ui::Event *event,
			       void *userdata);
	static void OnPageClose(int32_t eventId, paf::ui::Handler *handler, paf::ui::Event *event,
				void *userdata);

	int32_t m_ratio;
	int32_t m_initialRatio;
	paf::Plugin *m_plugin;
	paf::ui::Plane *m_basePlane;
	Callback m_callback;
	void *m_userdata;
	bool m_showBack;
	bool m_canceled;
	int32_t m_backLabelMode;
	paf::IDParam m_guideMessage;
};

/* the display area settings page's controller */
class FirstBootDisplayArea {
public:
	FirstBootDisplayArea();
	~FirstBootDisplayArea();
	void Create();
	void Show();

	FirstBootCallback m_callback;
	void *m_userdata;
	DisplayAreaSetting *m_view;
};

/* the first-boot pages' transition */
class FirstBootPageTransition {
public:
	FirstBootPageTransition();
	~FirstBootPageTransition();
	void SetScene(paf::ui::Scene *scene);
	void Run();
	void CreateArrowGuide(paf::ui::Scene *scene);
	void StopHintAnim();
	void OnEvent(int32_t event);
	void PlayHintAnim();

	FirstBootCallback m_callback;
	void *m_userdata;
	paf::ui::Scene *m_scene;
	paf::ui::PageTurn *m_pageTurn;
	paf::ui::Widget *m_arrow;
};

/* the first-boot controller: its scene, job queue and the lists of its work */
class SceFirstBootController {
public:
	SceFirstBootController();
	~SceFirstBootController();
	void Start();
	void SwitchGuide();
	void BuildGuides();
	void BuildGuideTextIds();
	void OnEvent(int32_t event);

	FirstBootCallback m_callback;
	void *m_userdata;
	paf::ui::Scene *m_scene;
	paf::job::JobQueue *m_queue;
	paf::vector<uint32_t> m_guideTextIds;
	paf::vector<paf::ui::Widget *> m_guides;
	int32_t m_currentGuide;
};

/* the callbacks initialsetup_plugin registers with PAF */
void initialsetup_plugin_set_param(paf::Plugin::InitParam2 *param);
void initialsetup_plugin_init(paf::Plugin *plugin);
void initialsetup_plugin_start(paf::Plugin *plugin);
void initialsetup_plugin_stop(paf::Plugin *plugin);
void initialsetup_plugin_exit(paf::Plugin *plugin);

/* base listener for footer button presses (vtable 0x8108AD24) */
class FooterListener {
public:
	virtual ~FooterListener()
	{
	}
	virtual void OnFooterButton(const char *buttonId)
	{
		(void)buttonId;
	}
};

/* Dolce/PS TV footer button guide controller (0x81024594..0x81025e64, 12 bytes) */
class FooterGuide {
public:
	FooterGuide() : m_root(NULL), m_plugin(paf::Plugin::Find("initialsetup_plugin"))
	{
	}
	virtual ~FooterGuide();
	virtual void SetBackHidden(bool hidden)
	{
		(void)hidden;
	}
	virtual void UpdateLocale()
	{
	}
	virtual void Build() = 0;

	void Init(paf::ui::Widget *root);
	void SetVisible(bool visible);

protected:
	void FadeOut(paf::ui::Widget *widget, bool animate);
	void FadeIn(paf::ui::Widget *widget, bool animate);
	void OpenGuideTemplate(const char *name);
	paf::ui::Widget *FindGuide(const char *name);
	void SetGuideText(paf::ui::Widget *guide, const paf::wstring &text);

	paf::ui::Widget *m_root;
	paf::Plugin *m_plugin;
};

class FooterGuideCircle : public FooterGuide {
public:
	FooterGuideCircle();
	virtual ~FooterGuideCircle();
	virtual void SetBackHidden(bool hidden);
	virtual void UpdateLocale();
	virtual void Build();
};

class FooterGuideCross : public FooterGuide {
public:
	FooterGuideCross();
	virtual ~FooterGuideCross();
	virtual void SetBackHidden(bool hidden);
	virtual void UpdateLocale();
	virtual void Build();
};

/* footer bar controller (0x8101FB88, 20 bytes) */
class InitialSetupFooter {
public:
	InitialSetupFooter();
	~InitialSetupFooter();
	paf::ui::Button *FindButton(const char *buttonId);
	void Init(paf::ui::Widget *root);
	void SetButtonVisible(const char *buttonId, bool visible);
	void SetButtonEnabled(const char *buttonId, bool enabled);
	void SetButtonConfirm(const char *buttonId, bool enabled);
	void SetButtonText(const char *buttonId, const paf::wstring &text);
	void ResetButtonText(const char *buttonId);
	void UpdateLocale();
	void SetFooterVisible(bool visible);
	void SetFooterEnabled(bool enabled);
	void OnButtonSizeReady(paf::ui::Widget *widget);
	void OnButtonDecide(paf::ui::Button *button);

	static void OnButtonSizeCallback(int32_t eventId, paf::ui::Handler *handler,
					 paf::ui::Event *event, void *userdata);
	static void OnButtonDecideCallback(int32_t eventId, paf::ui::Handler *handler,
					   paf::ui::Event *event, void *userdata);

	FooterListener *m_listener;
	paf::ui::Widget *m_root;
	FooterGuide *m_dolceGuide;
	paf::map<paf::string, float> m_buttonWidths;
};

/* animated 3D background controller (0x810218B8..0x810226E4, 44 bytes) */
class InitialSetupBackground {
public:
	InitialSetupBackground();
	~InitialSetupBackground();
	void AttachPlane(paf::ui::Plane *plane);
	void Stop();
	void SetDirection(int32_t direction);

private:
	void StartMoveBack();
	void StartMoveForward();
	void UpdateZ();
	void UpdateY();
	void UpdateX();
	void UpdateRot();
	static void OnTickCallback(void *userdata);

	paf::ui::Widget *m_widget;
	float m_rotSpeed;
	paf::Timer *m_rotTimer;
	float m_yDir;
	paf::Timer *m_yTimer;
	float m_zDir;
	paf::Timer *m_zTimer;
	float m_xSpeed;
	paf::Timer *m_xTimer;
	float m_yOffset;
	float m_yAccel;
};

/* shared background job queue singleton (0x81021168) */
class InitialSetupJobQueue {
public:
	~InitialSetupJobQueue();
	static InitialSetupJobQueue *Instance();
	void Init();
	int32_t Shutdown();
	paf::job::JobQueue *GetQueue();

	paf::common::SharedPtr<paf::job::JobQueue> m_queue;
};

/* base class of all 18 wizard pages (0x8100ccb4..0x8100eb98, 36 bytes) */
class InitialSetupPageBase {
public:
	InitialSetupPageBase();
	virtual ~InitialSetupPageBase() = 0;
	virtual void OnBack()
	{
	}
	virtual void OnProceed()
	{
	}
	virtual void OnCancel()
	{
	}
	virtual void OnOk()
	{
	}
	virtual void OnSystemEvent(const int32_t *event)
	{
		(void)event;
	}
	virtual void OnDialogButton(const paf::string &pageName, int32_t buttonIndex)
	{
		(void)pageName;
		(void)buttonIndex;
	}
	virtual void OnOpen()
	{
	}
	virtual int32_t OnDataAccess(uint16_t jobId)
	{
		(void)jobId;
		return 0;
	}
	virtual void OnDataAccessComplete(uint16_t jobId, int32_t result)
	{
		(void)jobId;
		(void)result;
	}

	void AttachPlane(paf::ui::Plane *plane);
	void Close();
	paf::ui::Plane *GetPlane();
	bool UseSlideAnim();
	bool EnableDrawTarget(paf::ui::Widget *widget);
	void ShrinkScrollBox(paf::ui::Widget *widget);
	void ExpandScrollBox(paf::ui::Widget *widget);
	void ScrollToTop(paf::ui::Widget *scrollView, float offset, float duration);
	void ScrollToBottom(paf::ui::Widget *scrollView, float offset);
	void EnqueueDataAccess(uint16_t jobId);
	void RegisterTitleAdjust(paf::ui::Widget *widget);
	void RegisterScaleToWidth(paf::ui::Widget *widget, int32_t maxWidth);
	void FocusWidget(paf::ui::Widget *widget);
	paf::ui::Widget *FindPageChild(const paf::string &pageName,
				       const paf::IDParam &childId) const;
	void SwitchSubPage(const paf::string &pageName);
	void OpenSubPage(const paf::string &pageName, const paf::IDParam &templateId);
	void ShowMessagePage(const paf::string &pageName, const paf::wstring &message,
			     int32_t buttonMode);
	void ShowBusyPage(const paf::wstring &message);

	static void OnTitleReadyCallback(int32_t eventId, paf::ui::Handler *handler,
					 paf::ui::Event *event, void *userdata);
	static void OnScaleReadyCallback(int32_t eventId, paf::ui::Handler *handler,
					 paf::ui::Event *event, void *userdata);
	static void OnDialogButtonCallback(int32_t eventId, paf::ui::Handler *handler,
					   paf::ui::Event *event, void *userdata);
	static void OnScrollBoxReadyCallback(int32_t eventId, paf::ui::Handler *handler,
					     paf::ui::Event *event, void *userdata);

	paf::ui::Plane *m_plane;
	bool m_closed;
	paf::map<paf::string, paf::ui::Plane *> m_subPages;
	paf::string m_currentSubPage;
};

/* initialsetup_plugin's application controller singleton (0x8100a63e, 80 bytes) */
class InitialSetupApp : public FooterListener {
public:
	InitialSetupApp();
	virtual ~InitialSetupApp();
	virtual void OnFooterButton(const char *buttonId);

	static InitialSetupApp *Create();
	static void Destroy();

	void Init(int32_t mode);
	void Start();
	void Stop();
	void Exit();

	void PlayPanelFlipAnim(paf::ui::Widget *widget);
	void PlayIntroZoomAnim(paf::ui::Widget *widget);
	void PlaySlideInAnim(paf::ui::Widget *widget, const paf::math::v4 &fromPos, float delay);
	void PlaySlideOutAnim(paf::ui::Widget *widget, const paf::math::v4 &toPos,
			      void (*onEnd)(paf::Timer *, paf::ui::AnimListener *, void *, void *,
					    void *));
	paf::ui::Plane *CreatePagePlane();
	void PushPage(uint32_t pageIndex, int32_t animType);
	void SetProceedVisible(bool visible);
	void UpdateFooterLocks();
	void SetBackVisible(bool visible);
	void OpenBaseScene();

	bool SetCallback(InitialSetupFinishCallback callback, void *userdata);
	void SetBackEnabled(bool enabled);
	void SetSkipEnabled(bool enabled);
	void Pause();
	void Resume();
	void NotifyEvent(const int32_t *event);
	void NextPage(uint32_t pageIndex);
	void PlayCloseAnim(int32_t pageIndex);
	void PopPageWithAnim(int32_t animType);
	void PrevPage();
	void Finish();
	void RemoveHistoryFromTop(uint32_t depth);
	void RemoveTopHistory();
	int32_t GetCurrentPage();
	void SetProceedLocked(bool enabled);
	void SetBackLocked(bool enabled);
	void SetProceedText(const paf::wstring &text);
	void ResetProceedText();
	void SetProceedConfirm(bool enabled);
	void SetFooterVisible(bool visible);
	void SetSystemLocale(Locale locale);
	void SetPreviewLocale(Locale locale);
	void RestoreLocale();
	void CloseScene();

	static void OnCloseSceneCallback(InitialSetupApp *app);
	static void OnAnimUnlockCallback(paf::Timer *timer, paf::ui::AnimListener *listener,
					 void *widget, void *userdata, void *extra);
	static void OnSlideOutEndCallback(paf::Timer *timer, paf::ui::AnimListener *listener,
					  void *widget, void *userdata, void *extra);
	static void OnCloseTimerCallback(int32_t eventId, paf::ui::Handler *handler,
					 paf::ui::Event *event, void *userdata);

	paf::vector<InitialSetupPageBase *> m_pages;
	paf::vector<uint32_t> m_history;
	InitialSetupFooter *m_footer;
	paf::ui::Plane *m_basePlane;
	paf::common::SharedPtr<InitialSetupBackground> m_background;
	paf::ui::Plane *m_bgPlane;
	bool m_proceedLocks[2];
	bool m_backLocks[2];
	InitialSetupFinishCallback m_callback;
	void *m_userdata;
	int32_t m_mode;
	Locale m_locale;
	bool m_active;
};

/* initialsetup_plugin's HTTP loader and image manager singletons */
class HttpLoadListener {
public:
	virtual ~HttpLoadListener()
	{
	}
	virtual void OnLoadComplete(paf::common::SharedPtr<paf::HeapAllocBuffer> buffer,
				    void *userdata)
	{
		(void)buffer;
		(void)userdata;
	}
};

struct HttpLoadParam {
	HttpLoadParam();
	paf::string url;
	int32_t isBinary;
	HttpLoadListener *listener;
	void *userdata;
};

void initHttpLoader();
void termHttpLoader();
void requestHttpLoad(const HttpLoadParam &param);
void cancelAllHttpLoads();

class ImageManagerListener {
public:
	virtual ~ImageManagerListener()
	{
	}
	virtual void OnImageReady(const char *url, int32_t result,
				  paf::intrusive_ptr<paf::graph::Surface> *surface) = 0;
};

template <typename T>
class ImageManagerMemberListener : public ImageManagerListener {
public:
	typedef void (T::*Callback)(const char *url, int32_t result,
				    paf::intrusive_ptr<paf::graph::Surface> *surface,
				    void *userdata);

	ImageManagerMemberListener(T *owner, Callback callback, void *userdata)
		: m_owner(owner), m_callback(callback), m_userdata(userdata)
	{
	}

	virtual ~ImageManagerMemberListener()
	{
	}

	virtual void OnImageReady(const char *url, int32_t result,
				  paf::intrusive_ptr<paf::graph::Surface> *surface)
	{
		if (m_owner != NULL && m_callback != NULL)
			(m_owner->*m_callback)(url, result, surface, m_userdata);
	}

private:
	T *m_owner;
	Callback m_callback;
	void *m_userdata;
};

struct ImageSizeParam {
	uint32_t width;
	uint32_t height;
};

class ImageLoaderListener {
public:
	virtual ~ImageLoaderListener()
	{
	}
	virtual void OnImageLoaded(paf::intrusive_ptr<paf::graph::Surface> *surface,
				   void *userdata)
	{
		(void)surface;
		(void)userdata;
	}
};

struct ImageLoadRequest {
	paf::string url;
	uint32_t width;
	uint32_t height;
	ImageLoaderListener *listener;
	void *userdata;
};

void initImageLoader();
void termImageLoader();
void initImageLoadRequest(ImageLoadRequest *req);
void submitImageLoadRequest(const ImageLoadRequest *req);
void cancelAllImageLoads();

void initResourceLoader();
void termResourceLoader();
void requestManagedImage(const char *url, ImageManagerListener *listener,
			 const ImageSizeParam *size);
void clearManagedImages();

/* NP account helper routines (0x81046ce0..0x81046f4e) */
typedef void (*NpAccountCallback)(int32_t result, void *userdata);

struct NpAccountInitParam {
	int32_t reserved[3];
};

struct NpAccountLogoutParam {
	int32_t reserved;
};

struct NpAccountSigninParam {
	paf::string email;
	paf::string password;
	int32_t reserved;
};

struct NpAccountCreateParam {
	int32_t region;
	int32_t language;
	paf::string country;
	int32_t birthYear;
	int32_t birthMonth;
	paf::string postalCode;
	int32_t flags;
};

struct NpAccountErrorInfo {
	paf::string message;
	int32_t code;
};

int32_t npAccountInit(const NpAccountInitParam *param);
int32_t npAccountTerm();
void npAccountLogoutParamInit(NpAccountLogoutParam *param, NpAccountCallback cb, void *userdata);
int32_t npAccountLogout(const NpAccountLogoutParam *param);
void npAccountSigninParamInit(NpAccountSigninParam *param, NpAccountCallback cb, void *userdata);
int32_t npAccountSignin(const NpAccountSigninParam *param);
void npAccountCreateParamInit(NpAccountCreateParam *param, NpAccountCallback cb, void *userdata);
int32_t npAccountCreate(const NpAccountCreateParam *param);
void npAccountSubAccountParamInit(NpAccountLogoutParam *param, NpAccountCallback cb,
				  void *userdata);
int32_t npAccountSubAccount(const NpAccountLogoutParam *param);
void npAccountUpdateParamInit(NpAccountLogoutParam *param, NpAccountCallback cb, void *userdata);
int32_t npAccountUpdate(const NpAccountLogoutParam *param);
int32_t npAccountGetErrorInfo(NpAccountErrorInfo *info);

/* account and setup state singleton (0x81006cb0..0x810073a4) */
class InitialSetupData {
public:
	struct RequestContext {
		virtual ~RequestContext();
		int32_t m_type;
		InitialSetupData *m_owner;
		NpAccountCallback m_callback;
		void *m_userdata;
	};

	InitialSetupData();
	~InitialSetupData();
	static InitialSetupData *Instance();

	int32_t Init();
	int32_t Term();
	void Logout(NpAccountCallback callback, void *userdata);
	void SignIn(NpAccountCallback callback, void *userdata);
	void SetEmail(const paf::wstring &email);
	void SetPassword(const paf::wstring &password);
	const paf::wstring &GetEmail() const;
	const paf::wstring &GetPassword() const;
	bool IsSignedIn() const;
	int32_t ClearInitializeBit();
	void SetNetworkConfigured(bool configured);
	bool IsNetworkConfigured() const;
	void CreateAccount(NpAccountCallback callback, void *userdata);
	void CreateSubAccount(NpAccountCallback callback, void *userdata);
	void SetRegionInfo(int32_t region, int32_t language);
	void SetBirthDate(int32_t year, int32_t month);
	void SetCountry(const paf::wstring &country);
	void SetPostalCode(const paf::wstring &postalCode);
	void SetGender(const int32_t *gender);
	void GetRegionInfo(int32_t *region, int32_t *language) const;
	void GetBirthDate(int32_t *year, int32_t *month) const;
	int32_t *GetAccountTypePtr();
	paf::wstring *GetOnlineIdPtr();
	paf::wstring *GetFirstNamePtr();
	paf::wstring *GetLastNamePtr();
	paf::string *GetRegionCodePtr();
	int32_t GetErrorCode() const;
	int32_t GetStatus() const;
	int32_t *GetGenderPtr();
	void UpdateAccount(NpAccountCallback callback, void *userdata);
	paf::string *GetErrorMessagePtr();
	void OnSignInComplete(int32_t result, RequestContext *ctx);
	static void OnAccountCallback(int32_t result, void *userdata);

	paf::wstring m_email;
	paf::wstring m_password;
	bool m_signedIn;
	int32_t m_accountType;
	paf::wstring m_onlineId;
	paf::wstring m_firstName;
	paf::wstring m_lastName;
	paf::string m_regionCode;
	int32_t m_errorCode;
	int32_t m_status;
	int32_t m_region;
	int32_t m_language;
	paf::wstring m_country;
	int32_t m_birthYear;
	int32_t m_birthMonth;
	paf::wstring m_postalCode;
	int32_t m_gender;
	paf::string m_errorMessage;
	bool m_networkConfigured;
};

/* the callbacks avplayer_plugin registers with PAF */
void avplayer_plugin_set_param(paf::Plugin::InitParam2 *param);
void avplayer_plugin_init(paf::Plugin *plugin);
void avplayer_plugin_start(paf::Plugin *plugin);
void avplayer_plugin_stop(paf::Plugin *plugin);
void avplayer_plugin_exit(paf::Plugin *plugin);

/* the model's type and the system's initialize flag (initialsetup_util.cpp) */
int32_t getRegionCode();
void logRegMgrError(int32_t err);
int32_t getDefaultSystemLanguage();
void setSystemLanguage(int32_t language);
int32_t getInitializeFlag();
void setInitializeFlag(int32_t flag);
bool isDolceModel();
void showSystemError(int32_t err, int32_t flag);

/* telephony availability query (0x8103bd88) */
int32_t checkTelephonyAvailable(int32_t *available);

/* legal notice popup launcher (0x81022f04) and URL lookup (0x81046f70) */
void openLegalNoticePopup();
int32_t getLegalNoticeUrl(int32_t docType, paf::string *outUrl);

/* rich text document viewer launcher (0x81026a3e) */
void openRichTextViewer(paf::ui::Widget *parent, const char *url,
			void (*onReady)(void *), void *userdata);

/* PSN country / language table helpers (0x8102138c..0x810218b8) */
int32_t getPsnCountryCount();
int32_t findPsnCountryByCode(const char *code);
int32_t getDefaultPsnCountryIndex(int32_t regionCode, int32_t sysLang);
int32_t getDefaultPsnLangIndex(int32_t sysLang);
uint32_t getPsnCountryNameId(int32_t countryIndex);
const char *getPsnCountryCode(int32_t countryIndex);
int32_t getPsnLangCountForCountry(int32_t countryIndex);
int32_t getPsnLangForCountry(int32_t countryIndex, int32_t langPos);
bool hasPsnLangSelection(int32_t countryIndex, int32_t langIndex);
uint32_t getPsnLangNameId(int32_t langId);
const char *getPsnLangCode(int32_t langId);

/* date/time setting model and view (0x8103bec4..0x8103c620) */
struct DateTimeSettingParam {
	DateTimeSettingParam();
	SceDateTime dateTime;
	int32_t mode;
	int32_t flags;
	int32_t showSeconds;
	int32_t dateFormat;
	int32_t timeFormat;
	int16_t minYear;
	int16_t maxYear;
	paf::wstring amText;
	paf::wstring pmText;
	paf::Plugin *plugin;
	paf::ui::Plane *parentPlane;
};

class DateTimeSettingModel {
public:
	static DateTimeSettingModel *Instance();
	~DateTimeSettingModel();
	int32_t ApplyRtcConf();
	int32_t GetDateFormat();
	int32_t GetTimeFormat();
	int32_t GetTimeZone();
	void SetTimeZone(int32_t tz);
	int32_t GetCurrentDateTime(SceDateTime *out);
	int32_t SetDateTime(const SceDateTime *dt);
	void GetDefaultDateTime(SceDateTime *out);
	int32_t GetDefaultYear();
	int16_t GetMinYear();
	int16_t GetMaxYear();
	bool HasStoredDateTime();
	int32_t LoadFromRegistry();

private:
	DateTimeSettingModel()
		: m_dateFormat(0), m_timeFormat(0), m_timeZone(0), m_autoSummerTime(0)
	{
	}

	int32_t m_dateFormat;
	int32_t m_timeFormat;
	int32_t m_timeZone;
	int32_t m_autoSummerTime;
};

class DateTimeSettingImpl;

class DateTimeSettingView {
public:
	typedef void (*ChangeCallback)(void *userdata);

	DateTimeSettingView();
	~DateTimeSettingView();
	int32_t Build(const DateTimeSettingParam &param);
	int32_t Cancel();
	int32_t SetDateTime(const SceDateTime &dt);
	void SetChangeCallback(ChangeCallback callback, void *userdata);
	void Focus();
	int32_t GetSelectedDateTime(SceDateTime *out);
	bool IsBusy();

private:
	paf::common::SharedPtr<DateTimeSettingImpl> m_impl;
};

/* typed child lookup matching Sony's inline 3-call check pattern */
#define FIND_PAGE_CHILD(type, page, id) \
	((FindPageChild((page), (id)) != NULL && \
	  FindPageChild((page), (id))->IsInherit(type::TypeName())) \
		 ? static_cast<type *>(FindPageChild((page), (id))) \
		 : static_cast<type *>(NULL))

#endif
