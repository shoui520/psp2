/*
 * MailTask subclasses Batch A (0x81042758..0x81044E08):
 *   AddMemberTask, ChangeGroupTitleTask, FetchIntervalSettingTask,
 *   CreateThumbnailTask, CheckNotifySettingTask, GetGameDataDetailTask,
 *   GetMessageDetailTask, GetSessionDetailTask.
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <graphics/surface/surface.h>
#include <image/image.h>
#include "controller/include/mail_tasks.h"
#include "common/include/mail_dialog.h"
#include "common/include/mail_types.h"
#include "common/include/util.h"
#include "data/include/message_info.h"
#include "data/include/session_invite_detail.h"
#include "manager/include/account.h"
#include "manager/include/address_map.h"
#include "manager/include/group_info.h"
#include "manager/include/mail_request_mgr.h"
#include "manager/include/game_data_request_mgr.h"
#include "manager/include/network_mgr.h"
#include "manager/include/session_request_mgr.h"
#include "picture_file_creator.h"

using namespace paf;
using namespace paf::common;

extern "C" {
int32_t sceSysmoduleLoadModuleInternal(uint32_t id);
int32_t sceSysmoduleUnloadModuleInternal(uint32_t id);
int32_t sceRegMgrGetKeysInfo(const char *category, void *info, int32_t count);
int32_t sceRegMgrGetKeyInt(const char *category, const char *name, int32_t *outVal);
int32_t sceRegMgrSetKeyInt(const char *category, const char *name, int32_t val);
int32_t sceTriggerUtilGetSystemAppInfo(const char *appId, int32_t lang, void *outInfo, int32_t flags);
}

namespace mail {

struct RegMgrKeyInfo {
	uint32_t size;
	const char *name;
	uint16_t error;
	uint16_t type;
	uint32_t bufSize;
};

/* does the registry have the key */
static inline int32_t CheckRegistryKey(const char *category, const char *name)
{
	RegMgrKeyInfo info = { sizeof(info), name, 0, 0, 0 };

	if (sceRegMgrGetKeysInfo(category, &info, 1) != 0)
		return MAIL_ERROR_GENERIC;
	if (info.error != 0)
		return MAIL_ERROR_GENERIC;
	return 0;
}

/* ============================================================================
 * AddMemberTask (0x81042758..0x810429D6)
 * ============================================================================ */

int32_t AddMemberTask::Submit(intrusive_ptr<GroupInfo> group,
			      const paf::vector<paf::string> &memberIds)
{
	AddMemberTask *task = new AddMemberTask(group, memberIds);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;
	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

AddMemberTask::~AddMemberTask()
{
}

int32_t AddMemberTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &,
				      intrusive_ptr<MailTask>)
{
	return 0;
}

int32_t AddMemberTask::Execute(intrusive_ptr<MailEvent> event)
{
	int32_t ret = 0;
	uint64_t groupId = m_targetGroup->m_groupId;
	paf::vector<const char *> members;

	for (size_t i = 0; i < m_memberIds.size(); ++i) {
		if (!(m_memberIds[i] ==
		      PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress()->m_onlineId))
			members.push_back(m_memberIds[i].c_str());
	}

	uint64_t newGroupId;
	int32_t result = PsnMailPlugin::GetInstance()->m_mailRequestMgr.AddGroupMembers(
		groupId, &members[0], members.size(), &newGroupId);
	if (result < 0) {
		ret = MAIL_ERROR_GENERIC;
		if (result == msg_api::MSG_API_ERROR_CHAT_RESTRICTED)
			ret = MAIL_ERROR_CHAT_RESTRICTED;
	} else {
		event->m_valueB = newGroupId;
	}
	return ret;
}

/* ============================================================================
 * ChangeGroupTitleTask (0x810429D6..0x81042BBE)
 * ============================================================================ */

int32_t ChangeGroupTitleTask::Submit(intrusive_ptr<GroupInfo> group,
				     const wchar_t *title)
{
	ChangeGroupTitleTask *task = new ChangeGroupTitleTask(group, title);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;
	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

ChangeGroupTitleTask::~ChangeGroupTitleTask()
{
}

int32_t ChangeGroupTitleTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &,
				      intrusive_ptr<MailTask>)
{
	return 0;
}

