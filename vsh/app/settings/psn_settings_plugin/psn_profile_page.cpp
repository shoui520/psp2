/*
 * SceSettings psn_settings_plugin — Profile settings page
 * (0x8107ab0c..0x8107cd90 CEX).
 */
#include "psn_settings_internal.h"
#include <element_types.h>
#include <timer/timer.h>

/* 0x81281d50: PsnProfilePage */
class PsnProfilePage : public PsnFormPageBase {
public:
	PsnProfilePage();
	virtual ~PsnProfilePage();
	virtual void onPageInit(void);
	virtual void onPreCreate(void);
	virtual void onBack(void);
	virtual void onPageClose(void);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onGetValue(const char *elementId, Element *elem);
	virtual void onPostCreate(const char *elementId, paf::ui::Widget *w);
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *w);
	virtual SceInt32 onSend(void);

	void updateDirtyFlags(void);
	void setupLanguageElement(Element *elem, SceUInt32 slotIndex);
	void setupImageButton(paf::ui::Widget *parent, SceUInt32 templateHash,
		const char *url, void (PsnProfilePage::*onClick)(void), SceUInt32 bgColor);
	void setupPanelImage(paf::ui::Widget *panelBg);
	void openAvatarSelect(void);
	void openPanelSelect(void);
	void startNextSaveStep(void);
	void onSaveStepComplete(SceInt32 result);
	void saveAvatar(PsnAsyncCallback *cb);
	void saveProfile(PsnAsyncCallback *cb);

	static void onAvatarSelected(SceInt32 avatarId, const char *url);
	static void onPanelSelected(SceInt32 panelId, const char *url, SceUInt32 color);

	paf::ui::Widget *m_avatarContainer;    /* +0x4c */
	paf::ui::Widget *m_panelContainer;     /* +0x50 */
	paf::ui::Widget *m_panelImageWidget;   /* +0x54 */
	SceInt32 m_avatarId;                   /* +0x58 */
	paf::string m_avatarUrl;               /* +0x5c */
	bool m_avatarDirty;                    /* +0x68 */
	SceInt32 m_panelId;                    /* +0x6c */
	SceUInt32 m_panelColor;                /* +0x70 */
	paf::string m_panelUrl;                /* +0x74 */
	paf::wstring m_aboutMe;                /* +0x80 */
	paf::wstring m_myLang1;                /* +0x8c */
	paf::wstring m_myLang2;                /* +0x98 */
	paf::wstring m_myLang3;                /* +0xa4 */
	bool m_profileDirty;                   /* +0xb0 */
};

