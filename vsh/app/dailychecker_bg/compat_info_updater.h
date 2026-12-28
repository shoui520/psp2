#pragma once

#include <scetypes.h>

#define COMPAT_BUF_SIZE		0x21350u

struct CompatInfoUpdater {
	SceUInt8 buf[COMPAT_BUF_SIZE];

	CompatInfoUpdater();
	~CompatInfoUpdater();
	int DownloadAndExtract(void);
	void Cancel(void);
};