int32_t ChangeGroupTitleTask::Execute(intrusive_ptr<MailEvent>)
{
	int32_t ret = 0;
	int32_t result = PsnMailPlugin::GetInstance()->m_mailRequestMgr.UpdateGroupTitle(
		m_targetGroup->m_groupId, m_title.c_str());
	if (result < 0) {
		ret = MAIL_ERROR_GENERIC;
		if (result == msg_api::MSG_API_ERROR_CHAT_RESTRICTED)
			ret = MAIL_ERROR_CHAT_RESTRICTED;
	} else {
		m_targetGroup->SetTitle(m_title);
	}
	return ret;
}

/* ============================================================================
 * FetchIntervalSettingTask (0x81042BBE..0x81042F28)
 * ============================================================================ */

int32_t FetchIntervalSettingTask::Submit(bool isWrite, int32_t intervalIndex)
{
	FetchIntervalSettingTask *task = new FetchIntervalSettingTask(isWrite, intervalIndex);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;
	PsnMailPlugin::GetInstance()->m_miscTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

FetchIntervalSettingTask::~FetchIntervalSettingTask()
{
}

int32_t FetchIntervalSettingTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &queue,
						 intrusive_ptr<MailTask> currentTask)
{
	return ReplaceSameTasks(this, queue, currentTask);
}

int32_t FetchIntervalSettingTask::WriteSetting()
{
	int32_t minutes = 0;

	switch (m_intervalIndex) {
	case 1:
		minutes = 15;
		break;
	case 2:
		minutes = 30;
		break;
	case 3:
		minutes = 60;
		break;
	}

	int32_t ret = CheckRegistryKey("/CONFIG/NP2/PSNMSG", "fetch_interval");
	if (ret == 0) {
		int32_t regRet = sceRegMgrSetKeyInt("/CONFIG/NP2/PSNMSG", "fetch_interval", minutes);
		if (regRet != 0) {
			shellRegMgrLogError(regRet, 1);
			ret = MAIL_ERROR_GENERIC;
		}
	}
	return ret;
}

int32_t FetchIntervalSettingTask::ReadSetting(int32_t *outIndex)
{
	int32_t minutes = 0;

	int32_t ret = CheckRegistryKey("/CONFIG/NP2/PSNMSG", "fetch_interval");
	if (ret == 0) {
		int32_t regRet = sceRegMgrGetKeyInt("/CONFIG/NP2/PSNMSG", "fetch_interval", &minutes);
		if (regRet != 0) {
			shellRegMgrLogError(regRet, 1);
			ret = MAIL_ERROR_GENERIC;
		} else {
			switch (minutes) {
			case 0:
				*outIndex = 0;
				break;
			case 15:
				*outIndex = 1;
				break;
			case 30:
				*outIndex = 2;
				break;
			case 60:
				*outIndex = 3;
				break;
			default:
				*outIndex = 0;
				m_intervalIndex = 0;
				ret = WriteSetting();
				break;
			}
		}
	}
	return ret;
}

int32_t FetchIntervalSettingTask::Execute(intrusive_ptr<MailEvent> event)
{
	int32_t idx = 4;
	int32_t ret = m_isWrite ? WriteSetting() : ReadSetting(&idx);
	event->m_valueB = (int64_t)idx;
	return ret;
}

/* ============================================================================
 * CreateThumbnailTask (0x81042F28..0x81043CF0)
 * ============================================================================ */

