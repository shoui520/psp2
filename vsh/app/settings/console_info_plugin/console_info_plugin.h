/*
 * SceSettings console_info_plugin (0x81024a08..0x81038a50 CEX):
 * System Information, Error History, Intellectual Property Notices,
 * PlayStation Mobile Runtime, and Auto-Start Settings.
 */
#ifndef SETTINGS_CONSOLE_INFO_PLUGIN_H
#define SETTINGS_CONSOLE_INFO_PLUGIN_H

#include <scetypes.h>
#include <plugin.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <thread/mutex.h>
#include <data_accessor/data_accessor.h>
#include <ui_manager/ui_manager.h>
#include <vsh/app/shell/src/patch_chk_plugin/game_update.h>

extern "C" DataAccessor *SceSystemSettingsCore_51A8F9FA(void);

class LegalNoticeItem {
public:
	LegalNoticeItem(bool isExtra, const wchar_t *header)
		: m_isExtra(isExtra),
		  m_header(header)
	{
	}

	bool m_isExtra;
	paf::wstring m_header;
	paf::wstring m_body;
};

class LegalNoticeBuilder;

class ExtraLicenseReader {
public:
	ExtraLicenseReader();
	~ExtraLicenseReader();

	bool findLicenseFile();
	bool checkAvailable();
	SceInt32 loadInto(LegalNoticeBuilder *builder);

	paf::string m_path;
	char m_mountPoint[16];
};

class LegalNoticeBuilder {
public:
	explicit LegalNoticeBuilder(paf::Plugin *plugin);
	~LegalNoticeBuilder();

	void addOpenCv();
	void addWelcomeParkFlann();
	void addPanoramicCameraOpenCv();
	void addWebKit();
	void addPixman();
	void addPcre();
	void addOpenSsl();
	void addLibxml2();
	void addLibjpegTurbo();
	void addLibjpeg();
	void addIcuBrowser();
	void addFreeTypeBrowser();
	void addExpat();
	void addDtoa();
	void addCurl();
	void addInternetBrowserCairo();
	void addCalendarLibical();
	void addStrlcpy();
	void addSquish();
	void addProtobuf();
	void addOpus();
	void addNetBsd();
	void addMd5();
	void addLibusrsctp();
	void addLibtiff();
	void addJerasure();
	void addMpscQueue();
	void addIcuSystem();
	void addGiflib();
	void addFreeTypeSystem();
	void addFreeBsd();
	void addCjson();
	void addSystemSoftwareBlist();
	void addMp3License();
	void addSonyMusicPublishing();
	void addSkype();
	void addLocationTechnology();
	void addRsaBsafe();
	void addQualcomm();
	void addRakuhira();
	void addIwnn();
	void addMpeg4Patent();
	void addAvcPatent();
	void addHdmi();
	void addFontworks();
	void addAsiaFont();
	void addNetFront();
	void addPlayStationTrademarks();

	void buildAll();
	void clear();
	void syncExtraLicenses();
	void renderHtml();

	paf::Plugin *m_plugin;
	paf::vector<LegalNoticeItem *> m_items;
	bool m_isDolce;
	ExtraLicenseReader *m_extraReader;
	paf::wstring m_html;
};

/* Auto-start settings & shared parental/job-queue helpers */
struct ParentalAppEntry {
	SceInt32 parentalLevel;
	paf::string titleId;
};

struct TriggerAppItem {
	SceInt32 index;
	bool enabled;
	paf::string titleId;
	paf::wstring title;
	paf::string iconPath;
	bool restricted;

	TriggerAppItem()
		: index(0),
		  enabled(false),
		  restricted(false)
	{
	}
};

class AutoStartSettings;
class AutoStartSettingsListener;

class ConsoleInfoJobQueue {
public:
	ConsoleInfoJobQueue(const char *name, SceInt32 priority);
	~ConsoleInfoJobQueue();

	paf::job::JobQueue *getQueue() const { return m_queue.get(); }

	paf::common::SharedPtr<paf::job::JobQueue> m_queue;
};

class TriggerUtilSettingsApi {
public:
	TriggerUtilSettingsApi();
	~TriggerUtilSettingsApi();

