/* A trophy set's configuration: TROPCONF.SFM and its translations. */
#ifndef CHECKER_PUB_TROPHY_CONF_H
#define CHECKER_PUB_TROPHY_CONF_H

#include <stdint.h>
#include "pub_stream.h"

#define TROPHY_GROUP_MAX	32
#define TROPHY_MAX		128
#define TROPHY_GROUP_NONE	0xff

class CXmlReader;

class CTrophyConf {
public:
	enum Platform {
		PLATFORM_PS3 = 1,
		PLATFORM_PSP2 = 2,
		PLATFORM_PS4 = 4
	};

	enum Policy {
		POLICY_UNKNOWN = 0,
		POLICY_LARGE = 1,
		POLICY_SMALL = 2,
		POLICY_FREEMIUM = 3
	};

	enum Grade {
		GRADE_GOLD = 0,
		GRADE_SILVER = 1,
		GRADE_BRONZE = 2,
		GRADE_PLATINUM = 3
	};

	struct Trophy {
		uint8_t m_isHidden : 1;
		uint8_t m_grade : 2;
		uint8_t m_isForPlatinum : 1;
		uint8_t m_group;
		char *m_name;
		char *m_detail;
	};

	CTrophyConf();
	~CTrophyConf();

	void clear();
	/* one that is encrypted cannot be read */
	int load(CStream *stream, bool isEncrypted);

	uint8_t m_hasTexts : 1;
	uint8_t m_isSigned : 1;
	uint8_t m_platform;
	uint8_t m_policy;
	uint8_t m_trophyNum;
	uint8_t m_groupNum;
	char m_version[8];
	char m_npCommunicationId[16];
	char m_setVersion[8];
	char *m_titleName;
	char *m_titleDetail;
	char *m_groupNames[TROPHY_GROUP_MAX];
	char *m_groupDetails[TROPHY_GROUP_MAX];
	Trophy *m_trophies;
};

/* a configuration that is a file of its own */
class CTrophyConfFile {
public:
	CTrophyConfFile(CStream *stream, bool isEncrypted);
	virtual ~CTrophyConfFile()
	{
	}

	bool m_valid;
	CTrophyConf m_conf;
};

#endif
