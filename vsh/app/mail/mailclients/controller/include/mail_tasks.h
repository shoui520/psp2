/*
 * MailTask subclasses for ScePsnMail (0x81042758..0x81047980, 0x81047FCE..0x8104A66C).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_CONTROLLER_MAIL_TASKS_H
#define VSH_APP_MAIL_MAILCLIENTS_CONTROLLER_MAIL_TASKS_H

#include <stdint.h>
#include <std/list>
#include <std/memory>
#include <std/string>
#include <std/vector>
#include <common/ref_obj.h>
#include <common/shared_ptr.h>
#include <image/image.h>
#include "controller/include/task_mgr.h"
#include "controller/include/mail_event.h"
#include "data/include/message_info.h"
#include "manager/include/group_info.h"

namespace mail {

/* drops the queued tasks that do the same work as a new one, and cancels the running one */
static inline int32_t ReplaceSameTasks(MailTask *task,
				       paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> &currentTask)
{
	paf::list<paf::intrusive_ptr<MailTask> >::iterator it = queue.begin();
	while (it != queue.end()) {
		paf::intrusive_ptr<MailTask> queued = *it;
		if (task->IsSameTask(queued))
			it = queue.erase(it);
		else
			++it;
	}
	if (task->IsSameTask(currentTask))
		currentTask->Cancel();
	return 0;
}

/* Task 0x0F: AddMemberTask (0x81042758..0x810429D6, 76B) */
class AddMemberTask : public MailTask {
public:
	AddMemberTask(paf::intrusive_ptr<GroupInfo> group,
				     const paf::vector<paf::string> &memberIds)
		: MailTask()
		, m_targetGroup()
		, m_memberIds()
	{
		m_targetGroup = group;
		m_memberIds = memberIds;
	}
	virtual ~AddMemberTask();

	virtual int32_t GetTaskType() const { return 0x0F; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);

	static int32_t Submit(paf::intrusive_ptr<GroupInfo> group,
			      const paf::vector<paf::string> &memberIds);

	paf::intrusive_ptr<GroupInfo> m_targetGroup;	/* +0x38 */
	paf::vector<paf::string> m_memberIds;		/* +0x3C (16B) */
};

/* Task 0x10: ChangeGroupTitleTask (0x810429D6..0x81042BBE, 72B) */
class ChangeGroupTitleTask : public MailTask {
public:
	ChangeGroupTitleTask(paf::intrusive_ptr<GroupInfo> group,
						   const wchar_t *title)
		: MailTask()
		, m_targetGroup()
		, m_title()
	{
		m_targetGroup = group;
		m_title = title;
	}
	virtual ~ChangeGroupTitleTask();

	virtual int32_t GetTaskType() const { return 0x10; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);

	static int32_t Submit(paf::intrusive_ptr<GroupInfo> group,
			      const wchar_t *title);

	paf::intrusive_ptr<GroupInfo> m_targetGroup;	/* +0x38 */
	paf::wstring m_title;				/* +0x3C (12B) */
};

/* Task 0x0C: FetchIntervalSettingTask (0x81042BBE..0x81042F28, 60B) */
class FetchIntervalSettingTask : public MailTask {
public:
	FetchIntervalSettingTask(bool isWrite, int32_t intervalIndex)
		: MailTask()
		, m_isWrite(isWrite)
		, m_intervalIndex(intervalIndex)
	{
	}
	virtual ~FetchIntervalSettingTask();

	virtual int32_t GetTaskType() const { return 0x0C; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);

	static int32_t Submit(bool isWrite, int32_t intervalIndex);
	int32_t WriteSetting();
	int32_t ReadSetting(int32_t *outIndex);

	bool m_isWrite;					/* +0x35 */
	int32_t m_intervalIndex;			/* +0x38 */
};

