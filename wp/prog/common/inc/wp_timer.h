#pragma once

#include <kernel/threadmgr.h>
#include <stdint.h>
#include <string>

class WpTimer {
public:
	explicit WpTimer(uint64_t duration);
	~WpTimer();

	int create(const char *name);
	int destroy();
	int start();
	int stop();
	int reset();
	uint64_t getTime();

private:
	int m_uid;
	std::string m_name;
	SceKernelSysClock m_time;
	uint64_t m_duration;
};
