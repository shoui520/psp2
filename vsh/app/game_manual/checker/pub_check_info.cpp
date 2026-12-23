#include <stddef.h>
#include "pub_check_context.h"

void CheckInfo::clear()
{
	char *data = (char *)this;

	for (uint32_t i = 0; i < sizeof(*this); i++)
		data[i] = 0;
	hasDisc = false;
	hasGame = false;
	hasUpdate = false;
	hasProgram = false;
	programType = 0;
	for (int i = 0; i < 4; i++)
		programFlags[i] = false;
	contentFlags[0] = false;
	contentFlags[1] = false;
	for (int i = 0; i < 6; i++)
		attributeFlags[i] = false;
	for (int i = 0; i < 4; i++)
		moduleFlags[i] = false;
	for (int i = 0; i < 3; i++)
		usageFlags[i] = false;
	for (int i = 0; i < CHECK_REGION_NUM; i++)
		languages[i][0] = 0;
	for (int i = 0; i < CHECK_LANGUAGE_NUM; i++) {
		for (int j = 0; j < CHECK_REGION_NUM; j++)
			languages[j][i + 1] = 0;
		titles[i + 1][0] = 0;
	}
	hasTrophy = false;
	trophyGroupNum = 0;
	trophySetNum = 0;
	trophyNum = 0;
	for (int i = 0; i < 4; i++)
		discFlags[i] = false;
	installFlags[0] = false;
	installFlags[1] = false;
	contentId[0] = 0;
	npCommunicationId[0] = 0;
	category[0] = 0;
	titleId[0] = 0;
	titles[0][0] = 0;
	version[0] = 0;
	systemVersion[0] = 0;
	attributeText[0] = 0;
	for (int i = 0; i < 14; i++)
		parentalLevels[i] = -1;
	attribute = 0;
	resolution = 0;
	soundFormat = 0;
	regionDeny = 0;
	programSdkVersion = 0;
	programSystemVersion = 0;
	trophySdkVersion = 0;
	trophySystemVersion = 0;
	paramSystemVersion = 0;
	highestSdkVersion = 0;
	highestSystemVersion = 0;
}