/* Task 0x06: CreateThumbnailTask (0x81042F28..0x81043CF0, 72B) */
class CreateThumbnailTask : public MailTask {
public:
	CreateThumbnailTask(paf::intrusive_ptr<MessageInfo> msg,
						 paf::string srcPath, uint32_t viewId)
		: MailTask()
		, m_srcPath()
	{
		m_message = msg;
		m_srcPath = srcPath;
		m_viewId = viewId;
	}
	virtual ~CreateThumbnailTask();

	virtual int32_t GetTaskType() const { return 0x06; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);
	virtual bool IsBlockingTask() const;

	static int32_t Submit(paf::intrusive_ptr<MessageInfo> msg, uint32_t viewId);
	paf::common::SharedPtr<paf::image::Image> DecodeAndResize(paf::string path,
								  int32_t *outW,
								  int32_t *outH);
	int32_t CreateAndSaveThumbnail();

	paf::string m_srcPath;				/* +0x38 (12B) */
	uint32_t m_viewId;				/* +0x44 */
};

/* Task 0x0D: CheckNotifySettingTask (0x81043CF0..0x81043E6E, 56B) */
class CheckNotifySettingTask : public MailTask {
public:
	CheckNotifySettingTask()
		: MailTask()
	{
	}
	virtual ~CheckNotifySettingTask();

	virtual int32_t GetTaskType() const { return 0x0D; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);

	static int32_t Submit();
};

/* Task 0x12: GetGameDataDetailTask (0x81043E6E..0x810441EE, 56B) */
class GetGameDataDetailTask : public MailTask {
public:
	explicit GetGameDataDetailTask(paf::intrusive_ptr<MessageInfo> msg)
		: MailTask()
	{
		m_message = msg;
	}
	virtual ~GetGameDataDetailTask();

	virtual int32_t GetTaskType() const { return 0x12; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);
	virtual void Cancel();
	virtual bool IsBlockingTask() const;

	static int32_t Submit(paf::intrusive_ptr<MessageInfo> msg);
};

/* Task 0x04: GetMessageDetailTask (0x810441EE..0x81044892, 56B) */
class GetMessageDetailTask : public MailTask {
public:
	explicit GetMessageDetailTask(paf::intrusive_ptr<MessageInfo> msg)
		: MailTask()
	{
		m_message = msg;
	}
	virtual ~GetMessageDetailTask();

	virtual int32_t GetTaskType() const { return 0x04; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);
	virtual void Cancel();
	virtual bool IsBlockingTask() const;

	static paf::intrusive_ptr<MailTask> Submit(paf::intrusive_ptr<MessageInfo> msg);
	int32_t FetchBodyIfNeeded(paf::intrusive_ptr<MessageDetail> detail);
	int32_t RunFetch(paf::intrusive_ptr<MailEvent> event);
};

/* Task 0x11: GetSessionDetailTask (0x81044892..0x81044E08, 56B) */
class GetSessionDetailTask : public MailTask {
public:
	GetSessionDetailTask(paf::intrusive_ptr<MessageInfo> msg,
						   paf::string sessionId)
		: MailTask()
	{
		m_message = msg;
		m_paramStr = sessionId;
	}
	virtual ~GetSessionDetailTask();

	virtual int32_t GetTaskType() const { return 0x11; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);
	virtual void Cancel();
	virtual bool IsBlockingTask() const;

	static int32_t Submit(paf::intrusive_ptr<MessageInfo> msg,
			      const paf::string &sessionId);
};

/* Task 0x0A: GriefReportTask (0x81044E08..0x81046114, 56B) */
class GriefReportTask : public MailTask {
public:
	GriefReportTask(paf::intrusive_ptr<GroupInfo> group,
					 paf::intrusive_ptr<MessageInfo> msg)
		: MailTask()
	{
		m_group = group;
		m_message = msg;
	}
	virtual ~GriefReportTask();

	virtual int32_t GetTaskType() const { return 0x0A; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);
	virtual bool IsSameTask(paf::intrusive_ptr<MailTask> other) const;

