/*
 * nptrophy_sfm_data.cpp: TrophyConfGroup, TrophyConfEntry, and TrophyConfData
 * core methods for TROPCONF.SFM / TROP_XX.SFM parsing (0x812EBA18..0x812EC0E6).
 */
#include "nptrophy_sfm.h"

int TrophyConfEntry::SetGroupId(int groupId)
{
	if (groupId == -2 || (groupId != -1 && (groupId < 0 || groupId >= 32)))
		return NP_TROPHY_ERR_INVALID_GROUP_ID;
	m_groupId.value = groupId;
	return 0;
}

int TrophyConfEntry::SetGrade(int grade)
{
	if (grade == 0 || grade < 0 || grade > 4)
		return NP_TROPHY_ERR_INVALID_GRADE;
	m_grade.value = grade;
	return 0;
}

int TrophyConfEntry::SetPlatinumId(int platinumId)
{
	if (platinumId < 0 || platinumId >= 128)
		return NP_TROPHY_ERR_INVALID_TROPHY_ID;
	m_platinumId.value = platinumId;
	return 0;
}

TrophyConfGroup::~TrophyConfGroup()
{
}

TrophyConfEntry::~TrophyConfEntry()
{
}

TrophyConfData::TrophyConfData()
{
	sceClibMemset(m_trophies, 0, sizeof(m_trophies));
	sceClibMemset(m_groups, 0, sizeof(m_groups));
}

TrophyConfData::~TrophyConfData()
{
	for (int i = 0; i < 128; i++) {
		if (m_trophies[i] != NULL) {
			delete m_trophies[i];
			m_trophies[i] = NULL;
		}
	}
	for (int i = 0; i < 32; i++) {
		if (m_groups[i] != NULL) {
			delete m_groups[i];
			m_groups[i] = NULL;
		}
	}
}

__attribute__((noinline)) bool TrophyConfData::SupportsGroups() const
{
	return (m_flags.featureFlags & 1u) != 0;
}

int TrophyConfData::GetGroupBitset(uint32_t *outMask, uint32_t *outCount) const
{
	if ((m_flags.featureFlags & 1u) == 0)
		return NP_TROPHY_ERR_GROUP_UNSUPPORTED;
	if (outMask != NULL)
		sceClibMemset(outMask, 0, sizeof(uint32_t));
	if (outCount != NULL)
		*outCount = 0;
	for (int i = 0; i < 32; i++) {
		if (m_groups[i] != NULL) {
			if (outMask != NULL)
				outMask[i >> 5] |= (1u << (i & 31));
			if (outCount != NULL)
				++(*outCount);
		}
	}
	return 0;
}

int TrophyConfData::CountByGrade(TrophyGradeCounts *outCounts) const
{
	sceClibMemset(outCounts, 0, sizeof(TrophyGradeCounts));
	for (int i = 0; i < 128; i++) {
		TrophyConfEntry *entry = m_trophies[i];
		if (entry == NULL)
			continue;
		int grade = entry->GetGrade();
		if (grade == 1)
			outCounts->platinum++;
		else if (grade == 2)
			outCounts->gold++;
		else if (grade == 3)
			outCounts->silver++;
		else if (grade == 4)
			outCounts->bronze++;
	}
	return 0;
}

int TrophyConfData::GetAllTrophyBitset(NpTrophyFlagArray *outBits, uint32_t *outCount) const
{
	if (outCount != NULL)
		*outCount = 0;
	if (outBits != NULL)
		sceClibMemset(outBits, 0, sizeof(NpTrophyFlagArray));
	for (int i = 0; i < 128; i++) {
		if (m_trophies[i] != NULL) {
			if (outBits != NULL)
				outBits->flagBits[i >> 5] |= (1u << (i & 31));
			if (outCount != NULL)
				++(*outCount);
		}
	}
	return 0;
}

