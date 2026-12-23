/*
 * SceSettings accessibility_plugin (0x810049aa..0x8101601c CEX):
 * Accessibility settings pages: main toggles, Zoom, Closed Captions, Button Assignments.
 */
#ifndef SETTINGS_ACCESSIBILITY_PLUGIN_H
#define SETTINGS_ACCESSIBILITY_PLUGIN_H

#include <scetypes.h>
#include <plugin.h>
#include <job/job.h>
#include <thread/thread.h>
#include <widget/w_scene.h>
#include <widget/core/widget.h>
#include <std/list>
#include <std/map>
#include <std/string>
#include <ui_manager.h>
#include <element.h>
#include <data_accessor.h>

extern "C" {
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
const char *SceSystemSettingsCore_0277BC7A(void);
int *SceSystemSettingsCore_5666E5C5(void);
void _Z9lockInputPi(int *lock);
void _Z11unlockInputPi(int *lock);
}

class AccessibilityPageHandler {
public:
	explicit AccessibilityPageHandler(paf::Plugin *plugin);
	virtual ~AccessibilityPageHandler() = 0;

	virtual void onStartPageTransition(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void onPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void onPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onPreCreate(const char *elementId, Element *element);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 onPress(const char *elementId, const char *newValue, paf::ui::Widget *widget);
	virtual SceInt32 onPress2(const char *elementId, const char *newValue, paf::ui::Widget *widget);
	virtual void onCustomEvent(SceInt32 event);

	paf::Plugin *m_plugin;
};

/* System UI overlay watcher (0x81015d94..0x8101601c) */
class AccessibilityOverlayWatcher {
public:
	typedef void (*OverlayCallback)(bool overlaid);

	AccessibilityOverlayWatcher();
	~AccessibilityOverlayWatcher();

	void start(paf::ui::Widget *widget);
	void registerCallback(const paf::string &pageId, OverlayCallback cb);
	void stop();

	paf::ui::Widget *m_widget;
};

/* Background job to close all other apps before changing text/contrast settings (0x81015c50..0x81015d94) */
class CloseAppJob : public paf::job::JobItem {
public:
	typedef void (*CompleteCallback)(SceInt32 result);

	explicit CloseAppJob(CompleteCallback cb);
	virtual ~CloseAppJob();
	virtual int Run();
	virtual void Finish(int result);

	CompleteCallback m_callback;
	paf::thread::Mutex *m_mutex;
	paf::thread::Cond *m_cond;
	SceInt32 m_shellEventResult;
};

/* Main accessibility page handler (0x81015838..0x81015c50) */
class AccessibilityMainHandler : public AccessibilityPageHandler {
public:
	explicit AccessibilityMainHandler(paf::Plugin *plugin);
	virtual ~AccessibilityMainHandler();

	virtual void onPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void onPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onPress(const char *elementId, const char *newValue, paf::ui::Widget *widget);
	virtual void onCustomEvent(SceInt32 event);

	AccessibilityOverlayWatcher *m_watcher;
};

/* Zoom page handler (0x81014b44..0x810155fc) */
class ZoomHandler : public AccessibilityPageHandler {
public:
	struct GuideParam {
		paf::ui::Widget *parent;
		paf::math::v4 pos;
		paf::math::v4 size;
		paf::IDParam texCircleOk;
		paf::IDParam texCrossOk;
		paf::math::v4 movePos;
		paf::math::v4 zoomPos;
		paf::math::v4 cancelPos;
	};

	explicit ZoomHandler(paf::Plugin *plugin);
	virtual ~ZoomHandler();

	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 onPress2(const char *elementId, const char *newValue, paf::ui::Widget *widget);

	void createZoomGuide(const GuideParam &param);
};

/* Closed captioning settings handler (0x8100545c..0x8100bbd8) */
class ClosedCaptionHandler : public AccessibilityPageHandler {
public:
	struct OptionItem {
		paf::IDParam id;
		paf::wstring label;
	};

	struct ListConfig {
		paf::list<OptionItem> items;
		paf::IDParam defaultId;
		paf::wstring defaultLabel;
		int selectedValue;
		int minWidth;
	};

	explicit ClosedCaptionHandler(paf::Plugin *plugin);
	virtual ~ClosedCaptionHandler() {}

	virtual void onPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onPreCreate(const char *elementId, Element *element);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 onPress(const char *elementId, const char *newValue, paf::ui::Widget *widget);
	virtual SceInt32 onPress2(const char *elementId, const char *newValue, paf::ui::Widget *widget);
	virtual void onCustomEvent(SceInt32 event);