namespace {

static PsnProfilePage *s_activeProfilePage = NULL;
static SceInt32 s_profileSaveStep = 0;

static const PsnInitStepFn kProfileInitSteps[2] = {
	psnAccountManagerInitSession,
	psnAccountManagerAuthenticate,
};

/* 0x8126d1a8: 24 language IDs for My Languages 1/2/3 */
static const SceInt32 kProfileLanguageIds[24] = {
	-1, 14, 4, 1, 18, 3, 20, 2, 22, 5, 6, 15,
	16, 7, 17, 8, 12, 13, 19, 21, 0, 9, 11, 10
};

struct ProfileFieldDesc {
	const char *elementId;
	const wchar_t *(*getter)(void);
	paf::wstring PsnProfilePage::*member;
};

static const ProfileFieldDesc kProfileFields[5] = {
	{ "online_id",    psnAccountManagerGetOnlineId,    NULL },
	{ "about_me",     psnAccountManagerGetAboutMe,     &PsnProfilePage::m_aboutMe },
	{ "my_language1", psnAccountManagerGetMyLanguage1, &PsnProfilePage::m_myLang1 },
	{ "my_language2", psnAccountManagerGetMyLanguage2, &PsnProfilePage::m_myLang2 },
	{ "my_language3", psnAccountManagerGetMyLanguage3, &PsnProfilePage::m_myLang3 },
};

struct ProfileSaveStepDesc {
	void (PsnProfilePage::*saveFn)(PsnAsyncCallback *cb);
	bool PsnProfilePage::*dirtyFlag;
};

static const ProfileSaveStepDesc kProfileSaveSteps[2] = {
	{ &PsnProfilePage::saveAvatar,  &PsnProfilePage::m_avatarDirty },
	{ &PsnProfilePage::saveProfile, &PsnProfilePage::m_profileDirty },
};

class ProfileSaveCallback : public PsnAsyncCallback {
public:
	explicit ProfileSaveCallback(PsnProfilePage *page) : m_page(page) {}
	virtual ~ProfileSaveCallback() {}
	virtual void onComplete(SceInt32 result)
	{
		if (m_page != NULL)
			m_page->onSaveStepComplete(result);
	}
	PsnProfilePage *m_page;
};

class ProfileButtonClickListener : public paf::ui::EventListener {
public:
	ProfileButtonClickListener(PsnProfilePage *page, void (PsnProfilePage::*fn)(void))
		: m_page(page), m_fn(fn) {}
	virtual ~ProfileButtonClickListener() {}
	virtual SceInt32 Do(SceInt32, paf::ui::Handler *, paf::ui::Event *)
	{
		if (m_page != NULL && m_fn != NULL)
			(m_page->*m_fn)();
		return 0;
	}
	PsnProfilePage *m_page;
	void (PsnProfilePage::*m_fn)(void);
};

class ProfileImageReadyListener : public paf::ui::EventListener {
public:
	explicit ProfileImageReadyListener(PsnProfilePage *page) : m_page(page) {}
	virtual ~ProfileImageReadyListener() {}
	virtual SceInt32 Do(SceInt32, paf::ui::Handler *handler, paf::ui::Event *)
	{
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(handler);
		if (w == NULL)
			return 0;
		w->Show(0xff, NULL, NULL, 0.0f);
		paf::math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
		w->SetColor(white, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		paf::ui::Widget *parent = w->m_parent;
		if (parent != NULL) {
			paf::IDParam shadowId(0x72F31833u);
			paf::ui::Widget *shadow = parent->FindChild(shadowId, 0);
			if (shadow != NULL)
				shadow->Show(0xff, NULL, NULL, 0.0f);
		}
		return 0;
	}
	PsnProfilePage *m_page;
};

class ProfilePanelImageReadyListener : public paf::ui::EventListener {
public:
	virtual ~ProfilePanelImageReadyListener() {}
	virtual SceInt32 Do(SceInt32, paf::ui::Handler *handler, paf::ui::Event *)
	{
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(handler);
		if (w != NULL) {
			paf::Timer *timer = new paf::Timer(100.0f, 0, 0, -1, NULL);
			w->Show(0xff, timer, NULL, 0.0f);
		}
		return 0;
	}
};

} /* anonymous namespace */

PsnProfilePage::PsnProfilePage()
	: m_panelImageWidget(NULL),
	  m_avatarId(0),
	  m_avatarDirty(false),
	  m_panelId(0),
	  m_panelColor(0),
	  m_profileDirty(false)
{
	s_activeProfilePage = this;
}

PsnProfilePage::~PsnProfilePage()
{
	s_activeProfilePage = NULL;
}

void PsnProfilePage::onPageInit(void)
{
	psnPageInitSteps(this, kProfileInitSteps, 2);
}

void PsnProfilePage::onPreCreate(void)
{
	for (SceUInt32 i = 0; i < 5; ++i) {
		if (kProfileFields[i].member != NULL) {
			const wchar_t *val = kProfileFields[i].getter();
			(this->*kProfileFields[i].member).assign(val != NULL ? val : L"");
		}
	}
	m_avatarId = psnAccountManagerGetAvatarId();
	const char *avatarUrl = psnAccountManagerGetAvatarUrl();
	m_avatarUrl.assign(avatarUrl != NULL ? avatarUrl : "");
	m_panelId = psnAccountManagerGetPanelId();
	m_panelColor = psnAccountManagerGetPanelColor();
	const char *panelUrl = psnAccountManagerGetPanelUrl();
	m_panelUrl.assign(panelUrl != NULL ? panelUrl : "");
	psnReloadPage();
}

void PsnProfilePage::updateDirtyFlags(void)
{
	m_avatarDirty = (m_avatarId != psnAccountManagerGetAvatarId());
	bool dirty = false;
	if (sce_paf_wcscmp(m_myLang1.c_str(), psnAccountManagerGetMyLanguage1()) != 0 ||
	    sce_paf_wcscmp(m_myLang2.c_str(), psnAccountManagerGetMyLanguage2()) != 0 ||
	    sce_paf_wcscmp(m_myLang3.c_str(), psnAccountManagerGetMyLanguage3()) != 0 ||
	    sce_paf_wcscmp(m_aboutMe.c_str(), psnAccountManagerGetAboutMe()) != 0 ||
	    m_panelId != psnAccountManagerGetPanelId()) {
		dirty = true;
	}
	m_profileDirty = dirty;
}

void PsnProfilePage::onBack(void)
{
	updateDirtyFlags();
	UIManager::reloadElement("preview", true);
	UIManager::reloadElement("avatar", true);
	UIManager::reloadElement("panel", true);
	if (m_profileDirty || m_avatarDirty)
		enableSendButton();
	else
		disableSendButton();
}

void PsnProfilePage::onPageClose(void)
{
	psnAccountManagerCancelRequest();
}

SceInt32 PsnProfilePage::onCheckVisible(const char *, bool *visible)
{
	*visible = isInitialized();
	return 0;
}

void PsnProfilePage::setupLanguageElement(Element *elem, SceUInt32 slotIndex)
{
	if (elem == NULL)
		return;
	paf::Plugin *plugin = psnGetPlugin();
	if (plugin != NULL) {
		paf::IDParam titleId(0x4CD46A36u);
		const wchar_t *fmt = plugin->GetString(titleId);
		wchar_t titleBuf[64];
		sce_paf_swprintf(titleBuf, 64, L"%ls %u", fmt != NULL ? fmt : L"", slotIndex);
		paf::common::EncodedString encBuf;
		ScePafMisc_DCBA2BD4(&encBuf, titleBuf, 2);
		SceAppSettings_5FD4997E(elem, "title", ScePafMisc_A7C6AF5C(&encBuf));
		ScePafMisc_B45A7521(&encBuf);
	}

	const wchar_t *defLang = psnAccountManagerGetDefaultLanguage();
	paf::common::EncodedString encDef;
	ScePafMisc_DCBA2BD4(&encDef, defLang, 2);
	SceAppSettings_736A13B1(elem, ScePafMisc_A7C6AF5C(&encDef));
	ScePafMisc_B45A7521(&encDef);

	paf::wstring currentVal;
	paf::wstring other1;
	paf::wstring other2;
	if (slotIndex == 1) {
		currentVal = m_myLang1;
		other1 = m_myLang2;
		other2 = m_myLang3;
	} else if (slotIndex == 2) {
		currentVal = m_myLang2;
		other1 = m_myLang1;
		other2 = m_myLang3;
	} else if (slotIndex == 3) {
		currentVal = m_myLang3;
		other1 = m_myLang1;
		other2 = m_myLang2;
	}

	if (slotIndex >= 3 && sce_paf_wcscmp(m_myLang2.c_str(), defLang) == 0)
		return;

	SceUInt32 startIdx = 0;
	if (slotIndex == 1) {
		startIdx = 1;
	} else if (slotIndex == 2 && sce_paf_wcscmp(m_myLang3.c_str(), defLang) != 0) {
		startIdx = 1;
	}

	for (SceUInt32 i = startIdx; i < 24; ++i) {
		const wchar_t *langName = psnAccountManagerGetLanguageName(kProfileLanguageIds[i]);
		if (i != 0 &&
		    (sce_paf_wcscmp(other1.c_str(), langName) == 0 ||
		     sce_paf_wcscmp(other2.c_str(), langName) == 0)) {
			continue;
		}
		Element *item = new ListItemElement(1);
		paf::common::EncodedString encItem;
		ScePafMisc_DCBA2BD4(&encItem, langName, 2);
		const char *utf8 = ScePafMisc_A7C6AF5C(&encItem);
		SceAppSettings_5FD4997E(item, "title", utf8);
		SceAppSettings_5FD4997E(item, "value", utf8);
		elem->addChild(item);
		if (sce_paf_wcscmp(currentVal.c_str(), langName) == 0)
			SceAppSettings_736A13B1(elem, utf8);
		ScePafMisc_B45A7521(&encItem);
	}
}

SceInt32 PsnProfilePage::onGetValue(const char *elementId, Element *elem)
{
	if (sce_paf_strcmp(elementId, "my_language1") == 0) {
		setupLanguageElement(elem, 1);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "my_language2") == 0) {
		setupLanguageElement(elem, 2);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "my_language3") == 0) {
		setupLanguageElement(elem, 3);
		return 0;
	}
	for (SceUInt32 i = 0; i < 5; ++i) {
		if (sce_paf_strcmp(elementId, kProfileFields[i].elementId) == 0) {
			const wchar_t *val = (kProfileFields[i].member != NULL)
				? (this->*kProfileFields[i].member).c_str()
				: kProfileFields[i].getter();
			paf::common::EncodedString encBuf;
			ScePafMisc_DCBA2BD4(&encBuf, val != NULL ? val : L"", 2);
			SceAppSettings_736A13B1(elem, ScePafMisc_A7C6AF5C(&encBuf));
			ScePafMisc_B45A7521(&encBuf);
			break;
		}
	}
	return 0;
}