int TrophyConfData::Validate()
{
	TrophyCommId emptyCommId;
	if (emptyCommId.Equals(m_commIdField.value))
		return NP_TROPHY_ERR_INVALID_COMM_ID;

	int ret = SetConfVersion(m_confVersion.value);
	if (ret < 0)
		return ret;

	if (m_trophySetVersion.value == 0)
		return NP_TROPHY_ERR_BROKEN_CONF;

	int platinumCount = 0;
	for (int i = 0; i < 128; i++) {
		TrophyConfEntry *entry = m_trophies[i];
		if (entry == NULL)
			continue;
		if (entry->GetTrophyId() != i)
			return NP_TROPHY_ERR_INVALID_TROPHY_ID;
		int grade = entry->GetGrade();
		if (grade == 0)
			return NP_TROPHY_ERR_INVALID_GRADE;
		int gid = entry->GetGroupId();
		if (gid != -2 && gid != -1 && m_groups[gid] == NULL)
			return NP_TROPHY_ERR_INVALID_GROUP_ID;
		if (grade == 1) {
			if (entry->GetPlatinumId() != -1)
				return NP_TROPHY_ERR_BROKEN_CONF;
			if (m_trophies[i] == NULL)
				return NP_TROPHY_ERR_BROKEN_CONF;
			platinumCount++;
		}
	}

	if (platinumCount > 1)
		return NP_TROPHY_ERR_BROKEN_CONF;

	for (int i = 0; i < 32; i++) {
		if (m_groups[i] != NULL && m_groups[i]->GetGroupId() != i)
			return NP_TROPHY_ERR_INVALID_GROUP_ID;
	}

	return 0;
}

int TrophyConfData::SetConfVersion(uint32_t version)
{
	if (version == 0x10000u) {
		m_confVersion.value = version;
		return 0;
	}
	if (version == 0x10001u) {
		m_flags.featureFlags |= 1u;
		m_confVersion.value = version;
		return 0;
	}
	return NP_TROPHY_ERR_UNSUPPORTED_VERSION;
}

int TrophyConfData::SetCommId(const TrophyCommId &commId)
{
	TrophyCommId emptyCommId;
	if (emptyCommId.Equals(commId))
		return NP_TROPHY_ERR_INVALID_COMM_ID;
	m_commIdField.value = commId;
	return 0;
}

int TrophyConfData::SetTrophySetVersion(uint32_t version)
{
	if (version == 0)
		return NP_TROPHY_ERR_BROKEN_CONF;
	m_trophySetVersion.value = version;
	return 0;
}

