/*
 * safemode_app.h: shared declarations for SceSafeMode (os0:ue/safemode.self).
 */
#ifndef SAFEMODE_APP_H
#define SAFEMODE_APP_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <kernel/update_mgr.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <framework.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_button_base.h>
#include <widget/w_text.h>
#include <widget/w_busyindicator.h>
#include <widget/w_progress_bar.h>
#include <widget/w_rich_text.h>
#include <job/job.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <bXCe/bxce_internal.h>
#include <system_update/system_update_updatelistprocessor.h>
#include <system_update/system_update_mtphttpfile.h>
#include "system_update_wordprocessor.h"

namespace paf {
namespace graph {

/* Font reload parameter used by SafeMode when updating PVF fonts from sa0:. */
class TextFontParam {
public:
	TextFontParam();

	void *mem_japanese_addr;
	uint32_t mem_japanese_size;
	void *mem_latin_addr;
	uint32_t mem_latin_size;
	void *mem_hangul_addr;
	uint32_t mem_hangul_size;
	void *mem_chinese_addr;
	uint32_t mem_chinese_size;
	void *mem_arib_addr;
	uint32_t mem_arib_size;
	char *path_japanese;
	char *path_latin;
	char *path_hangul;
	char *path_chinese;
	char *path_arib;
};

int32_t SetTextFont(const TextFontParam &param);

} // namespace graph
} // namespace paf

extern "C" {

extern const unsigned char g_commonResourceRco[];
extern const unsigned char g_safemodePluginRco[];
extern const unsigned char g_latinFontOtf[];
extern const unsigned char g_japaneseFontOtf[];
extern const unsigned char g_chineseFontTtf[];
extern const unsigned char g_koreanFontOtf[];
extern const unsigned char g_symbolFontBin[];

int sceErrorGetExternalString(char *buf, SceInt32 errorCode);
int sceKernelPowerLock(int type);
int sceKernelPowerUnlock(int type);
int sceKernelPowerTick(int type);
int sceKernelDelayThread(SceUInt32 usec);
int sceNpDrmRemoveActData(SceUInt64 *accountId);
int vshSysconIsDownLoaderMode(void);
int vshKernelShutdownSystem(const void *param);
int vshAppMgrCloudDataGetMcId(int type, void *mcId);
int vshAppMgrCloudDataSetMcId(int type, const void *mcId);
int vshCtrlGetActiveControllerPort(void);

typedef struct MtpNetHost MtpNetHost;
typedef int (*MtpSpecIniCallback)(const char *buf, int len);
typedef struct MtpStatus MtpStatus;

int sceMtpInit(const void *param);
int sceMtpTerm(void);
int sceMtpStartSafeMode(int ifType, const MtpNetHost *host, MtpSpecIniCallback iniCallback,
			void *handler);
int sceMtpStopSafeMode(void);

} // extern "C"

int Bgdl_8126E1AE(char *url);

namespace safemode {

enum {
	UI_EVT_FOCUS_IN = 0x40001,
	UI_EVT_FOCUS_OUT = 0x40002,
	UI_EVT_FOCUS_SWITCH_UP = 0x40005,
	UI_EVT_FOCUS_SWITCH_DOWN = 0x40006,
	UI_EVT_FOCUS_SWITCH_LEFT = 0x40007,
	UI_EVT_FOCUS_SWITCH_RIGHT = 0x40008,
	UI_EVT_BTN_DECIDE = paf::ui::ButtonBase::CB_BTN_DECIDE
};

/* Common UI colors matching Sony's SafeMode palette. */
static inline paf::math::v4 colorFocusBlue()
{
	return paf::math::v4(0.0f, 0.42352942f, 1.0f, 1.0f);
}

static inline paf::math::v4 colorUnfocusDark()
{
	return paf::math::v4(0.10196079f, 0.10196079f, 0.10196079f, 1.0f);
}

static inline paf::math::v4 colorBlack()
{
	return paf::math::v4(0.0f, 0.0f, 0.0f, 1.0f);
}

static inline paf::math::v4 colorWhite()
{
	return paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f);
}