void PsnProfilePage::setupImageButton(paf::ui::Widget *parent, SceUInt32 templateHash,
	const char *url, void (PsnProfilePage::*onClick)(void), SceUInt32 bgColor)
{
	if (parent == NULL)
		return;
	paf::IDParam imageId(0x0E762927u);
	paf::ui::Widget *image = parent->FindChild(imageId, 0);
	if (image == NULL) {
		paf::Plugin *plugin = psnGetPlugin();
		if (plugin == NULL)
			return;
		paf::Plugin::TemplateOpenParam openParam;
		paf::IDParam tmplId(templateHash);
		if (plugin->TemplateOpen(parent, tmplId, openParam) != 0)
			return;
		image = parent->FindChild(imageId, 0);
		if (image == NULL)
			return;
	}
	if (url != NULL && url[0] != '\0') {
		image->Hide(0xff, NULL, NULL, 0.0f);
		image->AddEventListener(0x00100005, new ProfileImageReadyListener(this), true);
		paf::IDParam shadowId(0x72F31833u);
		paf::ui::Widget *shadow = parent->FindChild(shadowId, 0);
		if (shadow != NULL)
			shadow->Hide(0xff, NULL, NULL, 0.0f);
	} else {
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		image->SetColor(zero, NULL, 0x10001, 0, 0.0f, NULL, NULL);
	}

	paf::IDParam bgId(0x80F87C88u);
	paf::ui::Widget *bg = parent->FindChild(bgId, 0);
	if (bg != NULL) {
		const float inv255 = 1.0f / 255.0f;
		paf::math::v4 col(
			static_cast<float>((bgColor >> 0) & 0xff) * inv255,
			static_cast<float>((bgColor >> 8) & 0xff) * inv255,
			static_cast<float>((bgColor >> 16) & 0xff) * inv255,
			static_cast<float>((bgColor >> 24) & 0xff) * inv255);
		bg->SetColor(col, NULL, 0x10001, 0, 0.0f, NULL, NULL);
	}

	paf::IDParam btnId(0x7B7FCC78u);
	paf::ui::Widget *btn = parent->FindChild(btnId, 0);
	if (btn != NULL) {
		btn->AddEventListener(0x10000008, new ProfileButtonClickListener(this, onClick), true);
		psnSetButtonSound(btn, 0x20413274u);
	}
}