int TrophyConfData::AddGroup(uint32_t groupId, TrophyConfGroup **outGroup)
{
	if ((m_flags.featureFlags & 1u) == 0)
		return NP_TROPHY_ERR_GROUP_UNSUPPORTED;
	if ((int)groupId < 0 || (int)groupId >= 32)
		return NP_TROPHY_ERR_INVALID_GROUP_ID;
	if (m_groups[groupId] != NULL)
		return NP_TROPHY_ERR_INVALID_GROUP_ID;

	TrophyConfGroup *group = new TrophyConfGroup(this, (int)groupId);
	if (group == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	group->SetGroupId((int)groupId);
	m_groups[groupId] = group;
	if (outGroup != NULL)
		*outGroup = group;
	return 0;
}

int TrophyConfData::AddTrophy(uint32_t trophyId, int orderIndex, TrophyConfEntry **outEntry)
{
	if ((int)trophyId < 0 || (int)trophyId >= 128)
		return NP_TROPHY_ERR_INVALID_TROPHY_ID;
	if (m_trophies[trophyId] != NULL)
		return NP_TROPHY_ERR_INVALID_TROPHY_ID;

	TrophyConfEntry *entry = new TrophyConfEntry(this, (int)trophyId, orderIndex);
	if (entry == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	entry->SetTrophyId((int)trophyId);
	m_trophies[trophyId] = entry;
	if (outEntry != NULL)
		*outEntry = entry;
	return 0;
}

int TrophyConfData::GetGroup(uint32_t groupId, TrophyConfGroup **outGroup) const
{
	if ((m_flags.featureFlags & 1u) == 0)
		return NP_TROPHY_ERR_GROUP_UNSUPPORTED;
	if (groupId >= 32u)
		return NP_TROPHY_ERR_INVALID_GROUP_ID;
	TrophyConfGroup *group = m_groups[groupId];
	if (group == NULL)
		return NP_TROPHY_ERR_INVALID_GROUP_ID;
	*outGroup = group;
	return 0;
}

int TrophyConfData::GetTrophy(uint32_t trophyId, TrophyConfEntry **outEntry) const
{
	if (trophyId >= 128u)
		return NP_TROPHY_ERR_INVALID_TROPHY_ID;
	TrophyConfEntry *entry = m_trophies[trophyId];
	if (entry == NULL)
		return NP_TROPHY_ERR_INVALID_TROPHY_ID;
	*outEntry = entry;
	return 0;
}

int TrophyConfData::CountGroupByGrade(int groupId, TrophyGradeCounts *outCounts) const
{
	sceClibMemset(outCounts, 0, sizeof(*outCounts));
	for (int i = 0; i < 128; i++) {
		TrophyConfEntry *entry = m_trophies[i];
		if (entry != NULL && entry->GetGroupId() == groupId) {
			int grade = entry->GetGrade();
			if (grade == 1)
				outCounts->platinum++;
			else if (grade == 2)
				outCounts->gold++;
			else if (grade == 3)
				outCounts->silver++;
			else if (grade == 4)
				outCounts->bronze++;
		}
	}
	return 0;
}

int TrophyConfData::GetPlatinumTargetBitset(uint32_t platinumTrophyId, NpTrophyFlagArray *outBits,
					    uint32_t *outCount) const
{
	if (outBits != NULL)
		sceClibMemset(outBits, 0, sizeof(*outBits));
	if (outCount != NULL)
		*outCount = 0;

	if ((int)platinumTrophyId < 0 || (int)platinumTrophyId >= 128)
		return NP_TROPHY_ERR_INVALID_TROPHY_ID;
	TrophyConfEntry *plat = m_trophies[platinumTrophyId];
	if (plat == NULL)
		return NP_TROPHY_ERR_INVALID_TROPHY_ID;
	if (plat->GetGrade() != 1)
		return -2141907261; /* 0x805516C3 */

	for (int i = 0; i < 128; i++) {
		TrophyConfEntry *entry = m_trophies[i];
		if (entry != NULL && (uint32_t)entry->GetPlatinumId() == platinumTrophyId &&
		    (int)platinumTrophyId != i) {
			if (outBits != NULL)
				outBits->flagBits[i >> 5] |= (1u << (i & 31));
			if (outCount != NULL)
				++(*outCount);
		}
	}
	return 0;
}

int TrophyConfData::GetHiddenTrophyBitset(NpTrophyFlagArray *outBits, uint32_t *outCount) const
{
	if (outCount != NULL)
		*outCount = 0;
	if (outBits != NULL)
		sceClibMemset(outBits, 0, sizeof(*outBits));

	for (int i = 0; i < 128; i++) {
		TrophyConfEntry *entry = m_trophies[i];
		if (entry != NULL && entry->IsHidden()) {
			if (outBits != NULL)
				outBits->flagBits[i >> 5] |= (1u << (i & 31));
			if (outCount != NULL)
				++(*outCount);
		}
	}
	return 0;
}

int TrophyConfData::GetGradeTrophyBitset(int grade, NpTrophyFlagArray *outBits,
					  uint32_t *outCount) const
{
	if (outCount != NULL)
		*outCount = 0;
	if (outBits != NULL)
		sceClibMemset(outBits, 0, sizeof(*outBits));

	for (int i = 0; i < 128; i++) {
		TrophyConfEntry *entry = m_trophies[i];
		if (entry != NULL && entry->GetGrade() == grade) {
			if (outBits != NULL)
				outBits->flagBits[i >> 5] |= (1u << (i & 31));
			if (outCount != NULL)
				++(*outCount);
		}
	}
	return 0;
}

int TrophyConfData::GetGroupTrophyBitset(int groupId, NpTrophyFlagArray *outBits,
					  uint32_t *outCount) const
{
	if ((m_flags.featureFlags & 1u) == 0)
		return NP_TROPHY_ERR_GROUP_UNSUPPORTED;

	if (outBits != NULL)
		sceClibMemset(outBits, 0, sizeof(*outBits));
	if (outCount != NULL)
		*outCount = 0;

	for (int i = 0; i < 128; i++) {
		TrophyConfEntry *entry = m_trophies[i];
		if (entry != NULL && entry->GetGroupId() == groupId) {
			if (outBits != NULL)
				outBits->flagBits[i >> 5] |= (1u << (i & 31));
			if (outCount != NULL)
				++(*outCount);
		}
	}
	return 0;
}

int TrophyConfData::ExportGradeMasks(NpTrophyFlagArray *outMasks) const
{
	NpTrophyFlagArray *dst0 = &outMasks[0];
	if (dst0 != NULL)
		sceClibMemset(dst0, 0, sizeof(*dst0));
	for (int i = 0; i < 128; i++) {
		TrophyConfEntry *entry = m_trophies[i];
		if (entry != NULL && entry->GetGrade() == 1 && dst0 != NULL)
			dst0->flagBits[i >> 5] |= (1u << (i & 31));
	}

	NpTrophyFlagArray *dst1 = &outMasks[1];
	if (dst1 != NULL)
		sceClibMemset(dst1, 0, sizeof(*dst1));
	for (int i = 0; i < 128; i++) {
		TrophyConfEntry *entry = m_trophies[i];
		if (entry != NULL && entry->GetGrade() == 2 && dst1 != NULL)
			dst1->flagBits[i >> 5] |= (1u << (i & 31));
	}

	NpTrophyFlagArray *dst2 = &outMasks[2];
	if (dst2 != NULL)
		sceClibMemset(dst2, 0, sizeof(*dst2));
	for (int i = 0; i < 128; i++) {
		TrophyConfEntry *entry = m_trophies[i];
		if (entry != NULL && entry->GetGrade() == 3 && dst2 != NULL)
			dst2->flagBits[i >> 5] |= (1u << (i & 31));
	}

	NpTrophyFlagArray *dst3 = &outMasks[3];
	if (dst3 != NULL)
		sceClibMemset(dst3, 0, sizeof(*dst3));
	for (int i = 0; i < 128; i++) {
		TrophyConfEntry *entry = m_trophies[i];
		if (entry != NULL && entry->GetGrade() == 4 && dst3 != NULL)
			dst3->flagBits[i >> 5] |= (1u << (i & 31));
	}
	return 0;
}

int TrophyConfData::ExtractTitleDetails(TrophyConfTitleDetails *outDetails) const
{
	sceClibMemset(outDetails, 0, sizeof(*outDetails));
	sceClibMemcpy_safe(&outDetails->commId, &m_commIdField.value, sizeof(outDetails->commId));
	outDetails->platformMask = m_flags.platformMask;

	int ret = m_titleName.CopyToString(outDetails->titleName, sizeof(outDetails->titleName));
	if (ret < 0)
		return ret;
	ret = m_titleDetail.CopyToString(outDetails->titleDetail, sizeof(outDetails->titleDetail));
	if (ret < 0)
		return ret;
	ret = CountByGrade(&outDetails->gradeCounts);
	if (ret < 0)
		return ret;

	if ((m_flags.featureFlags & 1u) != 0) {
		uint32_t count = 0;
		for (int i = 0; i < 32; i++) {
			if (m_groups[i] != NULL)
				count++;
		}
		outDetails->numGroups = count;
	}
	return 0;
}

int TrophyConfData::ExtractTrophyDetails(uint32_t trophyId,
					 TrophyConfTrophyDetails *outDetails) const
{
	TrophyConfEntry *entry = NULL;
	int ret = GetTrophy(trophyId, &entry);
	if (ret < 0)
		return ret;

	sceClibMemset(outDetails, 0, sizeof(*outDetails));
	outDetails->trophyId = static_cast<int>(trophyId);
	outDetails->grade = entry->GetGrade();
	outDetails->groupId = entry->GetGroupId();
	outDetails->hidden = entry->IsHidden() ? 1 : 0;

	ret = entry->GetNameBuffer()->CopyToString(outDetails->name, sizeof(outDetails->name));
	if (ret < 0)
		return ret;
	ret = entry->GetDetailBuffer()->CopyToString(outDetails->detail, sizeof(outDetails->detail));
	if (ret < 0)
		return ret;
	return 0;
}
