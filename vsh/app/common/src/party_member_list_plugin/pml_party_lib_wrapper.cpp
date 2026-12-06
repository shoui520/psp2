/*
 * ScePmlPartyLibWrapperInterface, PmlEvent, PmlMemberInfo, and
 * PmlMainThreadNotifier: party invite list wrapper and event/model primitives.
 */
#include "party_member_list_internal.h"

using namespace paf;
using namespace paf::common;
using namespace paf::thread;

/* ---- PmlPartyLibWrapperInterface ---- */

__attribute__((noinline)) PmlPartyLibWrapperInterface::PmlPartyLibWrapperInterface()
	: PmlObservable("ScePmlPartyLibWrapperInterface")
{
}

PmlPartyLibWrapperInterface::~PmlPartyLibWrapperInterface()
{
}

int PmlPartyLibWrapperInterface::OnPartyEvent(void *userArg)
{
	PmlPartyLibWrapperInterface *self = (PmlPartyLibWrapperInterface *)userArg;
	if (self != NULL) {
		PmlEvent ev(PML_EVENT_UPDATE_LIST, -1, -1);
		self->Notify(&ev);
	}
	return 0;
}

void PmlPartyLibWrapperInterface::OnMainThreadPoll(void *userArg)
{
	if (userArg != NULL)
		sceNpPartyInviteListCheckCallback();
}

PmlPartyLibWrapperInterface *PmlPartyLibWrapperInterface::GetInstance()
{
	static PmlPartyLibWrapperInterface s_instance;
	return &s_instance;
}

PmlResult PmlPartyLibWrapperInterface::Initialize()
{
	PmlResult res;
	SceKernelMemBlockType memType = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW;
	if (sceKernelIsCDialogAvailable() != 0)
		memType = PML_MEMBLOCK_TYPE_USER_CDIALOG_RW;

	int ret = sceNpPartyInviteListInit(memType, OnPartyEvent, this);
	if (ret < 0)
		res.SetCode(ret);

	MainThreadCallList::Register(OnMainThreadPoll, this);
	return res;
}

PmlResult PmlPartyLibWrapperInterface::Finalize()
{
	PmlResult res;
	MainThreadCallList::Unregister(OnMainThreadPoll, this);
	int ret = sceNpPartyInviteListTerm();
	if (ret < 0)
		res.SetCode(ret);
	return res;
}

PmlResult PmlPartyLibWrapperInterface::GetPartyMembers(PmlMemberList *outList)
{
	PmlResult res;
	outList->m_members.clear();

	PmlInviteListResponse response;
	sce_paf_memset(&response, 0, sizeof(response));
	int ret = sceNpPartyInviteListGetMembers(&response);
	if (ret >= 0) {
		for (int i = 0; i < (int)response.count; ++i) {
			PmlMemberInfo info(&response.members[i].npId,
					   response.members[i].titleName,
					   response.members[i].status);
			outList->m_members.push_back(info);
		}
		return res;
	}

	res.SetCode(ret);
	return res;
}

/* ---- PmlEvent ---- */

PmlEvent::PmlEvent(SceInt32 eventId, SceInt32 errorCode, SceInt32 extra)
	: m_hasPayload(0), m_eventId(eventId), m_errorCode(errorCode), m_extra(extra)
{
}

PmlEvent::~PmlEvent()
{
}

SharedPtr<PmlCloneable> PmlEvent::Clone() const
{
	return SharedPtr<PmlCloneable>((PmlCloneable *)new PmlEvent(*this));
}

bool PmlEvent::IsValid() const
{
	return true;
}

SceInt32 PmlEvent::GetEventId() const
{
	return m_eventId;
}

SceInt32 PmlEvent::GetErrorCode() const
{
	return m_errorCode;
}

void PmlEvent::SetHasPayload(SceInt32 hasPayload)
{
	m_hasPayload = hasPayload;
}

/* ---- PmlMainThreadNotifier ---- */

struct PmlMainThreadDispatchItem {
	PmlMainThreadNotifier *notifier;
	SharedPtr<PmlCloneable> event;

	PmlMainThreadDispatchItem(PmlMainThreadNotifier *n, SharedPtr<PmlCloneable> ev)
		: notifier(n), event(ev)
	{
	}
};

PmlMainThreadNotifier::PmlMainThreadNotifier()
{
}

PmlMainThreadNotifier::~PmlMainThreadNotifier()
{
}

void PmlMainThreadNotifier::OnMainThreadEvent(PmlEvent *event)
{
	(void)event;
}

void PmlMainThreadNotifier::WaitEmpty()
{
	CallQueue::main_thread_callqueue.WaitEmpty();
}

PmlResult PmlMainThreadNotifier::PostEvent(PmlEvent *event)
{
	PmlResult res;
	PmlMainThreadDispatchItem *item =
		new PmlMainThreadDispatchItem(this, event->Clone());
	CallQueue::main_thread_callqueue.Enqueue(NULL, DispatchCallback, item);
	return res;
}

void PmlMainThreadNotifier::DispatchCallback(void *arg)
{
	PmlMainThreadDispatchItem *item = (PmlMainThreadDispatchItem *)arg;
	item->notifier->OnMainThreadEvent((PmlEvent *)item->event.get());
	delete item;
}

/* ---- PmlMemberInfo ---- */

PmlMemberInfo::PmlMemberInfo()
	: m_status(0), m_selected(0), m_preselected(0)
{
	sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	sce_paf_memset(m_titleName, 0, 4);
	m_status = 0;
	m_selected = 0;
	m_preselected = 0;
}

PmlMemberInfo::PmlMemberInfo(const SceNpId *npId, const char *titleName, uint8_t status)
	: m_status(status), m_selected(0), m_preselected(0)
{
	sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	sce_paf_memset(m_titleName, 0, sizeof(m_titleName));
	sce_paf_memcpy(&m_npId, npId, sizeof(m_npId));
	sce_paf_memcpy(m_titleName, titleName, sizeof(m_titleName));
	m_preselected = 0;
	m_selected = 0;
}

PmlMemberInfo::~PmlMemberInfo()
{
}

SharedPtr<PmlCloneable> PmlMemberInfo::Clone() const
{
	return SharedPtr<PmlCloneable>((PmlCloneable *)new PmlMemberInfo(*this));
}

bool PmlMemberInfo::IsValid() const
{
	return true;
}

const SceNpId *PmlMemberInfo::GetNpId() const
{
	return &m_npId;
}

const char *PmlMemberInfo::GetTitleName() const
{
	return m_titleName;
}

uint8_t PmlMemberInfo::GetStatus() const
{
	return m_status;
}

void PmlMemberInfo::SetSelected(uint8_t selected)
{
	m_selected = selected;
}

uint8_t PmlMemberInfo::IsSelected() const
{
	return m_selected;
}

void PmlMemberInfo::SetPreselected(uint8_t preselected)
{
	m_preselected = preselected;
}

uint8_t PmlMemberInfo::IsPreselected() const
{
	return m_preselected;
}

template int paf::vector<PmlMemberInfo>::push_back(const PmlMemberInfo &val);