static inline paf::math::v4 colorDisabledGray()
{
	return paf::math::v4(0.5f, 0.5f, 0.5f, 1.0f);
}

/* Base class for every SafeMode menu/action view. */
class ViewBase {
public:
	ViewBase();
	virtual ~ViewBase();

	virtual void open() = 0;
	virtual void execute() = 0;
	virtual void cancel() = 0;

	int setContext(paf::Plugin *plugin, int enterButtonAssign);
	paf::ui::Scene *switchPage(const paf::IDParam &closePageId,
				   const paf::IDParam &openPageId,
				   bool focusWidget,
				   const paf::IDParam &focusWidgetId);

protected:
	paf::Plugin *m_plugin;
	int m_enterButtonAssign;
};

/* Error formatting and NVS boot-mode helper used by all views. */
class ErrorUtil {
public:
	ErrorUtil();
	virtual ~ErrorUtil();

	int appendErrorCode(SceInt32 errorCode, paf::wstring *text);
	int formatKnownError(paf::Plugin *plugin, SceInt32 errorCode, paf::wstring *text);
	int setBootMode(SceUInt8 mode);
	int getBootMode(SceUInt8 *mode);
};

/* Storage partition check and format helper. */
class StorageFormatHelper {
public:
	StorageFormatHelper();
	int refreshDevices();
	bool hasInternalMemory() const;
	bool hasExternalCard() const;
	int formatTarget(uint8_t target);

private:
	bool m_hasInternalMemory;
	bool m_hasExternalCard;
};

/* XML parser wrapper for update list XML and PUP EULA/feature text. */
class UpdateXmlParser {
public:
	class Listener : public WordProcessorListener {
	public:
		virtual ~Listener() {}
		virtual void onWordParsed(int kind, paf::wstring text);
	};

	UpdateXmlParser();
	virtual ~UpdateXmlParser();

	int initializeUpdateList(SystemUpdateList *list,
				 SystemUpdateRecoveryInfo *sysdata,
				 SystemUpdateRecoveryInfo *preinst,
				 SystemUpdateRecoveryInfo *preinstPatch,
				 SystemUpdateRecoveryInfo *com);
	int initializePupWord(paf::wstring *eulaOut, paf::wstring *newFeatureOut);
	int finalize();
	int parse(const char *data, int size, bool isFinal);

private:
	bXCe::Sax::Parser *m_parser;
	UpdateListReader *m_listReader;
	PupWordProcessor *m_wordProcessor;
	Listener m_listener;
};

/* MTP HTTP file reader wrapper for PC/PS3 update downloads. */
class UpdateMtpReader {
public:
	UpdateMtpReader();
	virtual ~UpdateMtpReader();

	int open(const char *url, int kind);
	int close();
	int read(void *buf, uint32_t size, bool *eof);
	int getFileSize() const;
	int abort();

private:
	int m_fileSize;
	uint32_t m_offset;
	int m_reserved;
	MtpHttpFile m_file;
};

/* Application singleton owning PAF framework lifecycle and shutdown/reboot. */
class SafeModeApp {
public:
	SafeModeApp();
	virtual ~SafeModeApp();

	void run();
	void shutdown(bool reboot);
	static SafeModeApp *getInstance();
};

/* Main menu and plugin callback coordinator. */
namespace MainView {
void openMainMenu();
void openErrorOnlyMenu();
int handleSurveillanceEvent(int eventId);
int getLanguage();
bool hasInternalMemory();
bool hasExternalCard();
bool isBootFlagClear();
void refreshExternalCardState();
bool isDolce480pButtonHeld();
void onStartUpdateFromPc(int32_t type = 0, paf::ui::Handler *self = NULL,
			 paf::ui::Event *e = NULL, void *userdata = NULL);
void onStartUpdateFromPs3(int32_t type = 0, paf::ui::Handler *self = NULL,
			  paf::ui::Event *e = NULL, void *userdata = NULL);
void onDolceSurveillanceCancel();
} // namespace MainView

