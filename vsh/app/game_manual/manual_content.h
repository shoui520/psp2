/*
 * What the application database tells of the title: its version, its platform and whether its
 * manual starts with the health warning.
 */
#ifndef GAME_MANUAL_MANUAL_CONTENT_H
#define GAME_MANUAL_MANUAL_CONTENT_H

#include <stdint.h>
#include <std/string>

class ManualSource;
struct ManualSourceParam;

enum ManualContentType {
	MANUAL_CONTENT_UNKNOWN = 0,
	MANUAL_CONTENT_PSP = 1,
	MANUAL_CONTENT_PSP_OTHER = 2,
	MANUAL_CONTENT_PSONE = 3,
	MANUAL_CONTENT_GAME = 4,
	MANUAL_CONTENT_PSM = 5
};

class ManualContent {
public:
	ManualContent();
	~ManualContent();

	int32_t Load(const paf::string &titleId);
	static ManualSource *CreateSource(int32_t type, ManualSourceParam *param);

	uint32_t m_version;
	int32_t m_type;
	bool m_warning;
	int32_t m_region;
};

/* the title ID, the last name of the title's path */
int32_t ManualGetTitleId(const paf::string &path, paf::string *titleId);

#endif
