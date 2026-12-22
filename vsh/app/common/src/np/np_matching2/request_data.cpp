/*
 * SceNpMatching2: the copies of request parameters a handler keeps until the request is sent,
 * and the decoded data a reply hands on.
 */

#include <libkernel/libkernel.h>
#include "np_matching2_internal.h"

BinSearchFilterArray::~BinSearchFilterArray()
{
	clear();
}

bool BinSearchFilterArray::copyElement(SceNpMatching2BinSearchFilter *dst,
	const SceNpMatching2BinSearchFilter *src)
{
	void *ptr = NULL;

	if (src->attr.ptr != NULL) {
		ptr = npMatching2Malloc(src->attr.size);
		if (ptr == NULL)
			return false;
		sceClibMemcpy_safe(ptr, src->attr.ptr, src->attr.size);
	}
	sceClibMemcpy_safe(dst, src, sizeof(*dst));
	dst->attr.ptr = ptr;
	return true;
}

void BinSearchFilterArray::destroy(SceNpMatching2BinSearchFilter *data, SceUInt32 num)
{
	SceUInt32 i;

	for (i = 0; i < num; i++) {
		if (data[i].attr.ptr != NULL)
			npMatching2Free((void *)data[i].attr.ptr);
	}
}

bool BinSearchFilterArray::copy(const SceNpMatching2BinSearchFilter *src, SceUInt32 num,
	SceNpMatching2BinSearchFilter *dst)
{
	SceUInt32 i;

	for (i = 0; i < num; i++) {
		if (!copyElement(&dst[i], &src[i])) {
			destroy(dst, i);
			return false;
		}
	}
	return true;
}

BinAttrArray::~BinAttrArray()
{
	clear();
}

void BinAttrArray::destroy(SceNpMatching2BinAttr *data, SceUInt32 num)
{
	SceUInt32 i;

	for (i = 0; i < num; i++) {
		if (data[i].ptr != NULL)
			npMatching2Free((void *)data[i].ptr);
	}
}

bool BinAttrArray::copy(const SceNpMatching2BinAttr *src, SceUInt32 num, SceNpMatching2BinAttr *dst)
{
	SceUInt32 i;

	for (i = 0; i < num; i++) {
		if (!copyElement(&dst[i], &src[i])) {
			destroy(dst, i);
			return false;
		}
	}
	return true;
}

bool BinAttrArray::copyElement(SceNpMatching2BinAttr *dst, const SceNpMatching2BinAttr *src)
{
	void *ptr = NULL;

	if (src->ptr != NULL) {
		ptr = npMatching2Malloc(src->size);
		if (ptr == NULL)
			return false;
		sceClibMemcpy_safe(ptr, src->ptr, src->size);
	}
	sceClibMemcpy_safe(dst, src, sizeof(*dst));
	dst->ptr = ptr;
	return true;
}

OnlineIdList::OnlineIdList(void)
{
	m_onlineId = NULL;
	m_num = 0;
}

OnlineIdList::~OnlineIdList()
{
	if (m_onlineId != NULL)
		npMatching2Free(m_onlineId);
}

void OnlineIdList::clear(void)
{
	if (m_onlineId != NULL) {
		npMatching2Free(m_onlineId);
		m_onlineId = NULL;
		m_num = 0;
	}
}

int OnlineIdList::set(const SceNpId *npId, SceUInt32 num)
{
	SceUInt32 i;

	clear();
	if (npId == NULL || num == 0)
		return 1;
	m_onlineId = (SceNpOnlineId *)npMatching2Malloc(sizeof(SceNpOnlineId) * num);
	if (m_onlineId == NULL)
		return 0;
	for (i = 0; i < num; i++)
		sceClibMemcpy_safe(&m_onlineId[i], &npId[i].handle, sizeof(SceNpOnlineId));
	m_num = num;
	return 1;
}

AttributeIdList::AttributeIdList(void)
{
	m_attrId = NULL;
	m_num = 0;
}

