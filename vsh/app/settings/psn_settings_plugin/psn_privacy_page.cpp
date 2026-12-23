/*
 * SceSettings psn_settings_plugin — PsnPrivacyPage (0x8107a568..0x8107aae8 CEX).
 */
#include "psn_settings_internal.h"

namespace {

static const PsnInitStepFn kPrivacyInitSteps[6] = {
	psnAccountManagerInitSession,
	psnAccountManagerAuthenticate,
	psnAccountManagerQueryFriendPrivacy,
	psnAccountManagerQueryActivityPrivacy,
	psnAccountManagerQueryMessageSetting,
	psnAccountManagerQueryTrophyPrivacy,
};

static SceInt32 s_privacySaveStep = 0;

class PsnPrivacyPage : public PsnFormPageBase {
public:
	class SaveCallback : public PsnAsyncCallback {
	public:
		explicit SaveCallback(PsnPrivacyPage *page) : m_page(page) {}
		virtual ~SaveCallback() {}
		virtual void onComplete(SceInt32 result)
		{
			if (result != 0) {
				m_page->onSendComplete(result, false);
				return;
			}
			++s_privacySaveStep;
			m_page->saveNextStep();
		}
		PsnPrivacyPage *m_page;
	};

	PsnPrivacyPage();
	virtual ~PsnPrivacyPage() {}

	virtual void onPageInit(void)
	{
		psnPageInitSteps(this, kPrivacyInitSteps, 6);
	}

	virtual void onPreCreate(void)
	{
		m_friendListPrivacy = psnAccountManagerGetFriendPrivacy();
		m_activityPrivacy = psnAccountManagerGetActivityPrivacy();
		m_trophyPrivacy = psnAccountManagerGetTrophyPrivacy();
		m_friendRequest = psnAccountManagerGetFriendRequest();
		m_messageReceive = psnAccountManagerGetMessageReceive();
		psnCloseBusyDialog();
	}

	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible)
	{
		*visible = false;
		if (isInitialized()) {
			if (sce_paf_strcmp(elementId, "trophy_privacy") != 0)
				*visible = true;
			else
				*visible = psnAccountManagerHasTrophyPrivacy();
		}
		return 0;
	}

	static void setIntElementValue(Element *elem, SceInt32 val)
	{
		if (val == 4) {
			SceAppSettings_736A13B1(elem, " ");
		} else {
			char buf[64];
			sce_paf_snprintf(buf, sizeof(buf), "%i", val);
			paf::string s(buf);
			SceAppSettings_736A13B1(elem, s.c_str());
		}
	}

	virtual SceInt32 onGetValue(const char *elementId, Element *elem)
	{
		if (sce_paf_strcmp(elementId, "friend_list_privacy") == 0)
			setIntElementValue(elem, m_friendListPrivacy);
		if (sce_paf_strcmp(elementId, "activity_privacy") == 0)
			setIntElementValue(elem, m_activityPrivacy);
		if (sce_paf_strcmp(elementId, "trophy_privacy") == 0)
			setIntElementValue(elem, m_trophyPrivacy);
		if (sce_paf_strcmp(elementId, "friend_request") == 0)
			setIntElementValue(elem, m_friendRequest);
		if (sce_paf_strcmp(elementId, "message_receive") == 0)
			setIntElementValue(elem, m_messageReceive);
		return 0;
	}

	virtual void onPostCreate(const char *elementId, paf::ui::Widget *widget)
	{
		PsnFormPageBase::onPostCreate(elementId, widget);
		if (sce_paf_strcmp(elementId, "privacy_setting_text") == 0)
			psnSetNoticeText(this, widget, "privacy_desc", 0xD2344581u, 0x10000);
	}

	bool isFriendListDirty(void)
	{
		return m_friendListPrivacy != 4 && m_friendListPrivacy != psnAccountManagerGetFriendPrivacy();
	}

	bool isActivityDirty(void)
	{
		return m_activityPrivacy != 4 && m_activityPrivacy != psnAccountManagerGetActivityPrivacy();
	}

	bool isTrophyDirty(void)
	{
		return psnAccountManagerHasTrophyPrivacy() &&
		       m_trophyPrivacy != 4 && m_trophyPrivacy != psnAccountManagerGetTrophyPrivacy();
	}

