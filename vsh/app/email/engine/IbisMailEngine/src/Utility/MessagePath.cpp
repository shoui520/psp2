#include "../Data/Message.h"
#include <libkernel/libkernel.h>

int emailFormatMessageDir(int messageId, char *dst, SceSize dstMaxSize)
{
	return sceClibSnprintf(dst, dstMaxSize, "message/%02d/%02d",
			       (messageId / 10000) % 100, (messageId / 100) % 100);
}

int emailGetMessageDirLeaf(int messageId)
{
	return messageId % 100;
}

StringBase *emailBuildMessagePartPath(const StringBase *messageDir, int messageId, int partIndex)
{
	StringBase *path = new StringBase(messageDir);
	if (path != NULL) {
		char name[32];
		sceClibSnprintf(name, sizeof(name), "/%02d.Part.%d.dat", messageId % 100, partIndex);
		path->Append(name, -1);
	}
	return path;
}