void PsnProfilePage::setupPanelImage(paf::ui::Widget *panelBg)
{
	if (panelBg == NULL || m_panelUrl.empty())
		return;
	paf::IDParam panelImgId(0xC50166A4u);
	m_panelImageWidget = panelBg->FindChild(panelImgId, 0);
	if (m_panelImageWidget == NULL) {
		paf::Plugin *plugin = psnGetPlugin();
		if (plugin == NULL)
			return;
		paf::Plugin::TemplateOpenParam openParam;
		paf::IDParam tmplId(0x24AA56D2u);
		if (plugin->TemplateOpen(panelBg, tmplId, openParam) != 0)
			return;
		m_panelImageWidget = panelBg->FindChild(panelImgId, 0);
		if (m_panelImageWidget == NULL)
			return;
	}
	m_panelImageWidget->Hide(0xff, NULL, NULL, 0.0f);
	m_panelImageWidget->AddEventListener(0x00100005, new ProfilePanelImageReadyListener(), true);
}

void PsnProfilePage::onPostCreate(const char *elementId, paf::ui::Widget *w)
{
	PsnFormPageBase::onPostCreate(elementId, w);
	if (w == NULL)
		return;

	if (sce_paf_strcmp(elementId, "preview") == 0) {
		paf::ui::Box *box = static_cast<paf::ui::Box *>(w);
		paf::ui::Box::LayoutVars vars = box->GetLayoutVars();
		vars.top_margin = -26.0f;
		vars.bottom_margin = 26.0f;
		box->SetLayoutVars(vars);

		paf::IDParam topId(0xAF2C7B4Cu);
		paf::ui::Widget *top = w->FindChild(topId, 0);
		bool created = false;
		if (top == NULL) {
			paf::Plugin *plugin = psnGetPlugin();
			if (plugin != NULL) {
				paf::Plugin::TemplateOpenParam openParam;
				paf::IDParam tmplId(0x6C8583D5u);
				if (plugin->TemplateOpen(w, tmplId, openParam) == 0)
					top = w->FindChild(topId, 0);
			}
			created = true;
		}
		if (top != NULL) {
			paf::ui::Box *topBox = static_cast<paf::ui::Box *>(top);
			paf::ui::Box::LayoutVars topVars = topBox->GetLayoutVars();
			topVars.top_margin = 14.0f;
			topVars.bottom_margin = 14.0f;
			topBox->SetLayoutVars(topVars);

			paf::IDParam avatarId(0x82B06710u);
			paf::ui::Widget *avatarImg = top->FindChild(avatarId, 0);
			if (created && avatarImg != NULL && psnGetPlugin() != NULL) {
				paf::IDParam texId(0xAA3E58D1u);
				paf::intrusive_ptr<paf::graph::Surface> tex = psnGetPlugin()->GetTexture(texId);
				avatarImg->SetTexture(tex, 0, 0);
			}
			topBox->AddToExclusiveList(avatarImg);

			paf::IDParam plusId(0x80B51B46u);
			paf::ui::Widget *plusIcon = top->FindChild(plusId, 0);
			if (plusIcon != NULL) {
				if (psnAccountManagerIsAutoUpdateAvailable())
					plusIcon->Show(0xff, NULL, NULL, 0.0f);
				else
					plusIcon->Hide(0xff, NULL, NULL, 0.0f);
			}

			paf::IDParam titleId(0x3C6DE1B7u);
			paf::ui::Widget *titleW = top->FindChild(titleId, 0);
			if (titleW != NULL) {
				const wchar_t *onlineId = psnAccountManagerGetOnlineId();
				paf::wstring onlineStr(onlineId != NULL ? onlineId : L"");
				titleW->SetString(onlineStr);
			}

			paf::IDParam infoId(0x59BD0A3Fu);
			paf::ui::Widget *infoW = top->FindChild(infoId, 0);
			if (infoW != NULL) {
				paf::wstring infoText;
				const wchar_t *signinId = psnAccountManagerGetMasterSigninId();
				if (signinId != NULL)
					infoText.append(signinId, sce_paf_wcslen(signinId));
				infoText.append(L"\n", 1);
				if (psnGetPlugin() != NULL) {
					paf::IDParam signedInId(0xE38C991Eu);
					const wchar_t *signedInStr = psnGetPlugin()->GetString(signedInId);
					if (signedInStr != NULL)
						infoText.append(signedInStr, sce_paf_wcslen(signedInStr));
				}
				infoW->SetString(infoText);
			}

			paf::IDParam panelBgId(0xD6626B48u);
			paf::ui::Widget *panelBg = top->FindChild(panelBgId, 0);
			if (panelBg != NULL) {
				topBox->AddToExclusiveList(panelBg);
				const float inv255 = 1.0f / 255.0f;
				paf::math::v4 col(
					static_cast<float>((m_panelColor >> 0) & 0xff) * inv255,
					static_cast<float>((m_panelColor >> 8) & 0xff) * inv255,
					static_cast<float>((m_panelColor >> 16) & 0xff) * inv255,
					static_cast<float>((m_panelColor >> 24) & 0xff) * inv255);
				panelBg->SetColor(col, NULL, 0x10001, 0, 0.0f, NULL, NULL);
				setupPanelImage(panelBg);
			}
		}
	} else if (sce_paf_strcmp(elementId, "avatar") == 0) {
		paf::IDParam valId(0x4C5DFE96u);
		paf::ui::Widget *valW = w->FindChild(valId, 0);
		if (valW != NULL)
			valW->Hide(0xff, NULL, NULL, 0.0f);
		paf::IDParam titleId(0x2FBCDEAEu);
		paf::ui::Widget *titleW = w->FindChild(titleId, 0);
		if (titleW != NULL) {
			paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			paf::math::v4 pos = titleW->GetPos(0, NULL, zero);
			pos.set_y(-10.0f);
			titleW->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}
		setupImageButton(w, 0x5D8A730Du, m_avatarUrl.c_str(), &PsnProfilePage::openAvatarSelect, 0);
	} else if (sce_paf_strcmp(elementId, "panel") == 0) {
		paf::IDParam valId(0x4C5DFE96u);
		paf::ui::Widget *valW = w->FindChild(valId, 0);
		if (valW != NULL)
			valW->Hide(0xff, NULL, NULL, 0.0f);
		paf::IDParam titleId(0x2FBCDEAEu);
		paf::ui::Widget *titleW = w->FindChild(titleId, 0);
		if (titleW != NULL) {
			paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			paf::math::v4 pos = titleW->GetPos(0, NULL, zero);
			pos.set_y(-8.0f);
			titleW->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}
		setupImageButton(w, 0x2F779B0Bu, m_panelUrl.c_str(), &PsnProfilePage::openPanelSelect, m_panelColor);
	}
}

