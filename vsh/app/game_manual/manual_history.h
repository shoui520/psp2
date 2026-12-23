/* The last page read of each title, kept in the application's safe memory. */
#ifndef GAME_MANUAL_MANUAL_HISTORY_H
#define GAME_MANUAL_MANUAL_HISTORY_H

#include <stdint.h>
#include <std/string>

#define MANUAL_HISTORY_MAGIC		0x434D4756	/* "VGMC" */
#define MANUAL_HISTORY_VERSION		0
#define MANUAL_HISTORY_ENTRY_NUM	100

struct ManualHistoryEntry {
	char titleId[12];
	uint16_t page;
	uint16_t version;
	uint16_t language;
	uint16_t pad;
};

struct ManualHistoryData {
	uint32_t magic;
	uint32_t version;
	uint8_t reserved[24];
	ManualHistoryEntry entries[MANUAL_HISTORY_ENTRY_NUM];
};

class ManualHistory {
public:
	ManualHistory();
	~ManualHistory();

	int32_t Find(const ManualHistoryData *data, const paf::string &titleId, uint32_t version,
		     int32_t *page);
	int32_t Load(const paf::string &titleId, uint32_t version, int32_t *page);
	int32_t Insert(const paf::string &titleId, int32_t page, int32_t version,
		       ManualHistoryData *data);
	int32_t Save(const paf::string &titleId, int32_t page, int32_t version);

	ManualHistoryData m_data;
	int32_t m_index;
	int32_t m_count;
};

#endif
