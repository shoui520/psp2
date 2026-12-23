/*
 * The last page read of each title: a list in the application's safe memory, the latest title
 * first. A page counts only for the same version of the title and the same system language.
 */
#include <stddef.h>
#include <scetypes.h>
#include <framework.h>
#include <kernel/iofilemgr.h>
#include <livespace_db/lsdb_keys.h>
#include <std/string.h>
#include "manual_history.h"

extern "C" {
int sceAppMgrLoadSafeMemory(void *data, SceSize size, SceOff offset);
int sceAppMgrSaveSafeMemory(const void *data, SceSize size, SceOff offset);
}

using namespace paf;

ManualHistory::ManualHistory() : m_index(-1), m_count(-1)
{
	sce_paf_memset(&m_data, 0, sizeof(m_data));
}

ManualHistory::~ManualHistory()
{
}

/* the page the title was left at, 0 for none */
int32_t ManualHistory::Find(const ManualHistoryData *data, const string &titleId, uint32_t version,
			    int32_t *page)
{
	int32_t language = 1;

	*page = 0;
	Framework *framework = Framework::Instance();
	if (framework != NULL)
		language = framework->GetLocale();

	m_index = -1;
	for (int32_t i = 0; i < MANUAL_HISTORY_ENTRY_NUM; i++) {
		if (sce_paf_strncmp(titleId.c_str(), data->entries[i].titleId,
				    titleId.length() + 1) == 0) {
			m_index = i;
			if (language == data->entries[i].language &&
			    version == data->entries[i].version)
				*page = data->entries[i].page;
			else
				*page = 0;
			break;
		}
	}

	m_count = -1;
	for (int32_t i = 0; i < MANUAL_HISTORY_ENTRY_NUM; i++) {
		if (data->entries[i].titleId[0] == '\0') {
			m_count = i;
			break;
		}
	}

	return 0;
}

int32_t ManualHistory::Load(const string &titleId, uint32_t version, int32_t *page)
{
	if (titleId.empty()) {
		*page = 0;
		return 0;
	}

	if (sceAppMgrLoadSafeMemory(&m_data, sizeof(m_data), 0) >= 0 &&
	    m_data.magic == MANUAL_HISTORY_MAGIC && m_data.version == MANUAL_HISTORY_VERSION &&
	    Find(&m_data, titleId, version, page) >= 0)
		return 0;

	*page = 0;
	return 0;
}

/* the title moved to the front */
int32_t ManualHistory::Insert(const string &titleId, int32_t page, int32_t version,
			      ManualHistoryData *data)
{
	if (m_index == -1) {
		int32_t num = MANUAL_HISTORY_ENTRY_NUM - 1;
		if (m_count != -1)
			num = m_count + 1;
		sce_paf_memmove(&data->entries[1], &data->entries[0], num * sizeof(data->entries[0]));
	} else {
		sce_paf_memmove(&data->entries[1], &data->entries[0],
				m_index * sizeof(data->entries[0]));
	}

	int32_t language = 1;
	Framework *framework = Framework::Instance();
	if (framework != NULL)
		language = framework->GetLocale();

	sce_paf_strncpy(data->entries[0].titleId, titleId.c_str(), titleId.length());
	data->entries[0].titleId[titleId.length()] = '\0';
	data->entries[0].page = page;
	data->entries[0].version = version;
	data->entries[0].language = language;
	m_index = 0;

	return 0;
}

int32_t ManualHistory::Save(const string &titleId, int32_t page, int32_t version)
{
	if (titleId.empty())
		return 0;

	m_data.magic = MANUAL_HISTORY_MAGIC;
	m_data.version = MANUAL_HISTORY_VERSION;
	sce_paf_memset(m_data.reserved, 0, sizeof(m_data.reserved));
	Insert(titleId, page, version, &m_data);

	int32_t ret = sceAppMgrSaveSafeMemory(&m_data, sizeof(m_data), 0);
	if (ret < 0)
		return ret;
	return 0;
}
