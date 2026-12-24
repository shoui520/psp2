/*
 * PsnMailPlugin implementation (0x81000000..0x81000454).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <framework.h>
#include <widget/core/environment.h>
#include "psn_mail_main/psn_mail_plugin.h"
#include "common/include/mail_types.h"
#include "view/include/group_list_view.h"
#include "view/include/group_title_edit_view.h"
#include "view/include/header_footer_view.h"
#include "view/include/member_list_view.h"
#include "view/include/message_list_view.h"
#include "view/include/message_view.h"
#include "view/include/messaging_setting_view.h"
#include "view/include/online_id_input_view.h"
#include "view/include/recipient_view.h"
#include "view/include/root_view.h"
#include "view/include/sign_in_view.h"
#include "view/include/voice_message_view.h"

using namespace paf;
using namespace paf::common;

namespace mail {

PsnMailPlugin *PsnMailPlugin::s_instance = NULL;

PsnMailPlugin::PsnMailPlugin(Plugin *plugin)
	: MailPlugin(plugin)
{
}

PsnMailPlugin::~PsnMailPlugin()
{
}

int32_t PsnMailPlugin::Initialize()
{
	int32_t ret = MailPlugin::Initialize();
	if (ret != 0)
		return ret;

	paf::ui::Environment *env = Framework::Instance()->GetEnvironmentInstance();
	if (env != NULL && ScePafWidget_A6B659BB(env, 0)) {
		paf::ui::EntryRange range;
		range.m_first = 145;
		range.m_last = 150;
		ScePafWidget_094DF388(env, &range);
	}

	{
		intrusive_ptr<MailView> view(new RootView);
		if (view.get() == NULL)
			return MAIL_ERROR_GENERIC;
		m_viewStack->RegisterView(view);
	}
	{
		intrusive_ptr<MailView> view(new HeaderFooterView);
		if (view.get() == NULL)
			return MAIL_ERROR_GENERIC;
		m_viewStack->RegisterView(view);
	}
	{
		intrusive_ptr<MailView> view(new GroupListView);
		if (view.get() == NULL)
			return MAIL_ERROR_GENERIC;
		m_viewStack->RegisterView(view);
	}
	{
		intrusive_ptr<MailView> view(new RecipientView);
		if (view.get() == NULL)
			return MAIL_ERROR_GENERIC;
		m_viewStack->RegisterView(view);
	}
	{
		intrusive_ptr<MailView> view(new OnlineIdInputView);
		if (view.get() == NULL)
			return MAIL_ERROR_GENERIC;
		m_viewStack->RegisterView(view);
	}
	{
		intrusive_ptr<MailView> view(new MemberListView);
		if (view.get() == NULL)
			return MAIL_ERROR_GENERIC;
		m_viewStack->RegisterView(view);
	}
	{
		intrusive_ptr<MailView> view(new MessageListView);
		if (view.get() == NULL)
			return MAIL_ERROR_GENERIC;
		m_viewStack->RegisterView(view);
	}
	{
		intrusive_ptr<MailView> view(new MessageView);
		if (view.get() == NULL)
			return MAIL_ERROR_GENERIC;
		m_viewStack->RegisterView(view);
	}
	{
		intrusive_ptr<MailView> view(new MessagingSettingView);
		if (view.get() == NULL)
			return MAIL_ERROR_GENERIC;
		m_viewStack->RegisterView(view);
	}
	{
		intrusive_ptr<MailView> view(new SignInView);
		if (view.get() == NULL)
			return MAIL_ERROR_GENERIC;
		m_viewStack->RegisterView(view);
	}
	{
		intrusive_ptr<MailView> view(new GroupTitleEditView);
		if (view.get() == NULL)
			return MAIL_ERROR_GENERIC;
		m_viewStack->RegisterView(view);
	}
	{
		intrusive_ptr<MailView> view(new VoiceMessageView);
		if (view.get() == NULL)
			return MAIL_ERROR_GENERIC;
		m_viewStack->RegisterView(view);
	}

	m_eventMgr.PostMainEvent(11, 2, 0, intrusive_ptr<RefObj>(NULL));
	m_eventMgr.PostMainEvent(11, 1, 0, intrusive_ptr<RefObj>(NULL));
	return 0;
}

int32_t PsnMailPlugin::Finalize()
{
	int32_t ret = MailPlugin::Finalize();
	if (ret == 0)
		return 0;
	return ret;
}

void PsnMailPlugin::OnMainThreadTick()
{
}

PsnMailPlugin *PsnMailPlugin::GetInstance()
{
	return s_instance;
}

} /* namespace mail */
