/*
 * livearea_status_job.cpp: livearea_plugin GetStatusInfoJob (activity status viewer launch;
 * 0x8119FB10-0x811A078C, sti 0x811A071C).
 */
#include <std/stdlib.h>
#include <std/string.h>
#include "livearea_internal.h"

extern "C" {
int sceAppMgrLaunchAppByName(unsigned int flags, const char *name, const char *param);
long long sce_paf_strtoll(const char *nptr, char **endptr, int base);
}

static bool s_statusJobActive;					/* 0x81567130 */
static int s_statusDlgId = -1;					/* 0x81544D90 */

class GetStatusInfoJob : public paf::job::JobItem {
public:
	GetStatusInfoJob(const char *titleId, const char *statusParam,
			 paf::ui::Widget *waitWidget);		/* 0x8119FB10 */
	virtual ~GetStatusInfoJob();				/* 0x8119FC54 / 0x8119FCB8 */
	virtual int Run();					/* 0x8119FD20 */
	virtual void Finish(int result);			/* 0x8119FF8E */

	static paf::common::SharedPtr<paf::job::JobItem> Enqueue(const char *titleId,
								 const char *statusParam,
								 paf::ui::Widget *waitWidget); /* 0x8119FBB8 */

	paf::string m_titleId;					/* +0x1C */
	paf::string m_statusParam;				/* +0x28 */
	paf::ui::Widget *m_waitWidget;				/* +0x34 */
	paf::vector<ActivityDbStatus> m_items;			/* +0x38 */
	SceUInt64 m_lastReadTime;				/* +0x48 */
	SceInt64 m_statusUid;					/* +0x50 */
};

/* 0x8119FB10 */
GetStatusInfoJob::GetStatusInfoJob(const char *titleId, const char *statusParam,
				   paf::ui::Widget *waitWidget)
	: paf::job::JobItem("GetStatusInfoJob", NULL),
	  m_titleId(titleId),
	  m_statusParam(statusParam),
	  m_waitWidget(waitWidget),
	  m_items(),
	  m_lastReadTime(0),
	  m_statusUid(-1)
{
	s_statusJobActive = true;
}

/* 0x8119FBB8 */
paf::common::SharedPtr<paf::job::JobItem> GetStatusInfoJob::Enqueue(const char *titleId,
								    const char *statusParam,
								    paf::ui::Widget *waitWidget)
{
	paf::job::JobItem *job = new GetStatusInfoJob(titleId, statusParam, waitWidget);
	paf::common::SharedPtr<paf::job::JobItem> jobRef(job);
	paf::job::JobQueue *queue = g_liveareaMgr->m_topmenuIf->getJobQueue();
	queue->Enqueue(jobRef);
	return jobRef;
}

/* 0x8119FC54 / 0x8119FCB8 */
GetStatusInfoJob::~GetStatusInfoJob()
{
	s_statusJobActive = false;
}

/* 0x8119FD20 */
int GetStatusInfoJob::Run()
{
	ActivityDbQueryHandle activityHandle;

	ActivityDbQueryCondition condition;
	condition.type = ACTIVITY_DB_QUERY_TITLE;
	condition.titleId = m_titleId;
	condition.limit = 0;

	int ret = activityHandle.Create(&condition);
	if (ret != 0)
		return ret;

	paf::vector<SceInt64> uids;
	paf::string paramStr(m_statusParam);
	size_t prefixLen = sce_paf_strlen("status_uid=");
	if (paramStr.find("status_uid=") != paf::string::npos)
		paramStr.erase(0, prefixLen);

	char *endPtr = NULL;
	SceInt64 uid = sce_paf_strtoll(paramStr.c_str(), &endPtr, 10);
	if (endPtr != NULL && *endPtr == '\0') {
		m_statusUid = uid;
		uids.push_back(uid);
	}

	ret = activityHandle.GetStatuses(&uids, &m_items);
	if (ret != 0)
		return ret;

	int infoCount = 0;
	SceInt64 lastUpdateTime = 0;
	SceInt64 latestTime = 0;
	return activityHandle.GetCountAndSyncTimes(
		&infoCount, reinterpret_cast<SceInt64 *>(&m_lastReadTime),
		&lastUpdateTime, &latestTime);
}

/* 0x8119FF8E */
void GetStatusInfoJob::Finish(int result)
{
	paf::ui::Widget *waitWidget = m_waitWidget;
	paf::ui::Widget *parent = waitWidget->m_parent;
	waitWidget->DestroyWidget();

	if (result != 0) {
		CommonGuiMessageDialogParam dlg;
		dlg.type = result;
		if (result == (int)0x80100F05)
			dlg.messageId = 482989490U;
		g_liveareaMgr->m_topmenuIf->openErrorDialog(&dlg);
		return;
	}

	if (m_items.size() == 1) {
		sceAppMgrLaunchAppByName(0, m_titleId.c_str(), NULL);
		paf::common::SharedPtr<SceUInt64> lastReadRef(new SceUInt64(m_lastReadTime));
		paf::ui::Widget *overlay = new paf::ui::Widget(parent, NULL);
		paf::math::v4 pos(0.0f, -22.0f, 0.0f, 0.0f);
		paf::math::v4 size(960.0f, 512.0f, 0.0f, 0.0f);
		overlay->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		overlay->SetSize(size, NULL, 65540, 0, 0.0f, NULL, NULL);

		ActivityDbQueryCondition condition;
		condition.type = ACTIVITY_DB_QUERY_TITLE_ONLY;
		condition.titleId = m_titleId;
		condition.limit = 0;

		paf::common::SharedPtr<filelist::Live2AccessorProxy> accessorProxy;
		paf::common::SharedPtr<filelist::Live2Accessor> ownerAccessor;
		filelist::activityUiCreateStatusContexts(&accessorProxy, &ownerAccessor, &condition);

		paf::intrusive_ptr<filelist::Live2StatusRecord> statusRec(
			new filelist::Live2StatusRecord());
		statusRec->m_rowid = m_items[0].rowid;
		statusRec->m_status = m_items[0];
		paf::intrusive_ptr<filelist::Live2Record> record(statusRec.get());
		paf::intrusive_ptr<paf::cache::CacheImageInterface> nullIcon;
		LiveAreaStatusDlg *dlg = new LiveAreaStatusDlg(NULL, overlay, record, 3,
							       accessorProxy, lastReadRef, nullIcon);
		if (dlg != NULL) {
			dlg->Open(NULL);
			dlg->SetupIcon();
			s_statusDlgId = dlg->m_dialogId;
			dlg->BindContext(ownerAccessor, m_titleId.c_str());
			return;
		}
		overlay->DestroyWidget();
	}
}

/* 0x811A064C */
void liveareaLaunchWithArg(const char *titleId, const char *statusParam)
{
	if (s_statusJobActive)
		return;
	if (s_statusDlgId >= 0 && filelist::activityUiFindDialogById(s_statusDlgId) != NULL) {
		activityUiCloseDialogFast();
		s_statusDlgId = -1;
	}
	paf::ui::Widget *waitWidget = g_liveareaMgr->m_topmenuIf->createPlane(0);
	if (waitWidget != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> jobRef =
			GetStatusInfoJob::Enqueue(titleId, statusParam, waitWidget);
	}
}
