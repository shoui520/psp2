#ifndef GAIKAI_UTILS_NET_BUFFER_H
#define GAIKAI_UTILS_NET_BUFFER_H

#include <stddef.h>
#include <net.h>
#include <vector>

int gkNetShowIfconfig(void *buf, int num);

class NetBuffer {
public:
	NetBuffer();
	~NetBuffer();

	void append(void *data, size_t size);
	void append(const NetBuffer &other);
	size_t getBufferCount() const;
	void *getBuffer(size_t index) const;
	size_t getBufferSize(size_t index) const;
	void truncate(size_t count);

	std::vector<SceNetIovec> m_iovecs;
	size_t m_totalSize;
};

#endif
