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