AttributeIdList::~AttributeIdList()
{
	if (m_attrId != NULL)
		npMatching2Free(m_attrId);
}

void AttributeIdList::clear(void)
{
	if (m_attrId != NULL) {
		npMatching2Free(m_attrId);
		m_attrId = NULL;
		m_num = 0;
	}
}

bool AttributeIdList::set(const SceNpMatching2AttributeId *attrId, SceUInt32 num)
{
	clear();
	if (attrId == NULL || num == 0)
		return true;
	m_attrId = (SceNpMatching2AttributeId *)npMatching2Malloc(
		sizeof(SceNpMatching2AttributeId) * num);
	if (m_attrId == NULL)
		return false;
	sceClibMemcpy_safe(m_attrId, attrId, sizeof(SceNpMatching2AttributeId) * num);
	m_num = num;
	return true;
}

RoomMemberIdList::RoomMemberIdList(void)
{
	m_memberId = NULL;
	m_num = 0;
}

RoomMemberIdList::~RoomMemberIdList()
{
	if (m_memberId != NULL)
		npMatching2Free(m_memberId);
}

void RoomMemberIdList::clear(void)
{
	if (m_memberId != NULL) {
		npMatching2Free(m_memberId);
		m_memberId = NULL;
		m_num = 0;
	}
}

bool RoomMemberIdList::set(const SceNpMatching2RoomMemberId *memberId, SceUInt32 num)
{
	clear();
	if (memberId == NULL || num == 0)
		return true;
	m_memberId = (SceNpMatching2RoomMemberId *)npMatching2Malloc(
		sizeof(SceNpMatching2RoomMemberId) * num);
	if (m_memberId == NULL)
		return false;
	sceClibMemcpy_safe(m_memberId, memberId, sizeof(SceNpMatching2RoomMemberId) * num);
	m_num = num;
	return true;
}

RoomMemberElementPtr::RoomMemberElementPtr(struct NpMatching2RoomMemberDataInternalElement *member)
	: OwnedPtr<struct NpMatching2RoomMemberDataInternalElement>(member)
{
}

RoomMemberElementPtr::~RoomMemberElementPtr()
{
	if (m_object != NULL && m_object->binAttr.data.ptr != NULL)
		npMatching2Free((void *)m_object->binAttr.data.ptr);
}

ServerDataSet::~ServerDataSet()
{
}

SessionKeyData::SessionKeyData(void)
{
	sceClibMemset(&m_data, 0, sizeof(m_data));
}

SessionKeyData::~SessionKeyData()
{
}

LobbyMemberElementPtr::LobbyMemberElementPtr(
	struct NpMatching2LobbyMemberDataInternalElement *member)
	: OwnedPtr<struct NpMatching2LobbyMemberDataInternalElement>(member)
{
}

LobbyMemberElementPtr::~LobbyMemberElementPtr()
{
	if (m_object != NULL && m_object->binAttr.data.ptr != NULL)
		npMatching2Free((void *)m_object->binAttr.data.ptr);
}

RoomGroupList::RoomGroupList(void)
{
	m_group = NULL;
	m_groupNum = 0;
}

RoomGroupList::~RoomGroupList()
{
	if (m_group != NULL)
		npMatching2Free(m_group);
}

int RoomGroupList::init(const SceUChar8 *memberSlotMask, const SceUChar8 *groupSlotMask,
	const struct NpMatching2GroupLabelElement *label, SceUInt32 labelNum,
	const SceNpMatching2RoomPasswordSlotMask *passwordSlotMask)
{
	return _sce_np_matching2_create_roomgroup(memberSlotMask, groupSlotMask, label, labelNum,
		*passwordSlotMask, &m_group, &m_groupNum);
}

SceNpMatching2RoomGroup *RoomGroupList::find(SceUShort16 groupId)
{
	SceNpMatching2RoomGroup *group = NULL;

	_sce_np_matching2_search_room_group(m_group, m_groupNum, groupId, &group);
	return group;
}