int32_t CreateThumbnailTask::Submit(intrusive_ptr<MessageInfo> msg, uint32_t viewId)
{
	if (msg.get() == NULL)
		return MAIL_ERROR_GENERIC;
	if (msg->m_thumbnailKey.size() != 0)
		return 0;

	intrusive_ptr<MessageDetail> detail =
		PsnMailPlugin::GetInstance()->GetAccount()->GetMessageDetail(msg->m_key, false);
	if (detail.get() == NULL)
		return MAIL_ERROR_GENERIC;

	CreateThumbnailTask *task =
		new CreateThumbnailTask(msg, detail->GetAttachmentPath(), viewId);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;
	PsnMailPlugin::GetInstance()->m_miscTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

CreateThumbnailTask::~CreateThumbnailTask()
{
}

int32_t CreateThumbnailTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &,
				      intrusive_ptr<MailTask>)
{
	return 0;
}

SharedPtr<image::Image> CreateThumbnailTask::DecodeAndResize(paf::string path,
							     int32_t *outW,
							     int32_t *outH)
{
	SharedPtr<image::Image> src = image::Image::Open(path.c_str(), NULL,
							 image::ImageFormat_None, 0, 0);
	if (src.get() == NULL)
		return SharedPtr<image::Image>();

	image::ImageExtent orig = src->GetOriginalExtent();
	ImageMode mode = src->GetMode();

	image::ImageRect square;
	square.origin.x = 0;
	square.origin.y = 0;
	square.extent.w = 0;
	square.extent.h = 0;

	if (orig.w > orig.h) {
		square.extent.w = orig.h;
		square.extent.h = orig.h;
		square.origin.x = (orig.w - orig.h) / 2;
		square.origin.y = 0;
	} else if (orig.w < orig.h) {
		square.extent.w = orig.w;
		square.extent.h = orig.w;
		square.origin.x = 0;
		square.origin.y = (orig.h - orig.w) / 2;
	}

	if (orig.w != orig.h) {
		if (!src->SetDecSubRect(square))
			return SharedPtr<image::Image>();
	}

	image::ImageExtent size;
	size.w = 96;
	size.h = 96;

	SharedPtr<image::Image> converted;
	SharedPtr<image::Image> resized;
	if (mode == ImageMode_RGBA8888) {
		if (!src->SetDecExtent(size, static_cast<image::ImageResizeType>(8)))
			return SharedPtr<image::Image>();
		resized = src;
	} else {
		converted = src->ConvertMode(ImageMode_RGBA8888,
					     static_cast<image::ImageConvertModeType>(0));
		if (converted.get() == NULL)
			return SharedPtr<image::Image>();
		resized = converted->Resize(size, static_cast<image::ImageResizeType>(8));
	}
	if (resized.get() == NULL)
		return SharedPtr<image::Image>();

	SharedPtr<image::Image> thumbnail = resized;
	SharedPtr<image::Image> result = thumbnail;
	*outW = 96;
	*outH = 96;
	if (!result->Load(true))
		return SharedPtr<image::Image>();
	return result;
}

