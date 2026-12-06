/*
 * GriefReportData: singleton holding the converted SceNpGriefReport parameter
 * payload, report category, selected reason, and caller completion callback
 * (0x81004a18..0x81005737).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <std/string.h>
#include <common/string_util.h>
#include "grief_report_dialog.h"

using namespace paf;

GriefReportData *GriefReportData::s_instance = NULL;

int GriefReportData::SetGeneral(const GriefInputGeneral *src)
{
	m_category = GRIEF_CATEGORY_GENERAL;
	if (src == NULL || sce_paf_strlen(src->offenderNpId.handle.data) == 0)
		return GRIEF_DLG_ERR_INVALID_PARAM;

	if (m_general != NULL) {
		delete m_general;
		m_general = NULL;
	}
	m_general = new NpGriefSimpleReportParam();
	if (m_general == NULL)
		return GRIEF_DLG_ERR_NO_MEMORY;

	sce_paf_memset(m_general, 0, sizeof(NpGriefSimpleReportParam));
	string jid;
	griefNpIdToJid(&src->offenderNpId, &jid, false);
	if (jid.size() != 0)
		sce_paf_memcpy(m_general->offender, jid.c_str(), jid.size());

	if (src->message != NULL)
		sce_paf_memcpy(m_general->message, src->message, sizeof(src->message));
	sce_paf_memcpy(m_general->attachmentPath, src->attachPath, sizeof(src->attachPath));
	if (src->attachName != NULL)
		sce_paf_memcpy(m_general->attachmentName, src->attachName, sizeof(src->attachName));
	m_general->attachmentSize = src->attachSize;
	return 0;
}

int GriefReportData::SetGroupMessage(const GriefInputGroupMessage *src)
{
	m_category = GRIEF_CATEGORY_GROUP_MESSAGE;
	if (src == NULL ||
	    sce_paf_strlen(src->from.handle.data) == 0 ||
	    src->toCount <= 0 ||
	    sce_paf_strlen(src->to[0].handle.data) == 0 ||
	    src->messageId == NULL) {
		return GRIEF_DLG_ERR_INVALID_PARAM;
	}

	if (m_msg != NULL) {
		delete m_msg;
		m_msg = NULL;
	}
	m_msg = new NpGriefMsgReportParam();
	if (m_msg == NULL)
		return GRIEF_DLG_ERR_NO_MEMORY;

	sce_paf_memset(m_msg, 0, sizeof(NpGriefMsgReportParam));
	sce_paf_memcpy(m_msg->senderPsId, src->senderPsId, sizeof(src->senderPsId));
	sce_paf_memcpy(&m_msg->from, &src->from, sizeof(SceNpId));
	sce_paf_memcpy(m_msg->to, src->to, sizeof(SceNpId) * (size_t)src->toCount);
	m_msg->toCount = src->toCount;
	m_msg->date = src->date;
	sce_paf_memcpy(m_msg->messageId, src->messageId, sizeof(src->messageId));
	if (src->messageGroupId != NULL)
		sce_paf_memcpy(m_msg->messageGroupId, src->messageGroupId,
			       sizeof(src->messageGroupId));
	if (src->subject != NULL)
		sce_paf_memcpy(m_msg->subject, src->subject, sizeof(src->subject));
	if (src->body != NULL)
		sce_paf_memcpy(m_msg->body, src->body, sizeof(src->body));
	sce_paf_memcpy(m_msg->attachmentPath, src->attachPath, sizeof(src->attachPath));
	if (src->attachName != NULL)
		sce_paf_memcpy(m_msg->attachmentName, src->attachName, sizeof(src->attachName));
	m_msg->attachmentSize = src->attachSize;
	return 0;
}

int GriefReportData::SetActivity(const GriefInputActivity *src)
{
	m_category = GRIEF_CATEGORY_ACTIVITY;
	if (src == NULL || sce_paf_strlen(src->offender) == 0)
		return GRIEF_DLG_ERR_INVALID_PARAM;

	if (m_activity != NULL) {
		delete m_activity;
		m_activity = NULL;
	}
	m_activity = new NpGriefActivityReportParam();
	if (m_activity == NULL)
		return GRIEF_DLG_ERR_NO_MEMORY;

	sce_paf_memset(m_activity, 0, sizeof(NpGriefActivityReportParam));
	sce_paf_memcpy(m_activity->offender, src->offender, sizeof(src->offender));
	m_activity->date = src->date;
	sce_paf_memcpy(m_activity->owner, src->owner, sizeof(src->owner));
	m_activity->statusId = src->statusId;
	m_activity->commentId = src->commentId;
	if (src->comment != NULL)
		sce_paf_memcpy(m_activity->comment, src->comment, sizeof(src->comment));
	if (src->thread != NULL)
		sce_paf_memcpy(m_activity->thread, src->thread, sizeof(src->thread));
	return 0;
}

int GriefReportData::SetInvitation(const GriefInputInvitation *src)
{
	m_category = GRIEF_CATEGORY_INVITATION;
	if (src == NULL ||
	    sce_paf_strlen(src->from.handle.data) == 0 ||
	    src->toCount <= 0 ||
	    sce_paf_strlen(src->to[0].handle.data) == 0 ||
	    src->invitationId == NULL ||
	    src->message == NULL) {
		return GRIEF_DLG_ERR_INVALID_PARAM;
	}

	if (m_invite != NULL) {
		delete m_invite;
		m_invite = NULL;
	}
	m_invite = new NpGriefInvitationReportParam();
	if (m_invite == NULL)
		return GRIEF_DLG_ERR_NO_MEMORY;

	sce_paf_memset(m_invite, 0, sizeof(NpGriefInvitationReportParam));
	sce_paf_memcpy(&m_invite->from, &src->from, sizeof(SceNpId));
	sce_paf_memcpy(m_invite->to, src->to, sizeof(SceNpId) * (size_t)src->toCount);
	m_invite->toCount = src->toCount;
	m_invite->date = src->date;
	sce_paf_memcpy(m_invite->invitationId, src->invitationId, sizeof(src->invitationId));
	if (src->npTitleId != NULL)
		sce_paf_memcpy(m_invite->npTitleId, src->npTitleId, sizeof(src->npTitleId));
	if (src->npTitleName != NULL)
		sce_paf_memcpy(m_invite->npTitleName, src->npTitleName, sizeof(src->npTitleName));
	sce_paf_memcpy(m_invite->message, src->message, sizeof(src->message));
	if (src->sessionId != NULL)
		sce_paf_memcpy(m_invite->sessionId, src->sessionId, sizeof(src->sessionId));
	if (src->sessionName != NULL)
		sce_paf_memcpy(m_invite->sessionName, src->sessionName, sizeof(src->sessionName));
	if (src->sessionStatus != NULL)
		sce_paf_memcpy(m_invite->sessionStatus, src->sessionStatus,
			       sizeof(src->sessionStatus));
	sce_paf_memcpy(m_invite->attachmentPath, src->attachPath, sizeof(src->attachPath));
	if (src->attachName != NULL)
		sce_paf_memcpy(m_invite->attachmentName, src->attachName, sizeof(src->attachName));
	m_invite->attachmentSize = src->attachSize;
	return 0;
}

int GriefReportData::SetGameAlert(const GriefInputGameAlert *src)
{
	m_category = GRIEF_CATEGORY_GAME_ALERT;
	if (src == NULL ||
	    sce_paf_strlen(src->from.handle.data) == 0 ||
	    src->toCount <= 0 ||
	    sce_paf_strlen(src->to[0].handle.data) == 0 ||
	    src->messageId == NULL ||
	    src->message == NULL) {
		return GRIEF_DLG_ERR_INVALID_PARAM;
	}

	if (m_alert != NULL) {
		delete m_alert;
		m_alert = NULL;
	}
	m_alert = new NpGriefGameAlertReportParam();
	if (m_alert == NULL)
		return GRIEF_DLG_ERR_NO_MEMORY;

	sce_paf_memset(m_alert, 0, sizeof(NpGriefGameAlertReportParam));
	sce_paf_memcpy(m_alert->senderPsId, src->senderPsId, sizeof(src->senderPsId));
	sce_paf_memcpy(&m_alert->from, &src->from, sizeof(SceNpId));
	sce_paf_memcpy(m_alert->to, src->to, sizeof(SceNpId) * (size_t)src->toCount);
	m_alert->toCount = src->toCount;
	m_alert->date = src->date;
	sce_paf_memcpy(m_alert->messageId, src->messageId, sizeof(src->messageId));
	if (src->npTitleId != NULL)
		sce_paf_memcpy(m_alert->npTitleId, src->npTitleId, sizeof(src->npTitleId));
	if (src->npTitleName != NULL)
		sce_paf_memcpy(m_alert->npTitleName, src->npTitleName, sizeof(src->npTitleName));
	if (src->subject != NULL)
		sce_paf_memcpy(m_alert->subject, src->subject, sizeof(src->subject));
	sce_paf_memcpy(m_alert->message, src->message, sizeof(src->message));
	sce_paf_memcpy(m_alert->attachmentPath, src->attachPath, sizeof(src->attachPath));
	if (src->attachName != NULL)
		sce_paf_memcpy(m_alert->attachmentName, src->attachName, sizeof(src->attachName));
	m_alert->attachmentSize = src->attachSize;
	return 0;
}

NpGriefMsgReportParam *GriefReportData::GetGroupMessage()
{
	if (m_msg != NULL) {
		m_msg->category = m_category;
		m_msg->reason = m_reason;
	}
	return m_msg;
}

NpGriefActivityReportParam *GriefReportData::GetActivity()
{
	if (m_activity != NULL) {
		m_activity->category = m_category;
		m_activity->reason = m_reason;
	}
	return m_activity;
}

NpGriefSimpleReportParam *GriefReportData::GetGeneral()
{
	if (m_general != NULL) {
		m_general->category = m_category;
		m_general->reason = m_reason;
	}
	return m_general;
}

NpGriefInvitationReportParam *GriefReportData::GetInvitation()
{
	if (m_invite != NULL) {
		m_invite->category = m_category;
		m_invite->reason = m_reason;
	}
	return m_invite;
}

NpGriefGameAlertReportParam *GriefReportData::GetGameAlert()
{
	if (m_alert != NULL) {
		m_alert->category = m_category;
		m_alert->reason = m_reason;
	}
	return m_alert;
}

int GriefReportData::Notify(int status, int errCode)
{
	if (m_notifyCb != NULL)
		m_notifyCb(status, errCode, m_notifyArg);
	return 0;
}

void GriefReportData::SetReason(int index)
{
	switch (index) {
	case 0:  m_reason = 0;  break;
	case 1:  m_reason = 1;  break;
	case 2:  m_reason = 2;  break;
	case 3:  m_reason = 3;  break;
	case 4:  m_reason = 4;  break;
	case 5:  m_reason = 5;  break;
	case 6:  m_reason = 6;  break;
	case 7:  m_reason = 7;  break;
	case 8:  m_reason = 8;  break;
	case 9:  m_reason = 9;  break;
	case 10: m_reason = 10; break;
	case 11: m_reason = 11; break;
	case 12: m_reason = 12; break;
	default: break;
	}
}

void GriefReportData::GetTargetOnlineId(wstring *out)
{
	switch (s_instance->m_category) {
	case GRIEF_CATEGORY_GENERAL: {
		string jid(m_general->offender);
		size_t pos = jid.find('@');
		if (pos != string::npos)
			jid.resize(pos);
		common::String conv(jid);
		*out = conv.GetWString();
		break;
	}
	case GRIEF_CATEGORY_GROUP_MESSAGE:
		if (m_msg->from.handle.data != NULL) {
			string onlineId(m_msg->from.handle.data);
			common::String conv(onlineId);
			*out = conv.GetWString();
		}
		break;
	case GRIEF_CATEGORY_ACTIVITY: {
		string jid(m_activity->offender);
		size_t pos = jid.find('@');
		if (pos != string::npos)
			jid.resize(pos);
		common::String conv(jid);
		*out = conv.GetWString();
		break;
	}
	case GRIEF_CATEGORY_INVITATION:
		if (m_invite->from.handle.data != NULL) {
			string onlineId(m_invite->from.handle.data);
			common::String conv(onlineId);
			*out = conv.GetWString();
		}
		break;
	case GRIEF_CATEGORY_GAME_ALERT:
		if (m_alert->from.handle.data != NULL) {
			string onlineId(m_alert->from.handle.data);
			common::String conv(onlineId);
			*out = conv.GetWString();
		}
		break;
	default:
		break;
	}
}

void GriefReportData::GetAttachPath(string *out)
{
	switch (s_instance->m_category) {
	case GRIEF_CATEGORY_GENERAL:
		*out = (const char *)m_general->attachmentPath;
		break;
	case GRIEF_CATEGORY_GROUP_MESSAGE:
		*out = (const char *)m_msg->attachmentPath;
		break;
	case GRIEF_CATEGORY_ACTIVITY:
		*out = (const char *)m_activity->attachmentPath;
		break;
	case GRIEF_CATEGORY_INVITATION:
		*out = (const char *)m_invite->attachmentPath;
		break;
	case GRIEF_CATEGORY_GAME_ALERT:
		*out = (const char *)m_alert->attachmentPath;
		break;
	default:
		break;
	}
}

void GriefReportData::GetTargetNpId(SceNpId *out)
{
	switch (s_instance->m_category) {
	case GRIEF_CATEGORY_GENERAL:
		griefJidToNpId(out, m_general->offender, false);
		break;
	case GRIEF_CATEGORY_GROUP_MESSAGE:
		if (&m_msg->from != NULL)
			sce_paf_memcpy(out, &m_msg->from, sizeof(SceNpId));
		break;
	case GRIEF_CATEGORY_ACTIVITY:
		griefJidToNpId(out, m_activity->offender, false);
		break;
	case GRIEF_CATEGORY_INVITATION:
		if (&m_invite->from != NULL)
			sce_paf_memcpy(out, &m_invite->from, sizeof(SceNpId));
		break;
	case GRIEF_CATEGORY_GAME_ALERT:
		if (&m_alert->from != NULL)
			sce_paf_memcpy(out, &m_alert->from, sizeof(SceNpId));
		break;
	default:
		break;
	}
}

void GriefReportData::Create(GriefDialogNotifyCallback cb, void *arg)
{
	if (s_instance == NULL) {
		GriefReportData *data = new GriefReportData;
		if (data != NULL) {
			data->m_notifyCb = cb;
			data->m_notifyArg = arg;
			data->m_category = 0;
			data->m_reason = 0;
			data->m_msg = NULL;
			data->m_activity = NULL;
			data->m_general = NULL;
			data->m_invite = NULL;
			data->m_alert = NULL;
		}
		s_instance = data;
	}
}

void GriefReportData::Destroy()
{
	GriefReportData *data = s_instance;
	if (data != NULL) {
		if (data->m_msg != NULL) {
			delete data->m_msg;
			data->m_msg = NULL;
		}
		if (data->m_invite != NULL) {
			delete data->m_invite;
			data->m_invite = NULL;
		}
		if (data->m_alert != NULL) {
			delete data->m_alert;
			data->m_alert = NULL;
		}
		if (data->m_activity != NULL) {
			delete data->m_activity;
			data->m_activity = NULL;
		}
		if (data->m_general != NULL) {
			delete data->m_general;
			data->m_general = NULL;
		}
		delete data;
		s_instance = NULL;
	}
}