	static paf::intrusive_ptr<MailTask> Submit(paf::intrusive_ptr<GroupInfo> group,
						   paf::intrusive_ptr<MessageInfo> msg);
	int32_t ReportNormalMessage();
	int32_t ReportGameDataMessage();
	int32_t ReportInvitationMessage();
};

/* Task 0x01: InitAccountTask (0x81046114..0x8104658C, 56B) */
class InitAccountTask : public MailTask {
public:
	InitAccountTask()
		: MailTask()
	{
	}
	virtual ~InitAccountTask();

	virtual int32_t GetTaskType() const { return 0x01; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);
	virtual bool IsBlockingTask() const;

	static int32_t Submit();
};

/* Task 0x13: TitleSearchTask (0x8104658C..0x81047980, 104B) */
class TitleSearchTask : public MailTask {
public:
	explicit TitleSearchTask(paf::intrusive_ptr<MessageInfo> msg)
		: MailTask()
		, m_locale(1)
		, m_mutex("SceGrpMsgTitleSearchRequest", 0)
		, m_webReqId(-1)
		, m_sessionReqId(-1)
	{
		m_message = msg;
	}
	virtual ~TitleSearchTask();

	virtual int32_t GetTaskType() const { return 0x13; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);
	virtual void Cancel();

	static int32_t Submit(paf::intrusive_ptr<MessageInfo> msg);
	static void AbortWebApiAndSession(int32_t webReqId, int32_t sessionReqId);
	int32_t LaunchGame(const paf::vector<paf::string> &titleIds,
			   const paf::string &titleName);
	int32_t GetRelatedTitleIds(const paf::string &service, const paf::string &titleId,
				   paf::vector<paf::string> *titleIds);
	int32_t LaunchParty();
	int32_t CheckSession();

	int32_t m_locale;		/* +0x38 */
	paf::thread::Mutex m_mutex;	/* +0x40 (32B) */
	int32_t m_webReqId;		/* +0x60 (-1) */
	int32_t m_sessionReqId;		/* +0x64 (-1) */
};

/* the friends database is open and its presence jobs run */
extern bool g_friendsDbReady;

/* the party member list plugin is gone: its module goes too */
void OnPartyMemberListUnloaded(const char *name);

/* Task 0x0E: FriendSelectTask (0x81047FCE..0x81048E80, 68B) */
class FriendSelectTask : public MailTask {
public:
	FriendSelectTask(int32_t action, paf::intrusive_ptr<paf::common::RefObj> obj,
					   uint32_t viewId)
		: MailTask()
		, m_action(action)
		, m_obj()
	{
		m_obj = obj;
		m_viewId = viewId;
	}
	FriendSelectTask(int32_t action, const paf::vector<paf::intrusive_ptr<Address> > &addrs);
	virtual ~FriendSelectTask() {}

	virtual int32_t GetTaskType() const { return 0x0E; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &,
				       paf::intrusive_ptr<MailTask>) { return 0; }
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);

	static int32_t Submit(int32_t action, bool pushFront,
			      paf::intrusive_ptr<paf::common::RefObj> obj, uint32_t viewId);
	static int32_t SubmitWithAddresses(int32_t action,
					   const paf::vector<paf::intrusive_ptr<Address> > &addrs,
					   bool pushFront);

	int32_t m_action;				/* +0x38 */
	paf::intrusive_ptr<paf::common::RefObj> m_obj;	/* +0x3C */
	uint32_t m_viewId;				/* +0x40 */
};

/* Task 0x08: LeaveGroupsTask (0x81048E80..0x81049230, 72B) */
class LeaveGroupsTask : public MailTask {
public:
	explicit LeaveGroupsTask(const paf::vector<paf::intrusive_ptr<GroupInfo> > &groups);
	virtual ~LeaveGroupsTask();

	virtual int32_t GetTaskType() const { return 0x08; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);
	virtual void Cancel();

