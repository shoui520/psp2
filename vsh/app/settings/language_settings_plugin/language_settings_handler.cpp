#include "language_settings_handler.h"
#include "term_edit.h"
#include "term_list.h"
#include <std/stdlib.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/string>
#include <kernel/processmgr.h>
#include <appmgr.h>
#include <power.h>
#include <shell_util.h>
#include <ime/ime.h>
#include <plugin.h>
#include <framework.h>
#include <job/job.h>
#include <thread/thread.h>
#include <common/shared_ptr.h>
#include <system/system.h>
#include <widget/w_file_list.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <widget/w_button.h>
#include <ui_manager.h>
#include <data_accessor.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

extern "C" {
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
SceInt32 *SceSystemSettingsCore_5666E5C5(void);
int sceRegMgrSrvGetRegion(void);
int scePowerCancelRequest(void);
int sceAppMgrDestroyOtherApp(void);
}

#define RCO_ID_MSG_WAIT				0x632B6733u
#define RCO_ID_COMMON_CHECK_MARK		0x7897906Du
#define RCO_ID_MENUITEM_TRIANGLE		0xDD31503Bu
#define RCO_ID_MENUITEM_TITLE			0x2FBCDEAEu
#define RCO_ID_MSG_CLOSE_APPS_FOR_LANG		0xD9C87BDDu
#define RCO_ID_MSG_ERROR_OCCURRED		0xC51AA4A4u
#define RCO_ID_MSG_OK				0x805BECA6u
#define RCO_ID_MSG_CANCEL_VB			0xADCD9ADFu
#define RCO_ID_MSG_DELETE			0xF1811D32u
#define RCO_ID_MSG_SELECT_ALL			0x969EBB29u
#define RCO_ID_SOUND_BUTTON_ENTER		0x20413274u
#define RCO_ID_SOUND_BUTTON_CANCEL		0xC17D7980u

#define SETTINGS_ERROR_HANDLED			((int)0x8010084C)