SceInt32 PsnProfilePage::onPress(const char *elementId, const char *value, paf::ui::Widget *w)
{
	for (SceUInt32 i = 0; i < 5; ++i) {
		if (sce_paf_strcmp(elementId, kProfileFields[i].elementId) == 0) {
			if (kProfileFields[i].member != NULL && value != NULL) {
				paf::common::EncodedString encBuf;
				ScePafMisc_C11CB5E4(&encBuf, value, 1);
				const wchar_t *wide = ScePafMisc_53948F03(&encBuf);
				(this->*kProfileFields[i].member).assign(wide != NULL ? wide : L"");
				ScePafMisc_B45A7521(&encBuf);
			}
			break;
		}
	}

	if (sce_paf_strncmp(elementId, "my_language", 11) == 0) {
		const wchar_t *defLang = psnAccountManagerGetDefaultLanguage();
		if (sce_paf_wcscmp(m_myLang1.c_str(), m_myLang2.c_str()) == 0) {
			m_myLang2 = m_myLang3;
			m_myLang3.assign(defLang != NULL ? defLang : L"");
		}
		if (sce_paf_wcscmp(m_myLang1.c_str(), m_myLang3.c_str()) == 0)
			m_myLang3.assign(defLang != NULL ? defLang : L"");
		if (sce_paf_wcscmp(m_myLang2.c_str(), m_myLang3.c_str()) == 0)
			m_myLang3.assign(defLang != NULL ? defLang : L"");

		UIManager::reloadElement("my_language1", false);
		UIManager::reloadElement("my_language2", false);
		UIManager::reloadElement("my_language3", false);
		updateDirtyFlags();
	} else if (sce_paf_strcmp(elementId, "avatar") == 0 ||
	           sce_paf_strcmp(elementId, "about_me") == 0) {
		updateDirtyFlags();
	}

	if (m_profileDirty || m_avatarDirty)
		enableSendButton();
	else
		disableSendButton();

	return PsnFormPageBase::onPress(elementId, value, w);
}