	bool isMessageDirty(void)
	{
		return m_friendRequest != psnAccountManagerGetFriendRequest() ||
		       m_messageReceive != psnAccountManagerGetMessageReceive();
	}

	void sendFriendList(PsnAsyncCallback *cb)
	{
		psnAccountManagerSetFriendPrivacy(m_friendListPrivacy, cb);
	}

	void sendActivity(PsnAsyncCallback *cb)
	{
		psnAccountManagerSetActivityPrivacy(m_activityPrivacy, cb);
	}

	void sendTrophy(PsnAsyncCallback *cb)
	{
		psnAccountManagerSetTrophyPrivacy(m_trophyPrivacy, cb);
	}

	void sendMessage(PsnAsyncCallback *cb)
	{
		psnAccountManagerSetMessageSetting(m_friendRequest, m_messageReceive, cb);
	}

	void saveNextStep(void)
	{
		struct StepEntry {
			bool (PsnPrivacyPage::*isDirty)(void);
			void (PsnPrivacyPage::*sendFn)(PsnAsyncCallback *);
		};
		static const StepEntry kSteps[4] = {
			{ &PsnPrivacyPage::isFriendListDirty, &PsnPrivacyPage::sendFriendList },
			{ &PsnPrivacyPage::isActivityDirty,   &PsnPrivacyPage::sendActivity },
			{ &PsnPrivacyPage::isTrophyDirty,     &PsnPrivacyPage::sendTrophy },
			{ &PsnPrivacyPage::isMessageDirty,    &PsnPrivacyPage::sendMessage },
		};
		if (static_cast<SceUInt32>(s_privacySaveStep) >= 4u) {
			onSendComplete(0, false);
			return;
		}
		if ((this->*kSteps[s_privacySaveStep].isDirty)()) {
			(this->*kSteps[s_privacySaveStep].sendFn)(new SaveCallback(this));
		} else {
			++s_privacySaveStep;
			saveNextStep();
		}
	}

	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *widget)
	{
		if (sce_paf_strcmp(elementId, "friend_list_privacy") == 0)
			m_friendListPrivacy = sce_paf_atoi(value);
		if (sce_paf_strcmp(elementId, "activity_privacy") == 0)
			m_activityPrivacy = sce_paf_atoi(value);
		if (sce_paf_strcmp(elementId, "trophy_privacy") == 0)
			m_trophyPrivacy = sce_paf_atoi(value);
		if (sce_paf_strcmp(elementId, "friend_request") == 0)
			m_friendRequest = sce_paf_atoi(value);
		if (sce_paf_strcmp(elementId, "message_receive") == 0)
			m_messageReceive = sce_paf_atoi(value);

		if ((m_friendListPrivacy == 4 || m_friendListPrivacy == psnAccountManagerGetFriendPrivacy()) &&
		    (m_activityPrivacy == 4 || m_activityPrivacy == psnAccountManagerGetActivityPrivacy()) &&
		    (!psnAccountManagerHasTrophyPrivacy() || m_trophyPrivacy == 4 || m_trophyPrivacy == psnAccountManagerGetTrophyPrivacy()) &&
		    m_friendRequest == psnAccountManagerGetFriendRequest() &&
		    m_messageReceive == psnAccountManagerGetMessageReceive()) {
			disableSendButton();
		} else {
			enableSendButton();
		}
		return PsnFormPageBase::onPress(elementId, value, widget);
	}

	virtual SceInt32 onSend(void)
	{
		psnOpenBusyDialog();
		s_privacySaveStep = 0;
		saveNextStep();
		return 0;
	}

	SceInt32 m_friendListPrivacy; /* +0x4c */
	SceInt32 m_activityPrivacy;   /* +0x50 */
	SceInt32 m_trophyPrivacy;     /* +0x54 */
	SceInt32 m_friendRequest;     /* +0x58 */
	SceInt32 m_messageReceive;    /* +0x5c */
};

PsnPrivacyPage::PsnPrivacyPage()
	: PsnFormPageBase(),
	  m_friendListPrivacy(4), m_activityPrivacy(4), m_trophyPrivacy(4),
	  m_friendRequest(4), m_messageReceive(4)
{
}

} /* anonymous namespace */

PsnPageHandlerBase *psnCreatePrivacyPage(void)
{
	return new PsnPrivacyPage();
}