namespace {

struct SystemLangEntry {
	int xmlVal;
	int regVal;
	int pafLocale;
};

static const SystemLangEntry s_systemLangTable[20] = {
	{  0, 14, 14 },
	{  1,  4,  4 },
	{  2,  1,  1 },
	{  3,  3,  3 },
	{  4,  2,  2 },
	{  5,  5,  5 },
	{  6,  6,  6 },
	{  7, 15, 15 },
	{  8, 16, 16 },
	{  9,  7,  7 },
	{ 10,  8,  8 },
	{ 11, 12, 12 },
	{ 12, 13, 13 },
	{ 13,  0,  0 },
	{ 14,  9,  9 },
	{ 15, 11, 11 },
	{ 16, 10, 10 },
	{ 17, 17, 17 },
	{ 18, 18, 18 },
	{ 19, 19, 19 },
};

struct InputLangEntry {
	int langId;
	const char *suffix;
	const char *titleKey;
	SceUInt32 supportedLang;
	SceUInt64 imeLang;
	int defaultMask;
	int currentMask;
};

static InputLangEntry s_inputLangTable[21] = {
	{  1, "dk",    "msg_language_dk",           0x00000001u, 0x0000000000000001ULL, 1, 0 },
	{  2, "de",    "msg_language_de",           0x00000002u, 0x0000000000000002ULL, 1, 0 },
	{  3, "en_uk", "msg_language_en_uk",        0x20000000u, 0x0000000000040000ULL, 1, 0 },
	{  4, "en_us", "msg_language_en_us",        0x00000004u, 0x0000000000000004ULL, 1, 0 },
	{  5, "es",    "msg_language_es",           0x00000008u, 0x0000000000000008ULL, 1, 0 },
	{  6, "fr",    "msg_language_fr",           0x00000010u, 0x0000000000000010ULL, 1, 0 },
	{  7, "it",    "msg_language_it",           0x00000020u, 0x0000000000000020ULL, 1, 0 },
	{  8, "nl",    "msg_language_nl",           0x00000040u, 0x0000000000000040ULL, 1, 0 },
	{  9, "no",    "msg_language_no",           0x00000080u, 0x0000000000000080ULL, 1, 0 },
	{ 10, "pl",    "msg_language_pl",           0x00000100u, 0x0000000000000100ULL, 1, 0 },
	{ 20, "pt_br", "msg_language_pt_br",        0x00020000u, 0x0000000000020000ULL, 1, 0 },
	{ 11, "pt",    "msg_language_pt_pt",        0x00000200u, 0x0000000000000200ULL, 1, 0 },
	{ 12, "ru",    "msg_language_ru",           0x00000400u, 0x0000000000000400ULL, 1, 0 },
	{ 13, "fi",    "msg_language_fi",           0x00000800u, 0x0000000000000800ULL, 1, 0 },
	{ 14, "se",    "msg_language_se",           0x00001000u, 0x0000000000001000ULL, 1, 0 },
	{ 21, "tr",    "msg_language_tr",           0x00040000u, 0x0000000000080000ULL, 1, 0 },
	{ 15, "jp",    "msg_language_jp",           0x00002000u, 0x0000000000002000ULL, 3, 0 },
	{ 16, "kr",    "msg_language_kr",           0x00004000u, 0x0000000000004000ULL, 1, 0 },
	{ 17, "cn_s",  "msg_language_cn_s",         0x00008000u, 0x0000000000008000ULL, 1, 0 },
	{ 18, "cn_tt", "msg_language_cn_t_taiwan",  0x40000000u, 0x0000010000000000ULL, 2, 0 },
	{ 19, "cn_th", "msg_language_cn_t_hongkong",0x80000000u, 0x0000020000000000ULL, 1, 0 },
};

struct SystemLangStrEntry {
	const char *strVal;
	int xmlVal;
	int inputLangId;
};

static const SystemLangStrEntry s_systemLangStrTable[20] = {
	{ "0",   0,  1 },
	{ "1",   1,  2 },
	{ "2",   2,  4 },
	{ "3",   3,  5 },
	{ "4",   4,  6 },
	{ "5",   5,  7 },
	{ "6",   6,  8 },
	{ "7",   7,  9 },
	{ "8",   8, 10 },
	{ "9",   9, 11 },
	{ "10", 10, 12 },
	{ "11", 11, 13 },
	{ "12", 12, 14 },
	{ "13", 13, 15 },
	{ "14", 14, 16 },
	{ "15", 15, 17 },
	{ "16", 16,  0 },
	{ "17", 17, 20 },
	{ "18", 18,  3 },
	{ "19", 19, 21 },
};

static paf::job::JobItem *s_toolInitJob = NULL;
static int s_cachedSystemLang = -1;
static bool s_waitTimerExpired = true;
static bool s_waitCloseRequested = true;
static int s_waitDialogId = -1;
static void (*s_waitCloseCallback)(void *) = NULL;
static void *s_waitCloseUserData = NULL;
static int s_currentInputLangId = 0;
static int s_autoCapsValue = 0;
static int s_predictiveTextValue = 0;

/* ---- System & Input Language Helpers ---- */

int xmlValToPafLocale(int xmlVal)
{
	for (int i = 0; i < 20; ++i) {
		if (s_systemLangTable[i].xmlVal == xmlVal)
			return s_systemLangTable[i].pafLocale;
	}
	return 1;
}

int applyPafLocale(int locale)
{
	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	if (plugin->m_locale == locale)
		return 0;
	paf::Plugin::SetLocaleAll((Locale)locale);
	paf::Framework::Instance()->SetLocale((Locale)locale);
	return 1;
}

int getRegionCode()
{
	return sceRegMgrSrvGetRegion();
}

int getSystemLanguage(int *outXmlVal)
{
	if (s_cachedSystemLang != -1) {
		*outXmlVal = s_cachedSystemLang;
		return 0;
	}

	char key[256];
	sce_paf_memset(key, 0, sizeof(key));
	sce_paf_snprintf(key, sizeof(key), "%s/%s", "/CONFIG/SYSTEM", "language");
	int regVal = 0;
	int ret = SceSystemSettingsCore_51A8F9FA()->getInt(key, &regVal);

	int xmlVal = 2;
	*outXmlVal = 2;
	for (int i = 0; i < 20; ++i) {
		if (s_systemLangTable[i].regVal == regVal) {
			xmlVal = s_systemLangTable[i].xmlVal;
			*outXmlVal = xmlVal;
			break;
		}
	}
	s_cachedSystemLang = xmlVal;
	return ret;
}

int setSystemLanguage(int xmlVal)
{
	int regVal = 1;
	for (int i = 0; i < 20; ++i) {
		if (s_systemLangTable[i].xmlVal == xmlVal) {
			regVal = s_systemLangTable[i].regVal;
			break;
		}
	}

	char key[256];
	sce_paf_memset(key, 0, sizeof(key));
	sce_paf_snprintf(key, sizeof(key), "%s/%s", "/CONFIG/SYSTEM", "language");
	int ret = SceSystemSettingsCore_51A8F9FA()->setInt(key, regVal);
	if (ret == 0)
		s_cachedSystemLang = xmlVal;
	return ret;
}

bool isSystemLanguageChanged(int xmlVal)
{
	return s_cachedSystemLang != xmlVal;
}

void setElementBoolValue(Element *element, bool val)
{
	SceAppSettings_736A13B1(element, val ? "1" : "0");
}

bool parseBoolStr(const char *str)
{
	return sce_paf_strcmp(str, "0") != 0;
}

int suffixToInputLangId(const char *suffix)
{
	for (int i = 0; i < 21; ++i) {
		if (sce_paf_strcmp(s_inputLangTable[i].suffix, suffix) == 0)
			return s_inputLangTable[i].langId;
	}
	return 1;
}

const char *inputLangIdToSuffix(int langId)
{
	for (int i = 0; i < 21; ++i) {
		if (s_inputLangTable[i].langId == langId)
			return s_inputLangTable[i].suffix;
	}
	return s_inputLangTable[0].suffix;
}

const char *inputLangIdToTitleKey(int langId)
{
	for (int i = 0; i < 21; ++i) {
		if (s_inputLangTable[i].langId == langId)
			return s_inputLangTable[i].titleKey;
	}
	return s_inputLangTable[0].titleKey;
}

int inputLangIdToDefaultMask(int langId)
{
	for (int i = 0; i < 21; ++i) {
		if (s_inputLangTable[i].langId == langId)
			return s_inputLangTable[i].defaultMask;
	}
	return s_inputLangTable[0].defaultMask;
}

int enableInputLangMask(int langId, int mask)
{
	int idx = 0;
	for (int i = 0; i < 21; ++i) {
		if (s_inputLangTable[i].langId == langId) {
			idx = i;
			break;
		}
	}
	int newMask = s_inputLangTable[idx].currentMask | mask;
	int ret = sceImeConfigSet(s_inputLangTable[idx].imeLang, 1, newMask);
	if (ret == 0)
		s_inputLangTable[idx].currentMask = newMask;
	return ret;
}

int isInputLangMaskSet(int langId, int mask, bool *outEnabled)
{
	int idx = 0;
	for (int i = 0; i < 21; ++i) {
		if (s_inputLangTable[i].langId == langId) {
			idx = i;
			break;
		}
	}
	*outEnabled = (s_inputLangTable[idx].currentMask & mask) != 0;
	return 0;
}

int toggleInputLangMask(int langId, int mask)
{
	int idx = 0;
	for (int i = 0; i < 21; ++i) {
		if (s_inputLangTable[i].langId == langId) {
			idx = i;
			break;
		}
	}
	int newMask = s_inputLangTable[idx].currentMask ^ mask;
	int ret = sceImeConfigSet(s_inputLangTable[idx].imeLang, 1, newMask);
	if (ret == 0)
		s_inputLangTable[idx].currentMask = newMask;
	return ret;
}

int countEnabledInputLangs()
{
	int count = 0;
	for (int i = 0; i < 21; ++i) {
		int id = s_inputLangTable[i].langId;
		int cur = s_inputLangTable[i].currentMask;
		if (id == 15) {
			if ((cur & 3) != 0)
				++count;
		} else if (id == 18) {
			if ((cur & 7) != 0)
				++count;
		} else {
			if ((cur & s_inputLangTable[i].defaultMask) != 0)
				++count;
		}
	}
	return count;
}

int setAutoCaps(bool enable)
{
	int val = enable ? 1 : 0;
	int ret = sceImeConfigSet(0, 2, val);
	if (ret == 0)
		s_autoCapsValue = val;
	return ret;
}

int getAutoCaps(bool *outEnable)
{
	*outEnable = (s_autoCapsValue == 1);
	return 0;
}

int setPredictiveText(bool enable)
{
	int val = enable ? 1 : 0;
	int ret = sceImeConfigSet(0, 3, val);
	if (ret == 0)
		s_predictiveTextValue = val;
	return ret;
}

int getPredictiveText(bool *outEnable)
{
	*outEnable = (s_predictiveTextValue == 1);
	return 0;
}

int onWaitTimerCallback(SceInt32 dialogId, void *userData)
{
	(void)userData;
	SceCommonGuiDialog_47BEE7F8(dialogId);
	s_waitTimerExpired = true;
	if (s_waitDialogId >= 0 && s_waitCloseRequested) {
		SceCommonGuiDialog_BC311DC0(s_waitDialogId);
		s_waitDialogId = -1;
		if (s_waitCloseCallback != NULL)
			s_waitCloseCallback(s_waitCloseUserData);
		s_waitCloseCallback = NULL;
	}
	return 0;
}

class LanguageSettingsToolInitJob : public paf::job::JobItem {
public:
	LanguageSettingsToolInitJob()
		: paf::job::JobItem("LanguageSettingsToolInitJob", NULL)
	{
	}