	static int32_t Submit(const paf::vector<paf::intrusive_ptr<GroupInfo> > &groups);

	paf::vector<paf::intrusive_ptr<GroupInfo> > m_groups;	/* +0x38 (16B) */
};

/* Task 0x09: DeleteMessagesTask (0x81049230..0x81049512, 72B) */
class DeleteMessagesTask : public MailTask {
public:
	explicit DeleteMessagesTask(const paf::vector<paf::intrusive_ptr<MessageInfo> > &messages);
	virtual ~DeleteMessagesTask();

	virtual int32_t GetTaskType() const { return 0x09; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);
	virtual void Cancel();

	static int32_t Submit(const paf::vector<paf::intrusive_ptr<MessageInfo> > &msgs);

	paf::vector<paf::intrusive_ptr<MessageInfo> > m_messages; /* +0x38 (16B) */
};

/* Task 0x05: ExtractAttachmentTask (0x81049512..0x810498A4, 68B) */
class ExtractAttachmentTask : public MailTask {
public:
	ExtractAttachmentTask(paf::intrusive_ptr<MessageInfo> msg,
						     uint32_t viewId, int32_t mode)
		: MailTask()
		, m_targetMsg()
	{
		m_targetMsg = msg;
		m_viewId = viewId;
		m_mode = mode;
	}
	virtual ~ExtractAttachmentTask();

	virtual int32_t GetTaskType() const { return 0x05; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);

	static int32_t Submit(paf::intrusive_ptr<MessageInfo> msg,
			      uint32_t viewId, int32_t mode);

	paf::intrusive_ptr<MessageInfo> m_targetMsg;	/* +0x38 */
	int32_t m_viewId;				/* +0x3C */
	int32_t m_mode;					/* +0x40 */
};

/* Task 0x07: SendMessageTask (0x810498A4..0x8104A00C, 80B) */
class SendMessageTask : public MailTask {
public:
	SendMessageTask(paf::wstring body, paf::intrusive_ptr<GroupInfo> group,
			paf::string attachPath);
	virtual ~SendMessageTask();

	virtual int32_t GetTaskType() const { return 0x07; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);
	virtual void Cancel();

	static int32_t Submit(const paf::wstring &body,
			      paf::intrusive_ptr<GroupInfo> group,
			      const paf::string &attachPath);

	paf::wstring m_body;		/* +0x38 (12B) */
	paf::string m_attachPath;	/* +0x44 (12B) */
};

/* Task 0x02: SyncServerTask (0x8104A00C..0x8104A45A, 60B) */
class SyncServerTask : public MailTask {
public:
	SyncServerTask(bool doServerSync, bool fullSync, uint32_t syncFlags)
		: MailTask()
		, m_doServerSync(doServerSync)
		, m_fullSync(fullSync)
		, m_syncFlags(syncFlags)
	{
	}
	virtual ~SyncServerTask();

	virtual int32_t GetTaskType() const { return 0x02; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);
	virtual void Cancel();
	virtual bool IsBlockingTask() const;

	static int32_t Submit(bool doServerSync, bool fullSync, uint32_t syncFlags);

	bool m_doServerSync;		/* +0x35 */
	bool m_fullSync;		/* +0x36 */
	uint32_t m_syncFlags;		/* +0x38 */
};

/* Task 0x03: UpdateReadStateTask (0x8104A45A..0x8104A66C, 56B) */
class UpdateReadStateTask : public MailTask {
public:
	explicit UpdateReadStateTask(paf::intrusive_ptr<GroupInfo> group)
		: MailTask()
	{
		m_group = group;
	}
	virtual ~UpdateReadStateTask();

	virtual int32_t GetTaskType() const { return 0x03; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask);
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event);
	virtual bool IsBlockingTask() const;

	static int32_t Submit(paf::intrusive_ptr<GroupInfo> group);
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_CONTROLLER_MAIL_TASKS_H */