int32_t CreateThumbnailTask::CreateAndSaveThumbnail()
{
	if (m_message.get() == NULL || m_srcPath.size() == 0)
		return MAIL_ERROR_GENERIC;
	if (m_message->m_thumbnailKey.size() != 0)
		return 0;

	int32_t width;
	int32_t height;
	SharedPtr<image::Image> image = DecodeAndResize(m_srcPath, &width, &height);
	if (image.get() == NULL)
		return MAIL_ERROR_GENERIC;

	int32_t ret = MAIL_ERROR_GENERIC;
	PictureSourceInfo frame;
	PictureSourceInfo picture;
	PictureEncodeConfig config;
	PictureWorkSize workSize;
	PictureCreateInput input;
	PictureCreateOutput output;

	intrusive_ptr<graph::Surface> frameSurface =
		PsnMailPlugin::GetInstance()->m_plugin->GetTexture(IDParam(0xA2B95314u));
	frame.pixelBuffer = frameSurface->Lock(0);
	frame.width = frameSurface->GetWidth();
	frame.height = frameSurface->GetHeight();
	frame.pitchBytes = frameSurface->GetStride();
	frame.pixelFormat = ImageMode_RGBA8888;
	frame.reserved = 0;

	picture.pixelBuffer = image->ToBuffer(true).buff;
	picture.width = width;
	picture.height = height;
	picture.pitchBytes = image->GetMemPitch(0);
	picture.pixelFormat = ImageMode_RGBA8888;
	picture.reserved = 0;

	config.source = &frame;
	config.overlay = &picture;
	config.outputFormat = 0;
	config.outputFlags = 0;
	config.jpegCompressionRatio = 64;
	pictureFileCreatorGetWorkSize(&config, &workSize);

	output.outputBuffer = NULL;
	output.outputBufferSize = 0;
	output.outputFilePath = NULL;
	output.ioBufferSize = 0;
	output.workMemory = NULL;
	output.workMemorySize = 0;
	output.thumbTempPath = NULL;
	output.thumbIoBufferSize = 0;
	if (workSize.outputBufferSize != 0) {
		output.outputBuffer = sce_paf_malloc(workSize.outputBufferSize);
		if (output.outputBuffer != NULL)
			output.outputBufferSize = workSize.outputBufferSize;
	}
	if (workSize.workMemorySize != 0) {
		output.workMemory = sce_paf_memalign(16, workSize.workMemorySize);
		if (output.workMemory != NULL)
			output.workMemorySize = workSize.workMemorySize;
	}

	input.config = &config;
	input.exif = NULL;
	input.cancelFunc = NULL;
	input.cancelUserData = NULL;

	pictureFileCreatorInit();
	int32_t size = pictureFileCreatorCreate(&input, &output);
	if (output.workMemory != NULL) {
		sce_paf_free(output.workMemory);
		output.workMemory = NULL;
	}
	frameSurface->Unlock();

	if (size > 0) {
		if (PsnMailPlugin::GetInstance()->m_mailRequestMgr.UploadThumbnail(
			    m_message, output.outputBuffer, size) == 0)
			ret = 0;
		else
			ret = MAIL_ERROR_GENERIC;
	}
	if (output.outputBuffer != NULL) {
		sce_paf_free(output.outputBuffer);
		output.outputBuffer = NULL;
	}
	return ret;
}

int32_t CreateThumbnailTask::Execute(intrusive_ptr<MailEvent>)
{
	return CreateAndSaveThumbnail();
}

bool CreateThumbnailTask::IsBlockingTask() const
{
	return false;
}

/* ============================================================================
 * CheckNotifySettingTask (0x81043CF0..0x81043E6E)
 * ============================================================================ */

int32_t CheckNotifySettingTask::Submit()
{
	CheckNotifySettingTask *task = new CheckNotifySettingTask();
	if (task == NULL)
		return MAIL_ERROR_GENERIC;
	PsnMailPlugin::GetInstance()->m_miscTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

CheckNotifySettingTask::~CheckNotifySettingTask()
{
}

int32_t CheckNotifySettingTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &,
				      intrusive_ptr<MailTask>)
{
	return 0;
}

int32_t CheckNotifySettingTask::Execute(intrusive_ptr<MailEvent> event)
{
	if (sceSysmoduleLoadModuleInternal(0x20u) < 0)
		return MAIL_ERROR_GENERIC;

	int32_t lang = 0;
	int32_t ret = sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &lang);
	if (ret != 0) {
		ReportRegError(ret, 1);
		sceSysmoduleUnloadModuleInternal(0x20u);
		return MAIL_ERROR_GENERIC;
	}

	uint8_t appInfo[0x602];
	sce_paf_memset(appInfo, 0, sizeof(appInfo));
	if (sceTriggerUtilGetSystemAppInfo("SHELL0004", lang, appInfo, 0) != 0) {
		sceSysmoduleUnloadModuleInternal(0x20u);
		return MAIL_ERROR_GENERIC;
	}

	event->m_valueB = (int64_t)appInfo[1536];
	if (sceSysmoduleUnloadModuleInternal(0x20u) < 0)
		return MAIL_ERROR_GENERIC;
	return 0;
}

/* ============================================================================
 * GetGameDataDetailTask (0x81043E6E..0x810441EE)
 * ============================================================================ */

