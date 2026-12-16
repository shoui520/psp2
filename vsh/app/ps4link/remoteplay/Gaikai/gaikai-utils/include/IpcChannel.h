#ifndef GAIKAI_UTILS_IPC_CHANNEL_H
#define GAIKAI_UTILS_IPC_CHANNEL_H

#include <stddef.h>
#include <string>

class IpcChannelImpl {
public:
	virtual ~IpcChannelImpl() {}
	virtual bool open(int *timeoutMs) = 0;
	virtual bool connect(int timeoutMs) = 0;
	virtual bool read(std::string &out, int *timeoutMs) = 0;
	virtual bool readRaw(void *buf, size_t size, int *timeoutMs) = 0;
	virtual bool write(const void *data, size_t size, int *timeoutMs) = 0;
	virtual bool close() = 0;
	virtual bool isOpen() const = 0;
	virtual bool isConnected() const = 0;
	virtual bool flush() = 0;
	virtual void cancel() = 0;
};

class IpcChannel {
public:
	IpcChannel(const char *name, bool isServer, bool nonBlocking);
	~IpcChannel();

	bool open(int *timeoutMs);
	bool connect(int timeoutMs);
	bool read(std::string &out, int *timeoutMs);
	bool readRaw(void *buf, size_t size, int *timeoutMs);
	bool write(const void *data, size_t size, int *timeoutMs);
	bool close();
	void cancel();

private:
	IpcChannelImpl *m_impl;
};

#endif