	virtual ~LanguageSettingsToolInitJob() {}

	virtual int Run()
	{
		if (IsCanceled())
			return 0;

		int val = 0;
		int ret = sceImeConfigGet(0, 2, &val);
		if (ret != 0)
			return ret;
		s_autoCapsValue = val;

		int langErr = 0;
		for (int i = 0; i < 21; ++i) {
			int cur = 0;
			int r = sceImeConfigGet(s_inputLangTable[i].imeLang, 1, &cur);
			if (r != 0) {
				langErr = r;
				cur = 0;
			}
			s_inputLangTable[i].currentMask = cur;
		}
		if (langErr != 0)
			return langErr;

		int predVal = 0;
		ret = sceImeConfigGet(0, 3, &predVal);
		if (ret == 0)
			s_predictiveTextValue = predVal;
		return ret;
	}

	virtual void Finish(int result)
	{
		(void)result;
		if (!IsCanceled())
			s_toolInitJob = NULL;
	}
};

void startToolInitJob()
{
	s_cachedSystemLang = -1;
	if (s_toolInitJob == NULL) {
		s_toolInitJob = new LanguageSettingsToolInitJob();
		paf::common::SharedPtr<paf::job::JobItem> sp(s_toolInitJob);
		paf::job::JobQueue::default_queue->Enqueue(sp);
	}
}

void cancelToolInitJob()
{
	if (s_toolInitJob != NULL) {
		s_toolInitJob->Cancel();
		s_toolInitJob = NULL;
	}
}

/* ---- Auto Caps / Predictive Text Handlers ---- */

int onCheckVisibleAutoCaps(int *outErr, const char *id, bool *outVisible)
{
	*outErr = 0;
	*outVisible = true;
	return (sce_paf_strcmp(id, "auto_caps") == 0 ||
		sce_paf_strcmp(id, "predictive_text") == 0) ? 1 : 0;
}

int onPreCreateAutoCaps(int *outErr, const char *id, Element *element)
{
	*outErr = 0;
	if (sce_paf_strcmp(id, "auto_caps") == 0) {
		bool val = false;
		getAutoCaps(&val);
		setElementBoolValue(element, val);
		return 1;
	}
	if (sce_paf_strcmp(id, "predictive_text") == 0) {
		bool val = false;
		getPredictiveText(&val);
		setElementBoolValue(element, val);
		return 1;
	}
	return 0;
}

int onPressAutoCaps(int *outErr, const char *id, const char *value, void *userData)
{
	(void)userData;
	*outErr = 0;
	if (sce_paf_strcmp(id, "auto_caps") == 0) {
		setAutoCaps(parseBoolStr(value));
		return 1;
	}
	if (sce_paf_strcmp(id, "predictive_text") == 0) {
		setPredictiveText(parseBoolStr(value));
		return 1;
	}
	return 0;
}

/* ---- Input Language List Handlers ---- */

int getCurrentInputLangId()
{
	return s_currentInputLangId;
}

void setCurrentInputLangId(int langId)
{
	s_currentInputLangId = langId;
}

void showCheckMarkOnItem(paf::ui::Widget *item)
{
	paf::ui::Widget *iconChild = item->FindChild(paf::IDParam("menuitem_icon"), 0);
	if (iconChild == NULL)
		return;
	if (!iconChild->IsInherit(paf::ui::Plane::TypeName()))
		return;
	paf::ui::Plane *icon = (paf::ui::Plane *)item->FindChild(paf::IDParam("menuitem_icon"), 0);
	if (icon == NULL)
		return;

	paf::math::v4 pos = icon->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	pos.set_x(-38.0f);
	pos.set_w(0.0f);
	icon->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	paf::intrusive_ptr<paf::graph::Surface> tex =
		plugin->GetTexture(paf::IDParam(RCO_ID_COMMON_CHECK_MARK));
	icon->SetTexture(tex, 0, 0);
	icon->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	icon->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);
}

int onStartPageTransitionInputLang(const char *pageId, int transitionType, paf::ui::Widget *page)
{
	if (sce_paf_strcmp(pageId, "input_lang") != 0)
		return 0;

	if (transitionType == 1) {
		int langId = getCurrentInputLangId();
		char elemId[32];
		sce_paf_memset(elemId, 0, sizeof(elemId));
		sce_paf_snprintf(elemId, sizeof(elemId), "input_lang_%s", inputLangIdToSuffix(langId));

		paf::ui::Widget *item = page->FindChild(paf::IDParam(elemId), 0);
		if (item != NULL) {
			bool enabled = false;
			int mask = 7;
			if (langId != 18)
				mask = (langId == 15) ? 3 : inputLangIdToDefaultMask(langId);
			isInputLangMaskSet(langId, mask, &enabled);
			if (enabled) {
				showCheckMarkOnItem(item);
			} else {
				paf::ui::Widget *iconChild = item->FindChild(paf::IDParam("menuitem_icon"), 0);
				if (iconChild != NULL && iconChild->IsInherit(paf::ui::Plane::TypeName())) {
					paf::ui::Plane *icon =
						(paf::ui::Plane *)item->FindChild(paf::IDParam("menuitem_icon"), 0);
					if (icon != NULL) {
						paf::intrusive_ptr<paf::graph::Surface> emptyTex;
						icon->SetTexture(emptyTex, 0, 0);
						icon->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
					}
				}
			}
		}
	}
	return 1;
}

