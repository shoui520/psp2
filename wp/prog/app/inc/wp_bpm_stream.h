#pragma once

#include <stddef.h>
#include <stdint.h>

#include "wp_bpm_archive.h"

class WpBpmStream : public virtual BpmArchiveBase {
public:
	WpBpmStream();
	virtual void *getOffsetPtr(int offset, int size);
	virtual ~WpBpmStream();
	virtual int isCustom() { return 0; }

	int load(const void *data);

	void *m_data;
};