void PsnProfilePage::startNextSaveStep(void)
{
	while (s_profileSaveStep < 2) {
		if (this->*kProfileSaveSteps[s_profileSaveStep].dirtyFlag) {
			(this->*kProfileSaveSteps[s_profileSaveStep].saveFn)(new ProfileSaveCallback(this));
			return;
		}
		++s_profileSaveStep;
	}
	onSendComplete(0, false);
}

void PsnProfilePage::onSaveStepComplete(SceInt32 result)
{
	if (result != 0) {
		onSendComplete(result, false);
		return;
	}
	this->*kProfileSaveSteps[s_profileSaveStep].dirtyFlag = false;
	++s_profileSaveStep;
	startNextSaveStep();
}

SceInt32 PsnProfilePage::onSend(void)
{
	psnOpenBusyDialog();
	s_profileSaveStep = 0;
	startNextSaveStep();
	return 0;
}

void PsnProfilePage::openAvatarSelect(void)
{
	psnSetAvatarSelectCallback(&PsnProfilePage::onAvatarSelected);
	psnOpenSubPage(this, "psn_settings_avatar.xml", 0);
}

void PsnProfilePage::openPanelSelect(void)
{
	psnSetPanelSelectCallback(&PsnProfilePage::onPanelSelected);
	psnOpenSubPage(this, "select_panel", 0);
}

