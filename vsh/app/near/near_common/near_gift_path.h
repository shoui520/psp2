/*
 * Shared Near gift file path helpers and TitleAppDataMount (mount id 104).
 */
#ifndef NEAR_GIFT_PATH_H
#define NEAR_GIFT_PATH_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>

namespace near_common {

class TitleAppDataMount {
public:
	static TitleAppDataMount *GetInstance();
	static void ReleaseInstance();

	virtual ~TitleAppDataMount();

	int Mount(const char *titleId, char *outMountPoint);
	int Umount();
	int GetMountPoint(char *outMountPoint);

private:
	TitleAppDataMount();

	bool m_mounted;
	char m_mountPoint[16];
};

int ensureSendingGiftDir(const char *npCommId);
int appendGiftIdHex(SceUInt32 giftId, paf::string *outPath);
int getSendingGiftImagePath(const char *npCommId, SceUInt32 giftId, paf::string *outPath);
int getSendingGiftDataPath(const char *npCommId, SceUInt32 giftId, paf::string *outPath);
int removeSendingGiftDir(const char *npCommId);
int listSendingGiftDirs(paf::vector<paf::string> *outDirs, paf::string *outBasePath,
			unsigned int maxCount);

int buildReceivedGiftRelPath(const char *ownerJid, SceUInt32 giftId, paf::string *outPath);
int buildReceivedGiftFullPath(const char *ownerJid, SceUInt32 giftId, paf::string *outPath);
int getReceivedGiftImagePath(const char *ownerJid, SceUInt32 giftId, paf::string *outPath);
int getReceivedGiftDataPath(const char *ownerJid, SceUInt32 giftId, paf::string *outPath);
int removeReceivedGiftDir(const char *npCommId);
int listReceivedGiftDirs(paf::vector<paf::string> *outDirs, paf::string *outBasePath,
			 unsigned int maxCount);

} /* namespace near_common */

#endif /* NEAR_GIFT_PATH_H */