int onCheckVisibleInputLang(int *outErr, const char *id, bool *outVisible)
{
	(void)id;
	*outErr = 0;
	*outVisible = true;
	return 0;
}

int onPostCreateInputLang(int *outErr, const char *id, paf::ui::Widget *widget)
{
	*outErr = 0;
	if (sce_paf_strncmp(id, "input_lang_", 11) != 0)
		return 0;

	bool enabled = false;
	int langId;
	int mask;
	if (sce_paf_strcmp(id, "input_lang_cn_tt") == 0) {
		langId = 18;
		mask = 7;
	} else if (sce_paf_strcmp(id, "input_lang_jp") == 0) {
		langId = 15;
		mask = 3;
	} else {
		langId = suffixToInputLangId(id + 11);
		mask = inputLangIdToDefaultMask(langId);
	}
	*outErr = isInputLangMaskSet(langId, mask, &enabled);
	if (enabled)
		showCheckMarkOnItem(widget);

	paf::ui::Widget *tri = widget->FindChild(paf::IDParam(RCO_ID_MENUITEM_TRIANGLE), 0);
	if (tri != NULL) {
		tri->Show(NULL, NULL, 0.0f);
		paf::ui::Widget *title = widget->FindChild(paf::IDParam(RCO_ID_MENUITEM_TITLE), 0);
		if (title != NULL) {
			paf::math::v4 titleSize = *title->GetSize(0);
			paf::math::v4 triSize = *tri->GetSize(0);
			titleSize.set_x(titleSize.extract_x() - triSize.extract_x());
			title->SetSize(titleSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		}
	}
	return 1;
}

int onPressInputLang(int *outErr, const char *id, const char *value, void *userData)
{
	(void)value;
	(void)userData;
	*outErr = 0;
	if (sce_paf_strncmp(id, "input_lang_", 11) != 0)
		return 0;
	setCurrentInputLangId(suffixToInputLangId(id + 11));
	return 1;
}

/* ---- Input Keyboard Subpage Handlers ---- */

int onStartPageTransitionInputGeneral(const char *pageId, int transitionType, paf::ui::Widget *page)
{
	if (sce_paf_strcmp(pageId, "language_settings_input_general") != 0 || transitionType != 0)
		return 0;

	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	paf::ui::Widget *titleWidget = page->FindChild(paf::IDParam("main_page_title_text"), 0);
	if (titleWidget == NULL)
		return 0;

	if (titleWidget->IsInherit(paf::ui::Text::TypeName())) {
		const char *titleKey = inputLangIdToTitleKey(s_currentInputLangId);
		paf::wstring titleStr(plugin->GetString(paf::IDParam(titleKey)));
		((paf::ui::Text *)titleWidget)->SetString(titleStr);
	}
	return 1;
}

int onCheckVisibleTermList(int *outErr, const char *id, bool *outVisible)
{
	*outErr = 0;
	*outVisible = true;
	if (sce_paf_strcmp(id, "term_list_page") != 0)
		return 0;
	if (s_currentInputLangId == 17 || s_currentInputLangId == 19)
		*outVisible = false;
	return 1;
}

int onPreCreateInputKeyboard(int *outErr, const char *id, Element *element)
{
	*outErr = 0;
	if (sce_paf_strcmp(id, "input_tt_pinyin") == 0) {
		bool enabled = false;
		*outErr = isInputLangMaskSet(s_currentInputLangId, 1, &enabled);
		setElementBoolValue(element, enabled);
		return 1;
	}
	if (sce_paf_strcmp(id, "input_tt_zhuyin") == 0) {
		bool enabled = false;
		*outErr = isInputLangMaskSet(s_currentInputLangId, 2, &enabled);
		setElementBoolValue(element, enabled);
		return 1;
	}
	if (sce_paf_strcmp(id, "input_tt_cangjie") == 0) {
		bool enabled = false;
		*outErr = isInputLangMaskSet(s_currentInputLangId, 4, &enabled);
		setElementBoolValue(element, enabled);
		return 1;
	}
	if (sce_paf_strcmp(id, "input_jp_standard") == 0) {
		bool enabled = false;
		*outErr = isInputLangMaskSet(s_currentInputLangId, 1, &enabled);
		setElementBoolValue(element, enabled);
		return 1;
	}
	if (sce_paf_strcmp(id, "input_jp_gojuon") == 0) {
		bool enabled = false;
		*outErr = isInputLangMaskSet(s_currentInputLangId, 2, &enabled);
		setElementBoolValue(element, enabled);
		return 1;
	}
	if (sce_paf_strcmp(id, "input_keyboard") == 0) {
		bool enabled = false;
		int mask = inputLangIdToDefaultMask(s_currentInputLangId);
		*outErr = isInputLangMaskSet(s_currentInputLangId, mask, &enabled);
		setElementBoolValue(element, enabled);
		if (s_currentInputLangId == 19 || s_currentInputLangId == 17)
			SceAppSettings_5FD4997E(element, "title", "msg_pinyin");
		else
			SceAppSettings_5FD4997E(element, "title", inputLangIdToTitleKey(s_currentInputLangId));
		return 1;
	}
	return 0;
}

int updateTaiwanKeyboardConstraints()
{
	if (countEnabledInputLangs() < 2) {
		bool pinyin = false, zhuyin = false, cangjie = false;
		isInputLangMaskSet(18, 1, &pinyin);
		isInputLangMaskSet(18, 2, &zhuyin);
		isInputLangMaskSet(18, 4, &cangjie);
		int enabledCount = (pinyin ? 1 : 0) + (zhuyin ? 1 : 0) + (cangjie ? 1 : 0);
		if (enabledCount >= 2) {
			if (pinyin)
				UIManager::enableElement("input_tt_pinyin");
			if (zhuyin)
				UIManager::enableElement("input_tt_zhuyin");
			if (cangjie)
				UIManager::enableElement("input_tt_cangjie");
		} else if (pinyin) {
			UIManager::disableElement("input_tt_pinyin");
		} else if (zhuyin) {
			UIManager::disableElement("input_tt_zhuyin");
		} else if (cangjie) {
			UIManager::disableElement("input_tt_cangjie");
		}
	}
	return 0;
}

int onPostCreateInputKeyboard(int *outErr, const char *id, paf::ui::Widget *widget)
{
	(void)widget;
	*outErr = 0;
	if (sce_paf_strcmp(id, "input_tt_cangjie") == 0) {
		*outErr = updateTaiwanKeyboardConstraints();
		return 1;
	}
	if (sce_paf_strcmp(id, "input_jp_gojuon") == 0) {
		if (countEnabledInputLangs() < 2) {
			bool stdKb = false, gojuon = false;
			isInputLangMaskSet(15, 1, &stdKb);
			isInputLangMaskSet(15, 2, &gojuon);
			int enabledCount = (stdKb ? 1 : 0) + (gojuon ? 1 : 0);
			if (enabledCount >= 2) {
				if (stdKb)
					UIManager::enableElement("input_jp_standard");
				if (gojuon)
					UIManager::enableElement("input_jp_gojuon");
			} else if (stdKb) {
				UIManager::disableElement("input_jp_standard");
			} else if (gojuon) {
				UIManager::disableElement("input_jp_gojuon");
			}
		}
		*outErr = 0;
		return 1;
	}
	if (sce_paf_strcmp(id, "input_keyboard") == 0) {
		bool enabled = false;
		int mask = inputLangIdToDefaultMask(s_currentInputLangId);
		*outErr = isInputLangMaskSet(s_currentInputLangId, mask, &enabled);
		if (enabled && countEnabledInputLangs() < 2)
			UIManager::disableElement(id);
		return 1;
	}
	return 0;
}

int onPressInputKeyboard(int *outErr, const char *id, const char *value, void *userData)
{
	(void)userData;
	*outErr = 0;
	if (sce_paf_strcmp(id, "input_tt_pinyin") == 0) {
		*outErr = parseBoolStr(value) ? enableInputLangMask(s_currentInputLangId, 1)
					      : toggleInputLangMask(s_currentInputLangId, 1);
		updateTaiwanKeyboardConstraints();
		return 1;
	}
	if (sce_paf_strcmp(id, "input_tt_zhuyin") == 0) {
		*outErr = parseBoolStr(value) ? enableInputLangMask(s_currentInputLangId, 2)
					      : toggleInputLangMask(s_currentInputLangId, 2);
		updateTaiwanKeyboardConstraints();
		return 1;
	}
	if (sce_paf_strcmp(id, "input_tt_cangjie") == 0) {
		*outErr = parseBoolStr(value) ? enableInputLangMask(s_currentInputLangId, 4)
					      : toggleInputLangMask(s_currentInputLangId, 4);
		updateTaiwanKeyboardConstraints();
		return 1;
	}
	if (sce_paf_strcmp(id, "input_jp_standard") == 0) {
		*outErr = parseBoolStr(value) ? enableInputLangMask(s_currentInputLangId, 1)
					      : toggleInputLangMask(s_currentInputLangId, 1);
		if (countEnabledInputLangs() < 2) {
			bool stdKb = false, gojuon = false;
			isInputLangMaskSet(15, 1, &stdKb);
			isInputLangMaskSet(15, 2, &gojuon);
			if (stdKb && gojuon) {
				UIManager::enableElement("input_jp_standard");
				UIManager::enableElement("input_jp_gojuon");
			} else if (stdKb) {
				UIManager::disableElement("input_jp_standard");
			} else if (gojuon) {
				UIManager::disableElement("input_jp_gojuon");
			}
		}
		return 1;
	}
	if (sce_paf_strcmp(id, "input_jp_gojuon") == 0) {
		*outErr = parseBoolStr(value) ? enableInputLangMask(s_currentInputLangId, 2)
					      : toggleInputLangMask(s_currentInputLangId, 2);
		if (countEnabledInputLangs() < 2) {
			bool stdKb = false, gojuon = false;
			isInputLangMaskSet(15, 1, &stdKb);
			isInputLangMaskSet(15, 2, &gojuon);
			if (stdKb && gojuon) {
				UIManager::enableElement("input_jp_standard");
				UIManager::enableElement("input_jp_gojuon");
			} else if (stdKb) {
				UIManager::disableElement("input_jp_standard");
			} else if (gojuon) {
				UIManager::disableElement("input_jp_gojuon");
			}
		}
		return 1;
	}
	if (sce_paf_strcmp(id, "input_keyboard") == 0) {
		int mask = inputLangIdToDefaultMask(s_currentInputLangId);
		*outErr = parseBoolStr(value) ? enableInputLangMask(s_currentInputLangId, mask)
					      : toggleInputLangMask(s_currentInputLangId, mask);
		return 1;
	}
	return 0;
}

/* ---- System Language Change Job & Handlers ---- */

void onChangeLangPhase0Finished(int xmlVal, int result);

class ChangeLanguageJob : public paf::job::JobItem {
public:
	ChangeLanguageJob(int phase, int xmlVal)
		: paf::job::JobItem("LanguageSettingsChangeLang", NULL),
		  m_phase(phase),
		  m_xmlVal(xmlVal),
		  m_shellUtilResult(0),
		  m_mutex(NULL),
		  m_cond(NULL)
	{
		m_mutex = new paf::thread::Mutex("SceLanguageSettingsWaitShellUtil", 0);
		m_cond = new paf::thread::Cond(*m_mutex, "SceLanguageSettingsWaitShellUtil", 0);
	}

	virtual ~ChangeLanguageJob()
	{
		if (m_cond != NULL)
			delete m_cond;
		if (m_mutex != NULL)
			delete m_mutex;
	}

	static void shellUtilEventHandler(int result, int eventType,
					  int eventParam, void *userData)
	{
		(void)eventParam;
		if (eventType == 4 || eventType == 1) {
			ChangeLanguageJob *self = (ChangeLanguageJob *)userData;
			self->m_shellUtilResult = result;
			self->m_cond->NotifyAll();
		}
	}

	virtual int Run()
	{
		if (IsCanceled())
			return 0;

		if (m_phase == 0) {
			sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
			m_mutex->Lock();
			sceShellUtilRegisterEventHandler(shellUtilEventHandler, this);
			sceShellUtilLock(5);
			m_cond->Wait(0);
			sceShellUtilRegisterEventHandler(NULL, NULL);
			m_mutex->Unlock();

			if (m_shellUtilResult != 0) {
				scePowerCancelRequest();
				sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
				return m_shellUtilResult;
			}
			setSystemLanguage(m_xmlVal);
		} else if (m_phase == 1) {
			sceAppMgrDestroyOtherApp();
			int inputLangId = 0;
			if (m_xmlVal == 16) {
				inputLangId = (getRegionCode() == 7) ? 19 : 18;
			} else {
				for (int i = 0; i < 20; ++i) {
					if (s_systemLangStrTable[i].xmlVal == m_xmlVal) {
						inputLangId = s_systemLangStrTable[i].inputLangId;
						break;
					}
				}
			}
			int mask = inputLangIdToDefaultMask(inputLangId);
			enableInputLangMask(inputLangId, mask);

			m_mutex->Lock();
			sceShellUtilRegisterEventHandler(shellUtilEventHandler, this);
			SceShellUtil_040997D6(xmlValToPafLocale(m_xmlVal));
			m_cond->Wait(0);
			sceShellUtilRegisterEventHandler(NULL, NULL);
			m_mutex->Unlock();

			sceShellUtilUnlock(5);
			scePowerCancelRequest();
			sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
		}
		return 0;
	}

	virtual void Finish(int result)
	{
		if (m_phase == 0)
			onChangeLangPhase0Finished(m_xmlVal, result);
		else if (m_phase == 1)
			languageSettingsCloseWaitDialog();
	}

private:
	int m_phase;
	int m_xmlVal;
	int m_shellUtilResult;
	paf::thread::Mutex *m_mutex;
	paf::thread::Cond *m_cond;
};

void startChangeLangPhase0(int xmlVal)
{
	lockInput(SceSystemSettingsCore_5666E5C5());
	paf::common::SharedPtr<paf::job::JobItem> sp(new ChangeLanguageJob(0, xmlVal));
	paf::job::JobQueue::default_queue->Enqueue(sp);
}

void startChangeLangPhase1(int xmlVal)
{
	applyPafLocale(xmlValToPafLocale(xmlVal));
	languageSettingsShowWaitDialog(NULL, NULL, 2000.0f);
	UIManager::reloadPage2(false);
	paf::common::SharedPtr<paf::job::JobItem> sp(new ChangeLanguageJob(1, xmlVal));
	paf::job::JobQueue::default_queue->Enqueue(sp);
}

void onChangeLangPhase0Finished(int xmlVal, int result)
{
	if (result != 0) {
		CommonGuiMessageDialogParam param(result);
		param.messageId = RCO_ID_MSG_ERROR_OCCURRED;
		SceCommonGuiDialog_20B141F1(&param);
	} else {
		startChangeLangPhase1(xmlVal);
	}
	unlockInput(SceSystemSettingsCore_5666E5C5());
}

void onChangeLangConfirmDialog(int dialogId, int result, void *userData)
{
	if (dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(dialogId);
	if (result == 4)
		startChangeLangPhase0((int)userData);
}

void showChangeLangConfirmDialog(int xmlVal)
{
	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	paf::wstring msg(plugin->GetString(paf::IDParam(RCO_ID_MSG_CLOSE_APPS_FOR_LANG)));
	paf::wstring title;
	SceCommonGuiDialog_6CE14F66(plugin, title, msg,
				    &SceCommonGuiDialog_6CD802FC,
				    onChangeLangConfirmDialog, (void *)xmlVal);
}

int onPreCreateSystemLang(int *outErr, const char *id, Element *element)
{
	*outErr = 0;
	if (sce_paf_strcmp(id, "system_lang") != 0)
		return 0;

	int xmlVal = 0;
	int ret = getSystemLanguage(&xmlVal);
	*outErr = ret;
	if (ret != 0)
		return 1;

	const char *strVal = s_systemLangStrTable[0].strVal;
	for (int i = 0; i < 20; ++i) {
		if (s_systemLangStrTable[i].xmlVal == xmlVal) {
			strVal = s_systemLangStrTable[i].strVal;
			break;
		}
	}
	SceAppSettings_736A13B1(element, strVal);
	if ((ScePafMisc_C51EF81D() & 1) != 0)
		SceAppSettings_5FD4997E(element, "min_width", "616");
	return 1;
}

int onPressSystemLang(int *outErr, const char *id, const char *value, void *userData)
{
	(void)userData;
	*outErr = 0;
	if (sce_paf_strcmp(id, "system_lang") != 0)
		return 0;

	int xmlVal = 2;
	for (int i = 0; i < 20; ++i) {
		if (sce_paf_strncmp(s_systemLangStrTable[i].strVal, value, 2) == 0) {
			xmlVal = s_systemLangStrTable[i].xmlVal;
			break;
		}
	}
	if (isSystemLanguageChanged(xmlVal)) {
		showChangeLangConfirmDialog(xmlVal);
		*outErr = SETTINGS_ERROR_HANDLED;
	}
	return 1;
}

/* ---- Term Page Handlers ---- */

void onTermPageDestroy(int eventId, paf::ui::Handler *handler,
		       paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	paf::ui::Widget *w = (paf::ui::Widget *)handler;
	if (w->m_name.GetIDHash() == paf::IDParam("term_list_page").GetIDHash()) {
		TermListPage::Destroy();
	} else if (w->m_name.GetIDHash() == paf::IDParam("term_edit_page").GetIDHash()) {
		TermEditBase::Destroy();
	}
}

int onStartPageTransitionTerm(const char *pageId, int transitionType, paf::ui::Widget *page)
{
	if (sce_paf_strcmp(pageId, "term_list_page") == 0) {
		if (transitionType != 0) {
			TermListPage::GetInstance()->updateOptionMenu();
		} else {
			TermListParam param;
			param.langId = getCurrentInputLangId();
			TermListPage::Create(&param);
			page->AddEventCallback(0x100002, onTermPageDestroy, NULL);
		}
		return 1;
	}
	if (sce_paf_strcmp(pageId, "term_edit_page") == 0 && transitionType == 0) {
		page->AddEventCallback(0x100002, onTermPageDestroy, NULL);
		return 1;
	}
	return 0;
}

static void applyButtonSound(paf::ui::Button *btn, SceUInt32 soundIdHash)
{
	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	paf::ui::WidgetSoundParam::Sound *sounds = NULL;
	uint32_t soundCount = 0;
	if (ScePafToplevel_DA3D4AF0(plugin, paf::IDParam(soundIdHash), &sounds, &soundCount) == 0) {
		btn->m_sound_num = (uint8_t)soundCount;
		btn->m_sounds = sounds;
	}
}

int onPostCreateTerm(int *outErr, const char *id, paf::ui::Widget *widget)
{
	*outErr = 0;
	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");

	if (sce_paf_strcmp(id, "term_list") == 0) {
		paf::wstring cancelLabel(plugin->GetString(paf::IDParam(RCO_ID_MSG_CANCEL_VB)));
		paf::ui::Button *cancelBtn = UIManager::addFooterButton(g_termListCancelId, &cancelLabel, 1);
		applyButtonSound(cancelBtn, RCO_ID_SOUND_BUTTON_CANCEL);

		paf::wstring okLabel(plugin->GetString(paf::IDParam(RCO_ID_MSG_DELETE)));
		paf::ui::Button *okBtn = UIManager::addFooterButton(g_termListOkId, &okLabel, 2);
		applyButtonSound(okBtn, RCO_ID_SOUND_BUTTON_ENTER);

		paf::wstring selAllLabel(plugin->GetString(paf::IDParam(RCO_ID_MSG_SELECT_ALL)));
		paf::ui::Button *selAllBtn = UIManager::addFooterButton(g_termListSelectAllId, &selAllLabel, 0);
		applyButtonSound(selAllBtn, RCO_ID_SOUND_BUTTON_ENTER);

		TermListPage::GetInstance()->onCreatePage(widget);

		paf::ui::Widget *anchor = new paf::ui::Widget(okBtn, NULL);
		anchor->SetSize(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		anchor->SetAnchor(1, anchor->m_anchor_y, anchor->m_anchor_z, NULL);

		selAllBtn->SetParent(anchor, NULL, 0);
		selAllBtn->SetAlign(2, selAllBtn->m_align_y, selAllBtn->m_align_z, NULL);
		selAllBtn->SetAnchor(1, selAllBtn->m_anchor_y, selAllBtn->m_anchor_z, NULL);
		selAllBtn->SetPos(paf::math::v4(-10.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		return 1;
	}
	if (sce_paf_strcmp(id, "term_edit") == 0) {
		TermEditBase::GetInstance()->onCreatePage(widget);
		return 1;
	}
	if (sce_paf_strcmp(id, g_termEditCancelId) == 0) {
		paf::wstring label(plugin->GetString(paf::IDParam(RCO_ID_MSG_CANCEL_VB)));
		((paf::ui::Button *)widget)->SetString(label);
		applyButtonSound((paf::ui::Button *)widget, RCO_ID_SOUND_BUTTON_CANCEL);
		UIManager::setFooterButtonStatus(2, id);
		return 1;
	}
	if (sce_paf_strcmp(id, g_termEditOkId) == 0) {
		paf::wstring label(plugin->GetString(paf::IDParam(RCO_ID_MSG_OK)));
		((paf::ui::Button *)widget)->SetString(label);
		applyButtonSound((paf::ui::Button *)widget, RCO_ID_SOUND_BUTTON_ENTER);
		UIManager::setFooterButtonStatus(2, id);
		return 1;
	}
	return 0;
}

int onPressTerm(int *outErr, const char *id, const char *value, void *userData)
{
	(void)value;
	(void)userData;
	*outErr = SETTINGS_ERROR_HANDLED;
	if (sce_paf_strcmp(id, g_termListCancelId) == 0) {
		TermListPage::GetInstance()->onDeleteCancel();
		return 1;
	}
	if (sce_paf_strcmp(id, g_termListOkId) == 0) {
		TermListPage::GetInstance()->onDeleteOk();
		return 1;
	}
	if (sce_paf_strcmp(id, g_termListSelectAllId) == 0) {
		TermListPage::GetInstance()->onSelectAll();
		return 1;
	}
	if (sce_paf_strcmp(id, g_termEditCancelId) == 0) {
		TermEditBase::GetInstance()->onCancel();
		return 1;
	}
	if (sce_paf_strcmp(id, g_termEditOkId) == 0) {
		TermEditBase::GetInstance()->onOk();
		return 1;
	}
	*outErr = 0;
	return 0;
}

int onPageDeactivateTerm(const char *pageId, int transitionType, void *page)
{
	(void)transitionType;
	(void)page;
	if (sce_paf_strcmp(pageId, "term_list_page") != 0)
		return 0;
	TermListPage::GetInstance()->hideOptionMenu();
	return 1;
}

int onPageActivateNoop(const char *pageId, int transitionType, void *page)
{
	(void)pageId;
	(void)transitionType;
	(void)page;
	return 0;
}

/* ---- Plugin Handler Dispatch Arrays ---- */

typedef int (*StartPageTransitionFn)(const char *pageId, int transitionType, paf::ui::Widget *page);
typedef int (*CheckVisibleFn)(int *outErr, const char *id, bool *outVisible);
typedef int (*PreCreateFn)(int *outErr, const char *id, Element *element);
typedef int (*PostCreateFn)(int *outErr, const char *id, paf::ui::Widget *widget);
typedef int (*PressFn)(int *outErr, const char *id, const char *value, void *userData);
typedef int (*PageEventFn)(const char *pageId, int transitionType, void *page);

static const StartPageTransitionFn s_startPageTransitionHandlers[] = {
	onStartPageTransitionInputLang,
	onStartPageTransitionInputGeneral,
	onStartPageTransitionTerm,
	NULL,
};

static const CheckVisibleFn s_checkVisibleHandlers[] = {
	onCheckVisibleAutoCaps,
	onCheckVisibleInputLang,
	onCheckVisibleTermList,
	NULL,
};

static const PreCreateFn s_preCreateHandlers[] = {
	onPreCreateSystemLang,
	onPreCreateAutoCaps,
	onPreCreateInputKeyboard,
	NULL,
};

static const PostCreateFn s_postCreateHandlers[] = {
	onPostCreateInputLang,
	onPostCreateInputKeyboard,
	onPostCreateTerm,
	NULL,
};

static const PressFn s_pressHandlers[] = {
	onPressSystemLang,
	onPressInputLang,
	onPressInputKeyboard,
	onPressAutoCaps,
	onPressTerm,
	NULL,
};

static const PressFn s_press2Handlers[] = {
	NULL,
};

static const PageEventFn s_pageActivateHandlers[] = {
	onPageActivateNoop,
	NULL,
};

static const PageEventFn s_pageDeactivateHandlers[] = {
	onPageDeactivateTerm,
	NULL,
};

int dispatchStartPageTransition(const char *pageId, int transitionType, paf::ui::Widget *page)
{
	for (const StartPageTransitionFn *fn = s_startPageTransitionHandlers; *fn != NULL; ++fn) {
		int ret = (*fn)(pageId, transitionType, page);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int dispatchCheckVisible(const char *id, bool *outVisible)
{
	for (const CheckVisibleFn *fn = s_checkVisibleHandlers; *fn != NULL; ++fn) {
		int err = 0;
		if ((*fn)(&err, id, outVisible) != 0)
			return err;
	}
	*outVisible = true;
	return 0;
}

int dispatchPreCreate(const char *id, Element *element)
{
	for (const PreCreateFn *fn = s_preCreateHandlers; *fn != NULL; ++fn) {
		int err = 0;
		if ((*fn)(&err, id, element) != 0)
			return err;
	}
	return 0;
}

int dispatchPostCreate(const char *id, paf::ui::Widget *widget)
{
	for (const PostCreateFn *fn = s_postCreateHandlers; *fn != NULL; ++fn) {
		int err = 0;
		if ((*fn)(&err, id, widget) != 0)
			return err;
	}
	return 0;
}

int dispatchPress(const char *id, const char *value, void *userData)
{
	for (const PressFn *fn = s_pressHandlers; *fn != NULL; ++fn) {
		int err = 0;
		if ((*fn)(&err, id, value, userData) != 0)
			return err;
	}
	return 0;
}

int dispatchPress2(const char *id, const char *value, void *userData)
{
	for (const PressFn *fn = s_press2Handlers; *fn != NULL; ++fn) {
		int err = 0;
		if ((*fn)(&err, id, value, userData) != 0)
			return err;
	}
	return 0;
}

int dispatchPageActivate(const char *pageId, int transitionType, void *page)
{
	for (const PageEventFn *fn = s_pageActivateHandlers; *fn != NULL; ++fn) {
		int ret = (*fn)(pageId, transitionType, page);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int dispatchPageDeactivate(const char *pageId, int transitionType, void *page)
{
	for (const PageEventFn *fn = s_pageDeactivateHandlers; *fn != NULL; ++fn) {
		int ret = (*fn)(pageId, transitionType, page);
		if (ret != 0)
			return ret;
	}
	return 0;
}

struct SettingsPluginInterface {
	int (*onStartPageTransition)(const char *, int, paf::ui::Widget *);
	int (*onPageActivate)(const char *, int, void *);
	int (*onPageDeactivate)(const char *, int, void *);
	int (*onCheckVisible)(const char *, bool *);
	int (*onPreCreate)(const char *, Element *);
	int (*onPostCreate)(const char *, paf::ui::Widget *);
	int (*onPress)(const char *, const char *, void *);
	int (*onPress2)(const char *, const char *, void *);
	void *reserved[4];
};

static SettingsPluginInterface s_languageSettingsInterface = {
	dispatchStartPageTransition,
	dispatchPageActivate,
	dispatchPageDeactivate,
	dispatchCheckVisible,
	dispatchPreCreate,
	dispatchPostCreate,
	dispatchPress,
	dispatchPress2,
	{ NULL, NULL, NULL, NULL },
};

void stopToolInitJob()
{
	if (s_toolInitJob != NULL) {
		s_toolInitJob->Cancel();
		s_toolInitJob = NULL;
	}
}

} /* namespace */

SceUInt64 languageSettingsGetImeLanguage(int langId)
{
	for (int i = 0; i < 21; ++i) {
		if (s_inputLangTable[i].langId == langId)
			return s_inputLangTable[i].imeLang;
	}
	return s_inputLangTable[0].imeLang;
}

SceUInt32 languageSettingsGetImeSupportedLang(int langId)
{
	for (int i = 0; i < 21; ++i) {
		if (s_inputLangTable[i].langId == langId)
			return s_inputLangTable[i].supportedLang;
	}
	return s_inputLangTable[0].supportedLang;
}

void languageSettingsShowWaitDialog(void (*closeCallback)(void *userData),
				    void *userData, float minDisplayMs)
{
	if (s_waitDialogId >= 0)
		return;

	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	paf::wstring msg(plugin->GetString(paf::IDParam(RCO_ID_MSG_WAIT)));
	paf::wstring title;
	s_waitDialogId = SceCommonGuiDialog_6CE14F66(plugin, title, msg,
						     &SceCommonGuiDialog_2A68B4A4,
						     NULL, NULL);
	if (s_waitDialogId >= 0) {
		s_waitCloseCallback = closeCallback;
		s_waitCloseUserData = userData;
		s_waitCloseRequested = false;
		if (minDisplayMs > 0.0f) {
			s_waitTimerExpired = false;
			SceCommonGuiDialog_F1A40838(s_waitDialogId, onWaitTimerCallback, NULL, minDisplayMs);
		} else {
			s_waitTimerExpired = true;
		}
	} else {
		s_waitCloseRequested = true;
	}
}

void languageSettingsCloseWaitDialog()
{
	s_waitCloseRequested = true;
	if (s_waitDialogId >= 0 && s_waitTimerExpired) {
		SceCommonGuiDialog_BC311DC0(s_waitDialogId);
		s_waitDialogId = -1;
		if (s_waitCloseCallback != NULL)
			s_waitCloseCallback(s_waitCloseUserData);
		s_waitCloseCallback = NULL;
	}
}

void languageSettingsPluginInit(paf::Plugin *plugin)
{
	plugin->SetInterface(1, &s_languageSettingsInterface);
}

void languageSettingsPluginStart(paf::Plugin *plugin)
{
	(void)plugin;
	paf::string rootDir("ur0:..");
	paf::ui::filelist::Manager::Initialize(paf::ui::filelist::Manager::InitParam(rootDir));
	startToolInitJob();
}

void languageSettingsPluginStop(paf::Plugin *plugin)
{
	(void)plugin;
	paf::ui::filelist::Manager::Finalize();
	sceShellUtilRegisterEventHandler(NULL, NULL);
	stopToolInitJob();
}