void PsnProfilePage::saveAvatar(PsnAsyncCallback *cb)
{
	psnAccountManagerSetAvatar(m_avatarId, m_avatarUrl.c_str(), cb);
}

void PsnProfilePage::saveProfile(PsnAsyncCallback *cb)
{
	paf::wstring langs[3] = { paf::wstring(), paf::wstring(), paf::wstring() };
	const paf::wstring *langPtr = NULL;
	const paf::wstring *aboutPtr = NULL;
	const SceInt32 *avatarPtr = NULL;
	const SceInt32 *panelPtr = NULL;

	if (sce_paf_wcscmp(m_myLang1.c_str(), psnAccountManagerGetMyLanguage1()) != 0 ||
	    sce_paf_wcscmp(m_myLang2.c_str(), psnAccountManagerGetMyLanguage2()) != 0 ||
	    sce_paf_wcscmp(m_myLang3.c_str(), psnAccountManagerGetMyLanguage3()) != 0) {
		langs[0] = m_myLang1;
		langs[1] = m_myLang2;
		langs[2] = m_myLang3;
		langPtr = langs;
	}
	if (sce_paf_wcscmp(m_aboutMe.c_str(), psnAccountManagerGetAboutMe()) != 0)
		aboutPtr = &m_aboutMe;
	if (m_avatarId != psnAccountManagerGetAvatarId())
		avatarPtr = &m_avatarId;
	if (m_panelId != psnAccountManagerGetPanelId())
		panelPtr = &m_panelId;

	psnAccountManagerSetProfilePanel(langPtr, aboutPtr, avatarPtr, panelPtr, cb);
}

void PsnProfilePage::onAvatarSelected(SceInt32 avatarId, const char *url)
{
	if (s_activeProfilePage != NULL) {
		s_activeProfilePage->m_avatarId = avatarId;
		s_activeProfilePage->m_avatarUrl.assign(url != NULL ? url : "");
	}
}

void PsnProfilePage::onPanelSelected(SceInt32 panelId, const char *url, SceUInt32 color)
{
	if (s_activeProfilePage != NULL) {
		s_activeProfilePage->m_panelId = panelId;
		s_activeProfilePage->m_panelUrl.assign(url != NULL ? url : "");
		s_activeProfilePage->m_panelColor = color;
	}
}

PsnPageHandlerBase *psnCreateProfilePage(void)
{
	return new PsnProfilePage();
}