/* View 1: Format Memory Card. */
class FormatMemoryCardView : public ViewBase {
public:
	FormatMemoryCardView();
	virtual ~FormatMemoryCardView();

	virtual void open();
	virtual void execute();
	virtual void cancel();

private:
	void setupButton(paf::ui::Widget *widget, uint32_t widgetId, int index, bool focused);
};

/* View 2: Rebuild Database. */
class RebuildDatabaseView : public ViewBase {
public:
	RebuildDatabaseView();
	virtual ~RebuildDatabaseView();

	virtual void open();
	virtual void execute();
	virtual void cancel();

private:
	void setupButton(paf::ui::Widget *widget, uint32_t widgetId, int index, bool focused);
	bool isDbrErrFlagSet(const char *dir, const char *filename);
};

/* View 3: Restore This System (Vita Initialize). */
class VitaInitializeView : public ViewBase {
public:
	VitaInitializeView();
	virtual ~VitaInitializeView();

	virtual void open();
	virtual void execute();
	virtual void cancel();

private:
	void setupButton(paf::ui::Widget *widget, uint32_t widgetId, int index, bool focused);
};

class DolceSurveillanceProxyJob;

/* Abstract intermediate interface for PS TV (Dolce) surveillance view. */
class DolceSurveillanceViewInterface : public ViewBase {
public:
	virtual ~DolceSurveillanceViewInterface() {}

	virtual int initialize() = 0;
	virtual int finalize() = 0;
	virtual void setEnterButtonAssign(int assign) = 0;
	virtual int openDolceSelectPage() = 0;
	virtual int startMainSurveillance() = 0;
	virtual int stopSurveillance() = 0;
	virtual int onCancelOrBack() = 0;
	virtual int closeControllerDialog() = 0;
	virtual int startUsbUpdateSurveillance() = 0;
	virtual int stopUsbUpdateSurveillance() = 0;
	virtual int pollEvent() const = 0;
	virtual void setSurveillanceEvent(int eventId) = 0;
	virtual bool isActive() const = 0;
	virtual bool isUsbUpdateWaiting() const = 0;
	virtual int getSurveillanceDialogId() const = 0;
	virtual void setSurveillanceDialogId(int dialogId) = 0;
};

/* PS TV (Dolce) USB controller/device surveillance view. */
class DolceSurveillanceView : public DolceSurveillanceViewInterface {
public:
	explicit DolceSurveillanceView(paf::Plugin *plugin);
	virtual ~DolceSurveillanceView();

	virtual void open();
	virtual void execute();
	virtual void cancel();

	virtual int initialize();
	virtual int finalize();
	virtual void setEnterButtonAssign(int assign);
	virtual int openDolceSelectPage();
	virtual int startMainSurveillance();
	virtual int stopSurveillance();
	virtual int onCancelOrBack();
	virtual int closeControllerDialog();
	virtual int startUsbUpdateSurveillance();
	virtual int stopUsbUpdateSurveillance();
	virtual int pollEvent() const;
	virtual void setSurveillanceEvent(int eventId);
	virtual bool isActive() const;
	virtual bool isUsbUpdateWaiting() const;
	virtual int getSurveillanceDialogId() const;
	virtual void setSurveillanceDialogId(int dialogId);

	paf::Plugin *getViewPlugin() const { return m_viewPlugin; }
	paf::ui::Scene *getPage() const { return m_page; }
	int isButtonDisabled(int idx) const { return m_buttonDisabled[idx]; }
	uint32_t getButtonId(int idx) const { return m_buttonIds[idx]; }
	void setActive(bool active) { m_ctrlConnected = active; }

	static DolceSurveillanceView *createInstance(paf::Plugin *plugin);
	static DolceSurveillanceView *getInstance();
	static void destroyInstance();

	static void onSurveillanceMainTick(void *userdata);

private:
	void setupButton(paf::ui::Widget *widget, uint32_t widgetId, int index, bool focused,
			 uint8_t enableMask, int maskBit);

