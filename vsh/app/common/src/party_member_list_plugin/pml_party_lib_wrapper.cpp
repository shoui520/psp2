/*
 * ScePmlPartyLibWrapperInterface: party invite list wrapper.
 */
#include "party_member_list_internal.h"

PAF_VECTOR_NOINLINE_PUSH_BACK(PmlMemberInfo, paf::allocator<PmlMemberInfo>)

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
	vector<PmlMemberInfo> *members = outList;
	members->clear();

	PmlInviteListResponse response = {0};
	int ret = sceNpPartyInviteListGetMembers(&response);
	if (ret >= 0) {
		for (int i = 0; i < (int)response.count; ++i) {
			PmlMemberInfo info(&response.members[i].npId,
					   response.members[i].titleName,
					   response.members[i].status);
			members = outList;
			members->push_back(info);
		}
		return res;
	}

	return res.SetCode(ret);
}
