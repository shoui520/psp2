/* What a content's checks learn from one file and use for another. */
#ifndef CHECKER_PUB_CHECK_CONTEXT_H
#define CHECKER_PUB_CHECK_CONTEXT_H

#include <stdint.h>

#define CHECK_LANGUAGE_NUM	20
#define CHECK_REGION_NUM	6

/* the values as they were found; texts are empty and numbers -1 or 0 until then */
struct CheckInfo {
	void clear();

	bool isDisc() const
	{
		return hasDisc || hasGame || discFlags[0] || discFlags[1] || discFlags[2] ||
		       discFlags[3];
	}

	/* what the publishing tools' checker of PlayStation 3 contents finds of a disc */
	bool hasDisc;
	bool hasGame;
	bool hasUpdate;
	/* a program was read: the versions below are known */
	bool hasProgram;
	int programType;
	bool programFlags[4];
	bool contentFlags[2];
	bool attributeFlags[6];
	bool moduleFlags[4];
	bool usageFlags[3];
	char languages[CHECK_REGION_NUM][CHECK_LANGUAGE_NUM + 1];
	bool discFlags[4];
	bool hasTrophy;
	int trophyNum;
	int trophyGroupNum;
	int trophySetNum;
	bool installFlags[2];
	char contentId[32];
	char npCommunicationId[16];
	char titleId[16];
	char version[8];
	char systemVersion[8];
	char category[4];
	char titles[CHECK_LANGUAGE_NUM + 1][129];
	char attributeText[9];
	int parentalLevels[14];
	uint32_t attribute;
	int resolution;
	int soundFormat;
	int regionDeny;
	int programSdkVersion;
	int programSystemVersion;
	int trophySdkVersion;
	int trophySystemVersion;
	int paramSystemVersion;
	/* the highest of the contents checked so far */
	int highestSdkVersion;
	int highestSystemVersion;
};

/* a program's own names */
struct ProgramInfo {
	ProgramInfo()
	{
		m_name[0] = 0;
		m_module[0] = 0;
		m_library[0] = 0;
		m_isValid = 0;
	}

	void clear();

	char m_name[64];
	char m_module[32];
	char m_library[32];
	uint8_t m_isValid : 1;
	uint8_t m_isFirst : 1;
	bool m_hasError;
};

struct CheckContext {
	CheckContext();
	~CheckContext();

	ProgramInfo m_program;
	CheckInfo *m_info;
};

#endif