int32_t GetGameDataDetailTask::Submit(intrusive_ptr<MessageInfo> msg)
{
	GetGameDataDetailTask *task = new GetGameDataDetailTask(msg);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;

	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		56, 0, 0, intrusive_ptr<RefObj>(NULL));
	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

GetGameDataDetailTask::~GetGameDataDetailTask()
{
}

int32_t GetGameDataDetailTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &queue,
					      intrusive_ptr<MailTask> currentTask)
{
	return ReplaceSameTasks(this, queue, currentTask);
}

int32_t GetGameDataDetailTask::Execute(intrusive_ptr<MailEvent>)
{
	RefObj *updateTime = NULL;
	if (m_canceled) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			57, 0, 0, intrusive_ptr<RefObj>(NULL));
		return MAIL_ERROR_ABORTED;
	}

	int32_t ret = PsnMailPlugin::GetInstance()->m_gameDataRequestMgr.RequestDetail(
		&m_requestId, m_message->GetMessageId());
	if (ret == 0)
		updateTime = new ValueBox<paf::wstring>(FormatCurrentDateTime());

	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(57, ret, 0, intrusive_ptr<RefObj>(updateTime));
	return ret;
}

void GetGameDataDetailTask::Cancel()
{
	PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
		60, (int64_t)m_requestId, 0, intrusive_ptr<RefObj>(NULL));
	MailTask::Cancel();
}

bool GetGameDataDetailTask::IsBlockingTask() const
{
	return true;
}

/* ============================================================================
 * GetMessageDetailTask (0x810441EE..0x81044892)
 * ============================================================================ */

intrusive_ptr<MailTask> GetMessageDetailTask::Submit(intrusive_ptr<MessageInfo> msg)
{
	GetMessageDetailTask *task = new GetMessageDetailTask(msg);
	if (task == NULL)
		return intrusive_ptr<MailTask>(NULL);
	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return intrusive_ptr<MailTask>(task);
}

GetMessageDetailTask::~GetMessageDetailTask()
{
}

int32_t GetMessageDetailTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &queue,
					     intrusive_ptr<MailTask> currentTask)
{
	return ReplaceSameTasks(this, queue, currentTask);
}

int32_t GetMessageDetailTask::FetchBodyIfNeeded(intrusive_ptr<MessageDetail> detail)
{
	if (m_message.get() == NULL)
		return MAIL_ERROR_GENERIC;

	MailRequestManager *requestMgr = &PsnMailPlugin::GetInstance()->m_mailRequestMgr;
	int32_t ret = 0;
	if (m_canceled)
		return MAIL_ERROR_ABORTED;

	switch (m_message->m_messageKind) {
	case 3:
	case 15:
	case 16:
	case 17:
	case 18:
	case 19:
	case 22:
		ret = requestMgr->LoadTextAttachment(detail);
		if (ret < 0)
			ret = MAIL_ERROR_GENERIC;
		break;
	default:
		break;
	}
	return ret;
}

int32_t GetMessageDetailTask::RunFetch(intrusive_ptr<MailEvent>)
{
	if (m_message.get() == NULL)
		return MAIL_ERROR_GENERIC;

	intrusive_ptr<MessageDetail> current =
		PsnMailPlugin::GetInstance()->GetAccount()->GetMessageDetail(
			PsnMailPlugin::GetInstance()->GetAccount()->m_currentMessageKey, false);
	if (current.get() != NULL) {
		current->SetBodyText(L"");
		current->SetState(0);
	}

	intrusive_ptr<MessageDetail> detail =
		PsnMailPlugin::GetInstance()->GetAccount()->GetMessageDetail(m_message->m_key, true);
	if (detail.get() == NULL)
		return MAIL_ERROR_GENERIC;
	if (detail->m_state == 1)
		return MAIL_ERROR_ABORTED;

	detail->Reset();
	detail->SetState(1);

	int32_t ret = PsnMailPlugin::GetInstance()->m_mailRequestMgr.DownloadAttachment(
		&m_requestId, m_message, true);
	if (ret == msg_api::MSG_API_ERROR_CANCELED) {
		detail->SetState(0);
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			29, ret, 0, m_message);
		return MAIL_ERROR_ABORTED;
	} else if (ret == msg_api::MSG_API_ERROR_INVALID_ATTACHMENT) {
		detail->SetState(0);
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			29, ret, 0, m_message);
		return MAIL_ERROR_INVALID_FILE;
	} else if (ret < 0) {
		detail->SetState(0);
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			29, ret, 0, m_message);
		return MAIL_ERROR_GENERIC;
	}

	ret = FetchBodyIfNeeded(detail);
	if (ret == 0)
		detail->SetState(2);
	else if (ret == static_cast<int32_t>(MAIL_ERROR_NOT_FOUND))
		detail->SetState(5);
	else
		detail->SetState(0);

	if (PsnMailPlugin::GetInstance()->GetAccount()->m_currentMessageKey == m_message->m_key) {
		if (m_message->m_messageKind == 2 || m_message->m_messageKind == 4 ||
		    m_message->m_messageKind == 5) {
			if (ret != 0)
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					
			29, ret, 0, m_message);
		} else {
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			29, ret, 0, m_message);
		}
	}
	return ret;
}

