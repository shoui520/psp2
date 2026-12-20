#pragma once

#include <stddef.h>
#include <stdint.h>

#include "wp_bpm_archive.h"

class WpBpmStreamBase {
public:
	virtual void *getOffsetPtr(int offset, int size) = 0;
	virtual ~WpBpmStreamBase() {}
	virtual int close() { return 0; }

	void *m_data;
};

class WpBpmStream : public WpBpmStreamBase, public virtual BpmArchiveBase {
public:
	WpBpmStream();
	virtual ~WpBpmStream();
	virtual void *getOffsetPtr(int offset, int size);

	int load(const void *data);
};