	paf::Plugin *m_viewPlugin;
	paf::ui::Scene *m_page;
	int m_buttonDisabled[3];
	uint32_t m_buttonIds[3];
	int m_currentEvent;
	bool m_ctrlConnected;
	bool m_usbConnected;
	paf::job::JobQueue *m_jobQueue;
	paf::common::SharedPtr<DolceSurveillanceProxyJob> m_job;
	int m_state;
	int m_nextState;
	int m_dialogId;
};

/* Abstract intermediate interface for update method selection view. */
class UpdateMethodSelectViewInterface : public ViewBase {
public:
	virtual ~UpdateMethodSelectViewInterface() {}

	virtual int initialize() = 0;
	virtual int finalize() = 0;
	virtual void setEnterButtonAssign(int assign) = 0;
	virtual int openSelectPage() = 0;
};

/* Update method selection sub-view (Game Card / PC / PS3). */
class UpdateMethodSelectView : public UpdateMethodSelectViewInterface {
public:
	explicit UpdateMethodSelectView(paf::Plugin *plugin);
	virtual ~UpdateMethodSelectView();

	virtual void open();
	virtual void execute();
	virtual void cancel();

	virtual int initialize();
	virtual int finalize();
	virtual void setEnterButtonAssign(int assign);
	virtual int openSelectPage();

	paf::ui::Scene *getPage() const { return m_page; }
	int isButtonDisabled(int idx) const { return m_buttonDisabled[idx]; }
	uint32_t getButtonId(int idx) const { return m_buttonIds[idx]; }

	static UpdateMethodSelectView *createInstance(paf::Plugin *plugin);
	static UpdateMethodSelectView *getInstance();
	static void destroyInstance();

private:
	void setupButton(paf::ui::Widget *widget, uint32_t widgetId, int index, bool focused,
			 uint8_t enableMask, int maskBit);

	paf::Plugin *m_viewPlugin;
	paf::ui::Scene *m_page;
	int m_buttonDisabled[3];
	uint32_t m_buttonIds[3];
};

/* View 4: Update System Software. */
class SystemUpdateView : public ViewBase {
public:
	SystemUpdateView();
	virtual ~SystemUpdateView();

	virtual void open();
	virtual void execute();
	virtual void cancel();

	void onSelectGameCard();
	void onSelectPc(uint32_t prevPageId);
	void onSelectPs3(uint32_t prevPageId);
	void onDolceUsbConnected(int eventId);
	void onCancelFromSelect();
	void onCancelFromChecking1();
	void onConfirmChecking1();
	void onAcceptChecking1();
	void onCancelFromChecking2();
	void onDeclineEula();
	void onAcceptEula();
	void onPrevFromNewFeatures();
	void onNextFromNewFeatures();
	void onCancelFromConfirm();
	void onPrevFromConfirm();
	void onStartUpdate();
	void onDolceUsbDisconnected();

	static SystemUpdateView *getActiveView();

	void closeAndReturnToMain(uint32_t pageId, bool restoreFonts);
	void startChecking2();
	void openConfirmPage(const paf::IDParam &prevPageId);
	void openNewFeaturesPage(const paf::IDParam &prevPageId);
	void executeUpdateAndReboot();
	int checkBatteryAndPrompt(const paf::IDParam &pageId, bool checkAdapter);
	void showErrorDialog(SceInt32 errorCode, uint32_t pageId, int errStage);

private:
	void openMethodSelectPage();
	void openCheckingPage(const paf::IDParam &prevPageId, int sourceMode);
	void setupButton(paf::ui::Widget *widget, uint32_t widgetId, int index, bool focused,
			 int buttonCount);
	void setupScrollPage(paf::ui::Scene *page, int pageMode, const paf::wstring &text,
			     uint32_t richTextId, uint32_t headerTextId, float marginWidth);
	int loadUpdatedFonts();
	void clearLoadedFonts();
};

} // namespace safemode

#endif /* SAFEMODE_APP_H */
