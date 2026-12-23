/* A trophy set's archive, TROPHY.TRP. */
#ifndef CHECKER_PUB_TROPHY_ARCHIVE_H
#define CHECKER_PUB_TROPHY_ARCHIVE_H

#include <stdint.h>
#include "pub_stream.h"

#define TROPHY_NAME_SIZE	32
#define TROPHY_DIGEST_SIZE	20

class CTrophyConf;

class CTrophyArchive {
public:
	CTrophyArchive(CStream *stream);
	virtual ~CTrophyArchive();

	/* the system software that a set needs, by its archive and configuration */
	int getSystemVersion(const CTrophyConf *conf, int platform, uint32_t *version);

	struct Entry {
		char m_name[TROPHY_NAME_SIZE];
		uint64_t m_offset;
		uint64_t m_size;
		uint32_t m_flags;
	};

	bool m_valid;
	uint32_t m_version;
	int m_entryNum;
	uint32_t m_isDevelopment;
	uint8_t m_digest[TROPHY_DIGEST_SIZE];
	/* since version 3 */
	uint8_t m_flags[2];
	char m_serviceLabel[17];
	Entry *m_entries;
};

/* "AAAA00000_00" and "nn.nn" */
bool IsTrophyCommunicationId(const char *id);
bool IsTrophySetVersion(const char *version);

#endif