int32_t GetMessageDetailTask::Execute(intrusive_ptr<MailEvent> event)
{
	int32_t ret = RunFetch(event);

	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(57, ret, 1, intrusive_ptr<RefObj>(NULL));
	return ret;
}

void GetMessageDetailTask::Cancel()
{
	PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
		61, (int64_t)m_requestId, 0, intrusive_ptr<RefObj>(NULL));
	MailTask::Cancel();
}

bool GetMessageDetailTask::IsBlockingTask() const
{
	return !m_canceled;
}

/* ============================================================================
 * GetSessionDetailTask (0x81044892..0x81044E08)
 * ============================================================================ */

int32_t GetSessionDetailTask::Submit(intrusive_ptr<MessageInfo> msg,
				     const paf::string &sessionId)
{
	GetSessionDetailTask *task = new GetSessionDetailTask(msg, sessionId);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;

	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		56, 0, 0, intrusive_ptr<RefObj>(NULL));
	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

GetSessionDetailTask::~GetSessionDetailTask()
{
}

int32_t GetSessionDetailTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &queue,
					     intrusive_ptr<MailTask> currentTask)
{
	return ReplaceSameTasks(this, queue, currentTask);
}

int32_t GetSessionDetailTask::Execute(intrusive_ptr<MailEvent>)
{
	if (!(m_paramStr == "")) {
		intrusive_ptr<SessionInviteDetail> session =
			PsnMailPlugin::GetInstance()->GetAccount()->GetSessionDetail();
		if (session.get() != NULL && !(m_paramStr == session->m_sessionId))
			MailTask::Cancel();
	}

	RefObj *updateTime = NULL;
	if (m_canceled) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			57, 0, 0, intrusive_ptr<RefObj>(NULL));
		return MAIL_ERROR_ABORTED;
	}

	int32_t ret = PsnMailPlugin::GetInstance()->m_sessionRequestMgr.RequestInvitationDetail(
		&m_requestId, m_message->GetMessageId());
	if (ret == 0) {
		if (!m_canceled) {
			intrusive_ptr<SessionInviteDetail> session =
				PsnMailPlugin::GetInstance()->GetAccount()->GetSessionDetail();
			if (session.get() != NULL && !m_message->IsPartyInvitation()) {
				SharedPtr<File> image =
					PsnMailPlugin::GetInstance()->m_sessionRequestMgr.RequestSessionImage(
						&m_requestId, session->GetSessionId());
				session->SetSessionImage(image);
			}
		}
		updateTime = new ValueBox<paf::wstring>(FormatCurrentDateTime());
	}

	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(57, ret, 0, intrusive_ptr<RefObj>(updateTime));
	return ret;
}

void GetSessionDetailTask::Cancel()
{
	PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
		59, (int64_t)m_requestId, 0, intrusive_ptr<RefObj>(NULL));
	MailTask::Cancel();
}

bool GetSessionDetailTask::IsBlockingTask() const
{
	return true;
}

} /* namespace mail */