	void updateWindowOpacity(paf::ui::Widget *widget);
	void updateWindowColor(paf::ui::Widget *widget);
	void updateCharBgOpacity(paf::ui::Widget *widget);
	void updateCharBgColor(paf::ui::Widget *widget);
	void updateCharOpacity(paf::ui::Widget *widget);
	void updateCharEdgeColor(paf::ui::Widget *widget);
	void updateCharEdge(paf::ui::Widget *widget);
	void updateCharColor(paf::ui::Widget *widget);
	void updateCharSize(paf::ui::Widget *widget);
	void updateCharFont(paf::ui::Widget *widget);
	void setupPreviewPanel(paf::ui::Scene *page, bool animate);
	int populateListElement(const char *elementId, Element *element, ListConfig &config);
	void updateColorChip(const char *elementId, paf::ui::Widget *widget);
	void setupEdgePreview(const char *elementId, paf::ui::Widget *widget);
	void setupColorPreview(const char *elementId, paf::ui::Widget *widget);
	void updateResetButtonState(const char *elementId, paf::ui::Widget *widget);
	void updateListItemLayout(const char *elementId, paf::ui::Widget *widget);

	ListConfig m_listConfig;
	unsigned char m_enableCc;
	signed char m_fontType;
	signed char m_charSize;
	signed char m_charColor;
	unsigned char m_charEdge;
	signed char m_charEdgeColor;
	signed char m_charOpacity;
	signed char m_charBgColor;
	signed char m_charBgOpacity;
	signed char m_windowColor;
	signed char m_windowOpacity;
	float m_labelBaseX;
};

/* Button assignment handler (0x8100bbd8..0x81014b20) */
class ButtonAssignHandler : public AccessibilityPageHandler {
public:
	struct RemapEntry {
		RemapEntry()
			: glyph(0), defaultCode(0), savedCode(0), currentCode(0)
		{
		}
		RemapEntry(const paf::string &n, int g, int def)
			: name(n), glyph(g), defaultCode(def), savedCode(def), currentCode(def)
		{
		}
		paf::string name;
		int glyph;
		int defaultCode;
		int savedCode;
		int currentCode;
	};

	struct ArrowInfo {
		ArrowInfo(float w, float h, float x, float y, const paf::IDParam &tex, float fl)
		{
			width = w;
			height = h;
			posX = x;
			posY = y;
			texId = tex;
			flip = (fl != 0.0f);
		}
		float width;
		float height;
		float posX;
		float posY;
		paf::IDParam texId;
		bool flip;
	};

	struct TargetLabelInfo {
		TargetLabelInfo(float x, float y, unsigned int ax, int la)
			: posX(x), posY(y), alignX(ax), layoutAlign(la)
		{
		}
		float posX;
		float posY;
		unsigned int alignX;
		int layoutAlign;
	};

	explicit ButtonAssignHandler(paf::Plugin *plugin);
	virtual ~ButtonAssignHandler();

	virtual void onStartPageTransition(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void onPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void onPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onPreCreate(const char *elementId, Element *element);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 onPress(const char *elementId, const char *newValue, paf::ui::Widget *widget);
	virtual SceInt32 onPress2(const char *elementId, const char *newValue, paf::ui::Widget *widget);
	virtual void onCustomEvent(SceInt32 event);

	struct KeyRemapData {
		signed char data[16];
		bool operator!=(const KeyRemapData &o) const
		{
			return sce_paf_memcmp(data, o.data, sizeof(data)) != 0 ||
			       data[15] != o.data[15];
		}
	};

	KeyRemapData buildKeyRemapArray(int mode);
	int lookupKeyRemapByte(const paf::string &name, const unsigned char data[16]);
	void updateNaviButtons();
	void populateButtonOptions(Element *element);
	void populateStickOptions(Element *element);
	void setupRemapRowWidget(paf::ui::Widget *widget, const paf::string &key,
				 wchar_t leftGlyph, wchar_t rightGlyph,
				 SceInt32 unusedArg, bool changed);
	void resetAllRemaps();
	void addLabelWidget(const TargetLabelInfo *info, const wchar_t *text, paf::ui::Widget *parent);
	void addArrowWidget(const ArrowInfo *info, paf::ui::Widget *parent);
	void buildControllerDiagram(paf::ui::Widget *parent);

	AccessibilityOverlayWatcher *m_watcher;
	paf::map<paf::string, RemapEntry *> m_remapValues;
	int m_currentStickSwap;
	int m_savedStickSwap;
	paf::map<paf::string, ArrowInfo *> m_ds4Buttons;
	paf::map<paf::string, ArrowInfo *> m_ds3Buttons;
	paf::map<paf::string, ArrowInfo *> m_vitaButtons;
	paf::map<paf::string, TargetLabelInfo *> m_ds4Targets;
	paf::map<paf::string, TargetLabelInfo *> m_ds3Targets;
	paf::map<paf::string, TargetLabelInfo *> m_vitaTargets;
};

void accessibilityPluginInit(paf::Plugin *plugin);
void accessibilityPluginExit(paf::Plugin *plugin);

#endif /* SETTINGS_ACCESSIBILITY_PLUGIN_H */
