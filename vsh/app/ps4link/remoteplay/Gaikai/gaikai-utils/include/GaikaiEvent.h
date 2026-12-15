#ifndef GAIKAI_UTILS_GAIKAI_EVENT_H
#define GAIKAI_UTILS_GAIKAI_EVENT_H

#include <stddef.h>
#include <kernel.h>

class GaikaiEvent {
public:
	GaikaiEvent(bool initialState = false, const char *name = NULL);
	~GaikaiEvent();

	const char *getName() const;
	bool set();
	void reset();
	void wait();
	bool timedWait(int timeoutMs);
	bool isNotSet();
	bool isSet();
	GaikaiEvent &operator=(bool state);
	operator bool();
	bool signal();

	bool m_initialized;
	bool m_unused;
	const char *m_name;
	SceUID m_evfId;
};

#endif
