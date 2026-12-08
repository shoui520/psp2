/*
 * PmlMemberInfo: one party member in the member list.
 */
#include "party_member_list_internal.h"

using namespace paf::common;

/* ---- PmlMemberInfo ---- */

PmlMemberInfo::PmlMemberInfo()
	: m_status(0)
{
	sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	sce_paf_memset(m_titleName, 0, 4);
	m_status = 0;
	m_selected = 0;
	m_preselected = 0;
}

PmlMemberInfo::PmlMemberInfo(const SceNpId *npId, const char *titleName, uint8_t status)
	: m_status(status)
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