	SceInt32 initialize();
	SceInt32 terminate();
	SceInt32 startLoad(AutoStartSettingsListener *listener);
	SceInt32 clearItems();
	bool cancelLoad();
	SceInt32 cancelAll();
	SceUInt32 getItemCount() const { return (SceUInt32)m_items.size(); }
	const TriggerAppItem &getItem(SceUInt32 index);
	void setAutoStartAvailable(const paf::string &titleId, bool available);
	bool mergeItems(const paf::vector<TriggerAppItem> &newItems);
	void onLoadFinished(SceInt32 result, const paf::vector<TriggerAppItem> &newItems);

	paf::vector<TriggerAppItem> m_items;
	void *m_pad;
	paf::common::SharedPtr<paf::job::JobItem> m_loadJob;
	paf::common::SharedPtr<ConsoleInfoJobQueue> m_jobQueue;
	AutoStartSettingsListener *m_listener;
	paf::thread::Mutex *m_mutex;
};

class AutoStartSettingsListener {
public:
	virtual ~AutoStartSettingsListener() {}
	virtual void onTriggerUtilEvent(SceInt32 errorCode, bool changed) = 0;
};

class AutoStartSettings : public AutoStartSettingsListener {
public:
	AutoStartSettings();
	virtual ~AutoStartSettings();
	virtual void onTriggerUtilEvent(SceInt32 errorCode, bool changed);

	void onPluginInit(paf::Plugin *plugin);
	void onPluginStart(paf::Plugin *plugin);
	void onPluginStop(paf::Plugin *plugin);
	void onPluginExit(paf::Plugin *plugin);
	void onPageActivate();
	SceInt32 onPageDeactivate();
	SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);
	SceInt32 onPress(const char *elementId, const char *newValue);
	void onCustomEvent(const SceUInt32 *event);

	void clearUiItems();
	void restoreFocus();
	paf::ui::Widget *findIconPlane(const paf::string &elementId);
	void adjustItemLayout(const paf::string &elementId);
	void addAppItem(const paf::string &titleId, const paf::wstring &title,
			const paf::string &iconPath, bool enabled, bool restricted);
	void rebuildUiItems();
	void saveFocus();

	paf::common::SharedPtr<TriggerUtilSettingsApi> m_api;
	paf::common::SharedPtr<ConsoleInfoJobQueue> m_uiJobQueue;
	bool m_loaded;
	paf::string m_focusedItemId;
	paf::vector<paf::string> m_itemIds;
};

class LegalInformationController {
public:
	LegalInformationController();
	void init(paf::Plugin *plugin);
	void onPluginStart(paf::Plugin *plugin);
	void onPluginStop(paf::Plugin *plugin);
	void term();
	void setBackgroundColor(bool dark, paf::ui::Scene *page);
	void onPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	void onPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	SceInt32 onCreateRichText(const char *elementId, paf::ui::Widget *parent);

	paf::Plugin *m_plugin;
	LegalNoticeBuilder *m_builder;
	paf::job::JobQueue *m_jobQueue;
	paf::ui::Widget *m_busyIndicator;
};

class PsMobileInfo {
public:
	static PsMobileInfo *getInstance();
	static PsMobileInfo *s_instance;
	static inline void destroyInstance()
	{
		PsMobileInfo *info = getInstance();
		if (info != NULL) {
			s_instance = NULL;
			delete info;
		}
	}

	SceInt32 refresh();
	bool isInstalled() const;
	paf::string getDisplayVersion() const;
	SceInt32 checkUpdate();

	paf::string m_version;
	paf::string m_contentId;
	paf::string m_patchTitleId;
	paf::string m_latestVersion;
	SceGameUpdateContext m_updateCtx;
};

void psmRuntimeCreateOptionButton(paf::ui::Scene *page);
void psmRuntimeCheckMemoryCard();

int mediaTransferCheckVisible(const char *elementId, bool *visible);
SceInt32 mediaTransferPostCreate(const char *elementId, paf::ui::Widget *widget);
SceInt32 mediaTransferOnPress(const char *elementId);
SceInt32 mediaTransferOnPress2(const char *elementId, const char *newValue);

SceInt32 loadParentalLevels(paf::vector<ParentalAppEntry> *outList,
			    const paf::vector<paf::string> &titleIds);
bool isAppRestrictedByParental(const paf::vector<ParentalAppEntry> *list,
			       unsigned int index);

/* Error history entry (0x1B0 = 432 bytes, matches SceErrorHistoryErrorInfo) */
struct ErrorHistoryEntry {
	SceUInt8 header[16];
	char errorCodeStr[288];
	SceUInt32 suggestedActionIds[15];
	SceUInt16 reservedAction;
	SceUInt8 suggestedActionCount;
	SceUInt8 reservedFlags;
	SceUInt32 errorCode;
	SceUInt8 tail[60];
};

SceInt32 errorHistoryInit();
void errorHistoryTerm();
ErrorHistoryEntry *errorHistoryGetEntry(int index);
ErrorHistoryEntry *errorHistoryGetSelected();
int errorHistoryCount();
int errorHistorySelect(unsigned int index);
int errorHistoryRefresh();
paf::wstring formatErrorDateTime(const SceUInt64 *tick);
paf::wstring formatRelativeTime(const SceUInt64 *tick);
paf::wstring formatNatTypeString(int natState);
paf::string truncateUtf8String(const char *s);
paf::string formatBcdSystemVersion(SceUInt32 ver);
paf::string formatSystemVersionWithBuild(const char *verStr, SceUInt32 build);
void addRegistryVersionLabel(int titleOnly);

/* NetCtl info wrapper (72 bytes, 0x81029598..0x810295f6) */
class NetCtlInfo {
public:
	explicit NetCtlInfo(int type);

	SceInt32 update();
	SceInt32 getState();

	SceUInt32 m_size;
	SceUInt8 m_data[60];
	int m_type;
	int m_pad;
};

void aboutSystemOnPageInit(const char *pageId);
void aboutSystemOnPageClose(const char *pageId);
int aboutSystemCheckVisible(const char *elementId, bool *visible);
paf::string formatMacAddress(int type);
SceInt32 aboutSystemPreCreate(const char *elementId, Element *element);
SceInt32 aboutSystemPostCreate(const char *elementId, paf::ui::Widget *widget);
void showUseSystemButtonConfirm(paf::Plugin *plugin, bool enable, paf::ui::Widget *widget);
void setDebugGestureListenerEnabled(bool enable);

class SceSettingsDeleteRuntimeJob : public paf::job::JobItem {
public:
	SceSettingsDeleteRuntimeJob()
		: paf::job::JobItem("SceSettingsDeleteRuntimeJob", NULL),
		  m_dialogId(-1),
		  m_shellMutex(NULL),
		  m_shellCond(NULL),
		  m_shellResult(-1),
		  m_confirmMutex(NULL),
		  m_confirmCond(NULL),
		  m_confirmResult(-1),
		  m_confirmMsgId("", 0)
	{
	}
	virtual ~SceSettingsDeleteRuntimeJob();

	static void onShellUtilCloseAppEvent(int result, int event, int param, void *userData);
	static void onConfirmResult(SceInt32 dialogId, SceInt32 button, void *userData);
	static SceInt32 showConfirmDialog(void *arg);
	static SceInt32 showWaitDialog(void *arg);

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

	SceInt32 m_dialogId;
	paf::thread::Mutex *m_shellMutex;
	paf::thread::Cond *m_shellCond;
	SceInt32 m_shellResult;
	paf::thread::Mutex *m_confirmMutex;
	paf::thread::Cond *m_confirmCond;
	SceInt32 m_confirmResult;
	paf::IDParam m_confirmMsgId;
};

/* Plugin entry points */
void consoleInfoPluginInit(paf::Plugin *plugin);
void consoleInfoPluginStart(paf::Plugin *plugin);
void consoleInfoPluginStop(paf::Plugin *plugin);
void consoleInfoPluginExit(paf::Plugin *plugin);

#endif /* SETTINGS_CONSOLE_INFO_PLUGIN_H */
