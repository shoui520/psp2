/*
 * The stream library's plugins: tables of functions the library reaches the system through
 * (memory, threads, mutexes, semaphores), the HTTP transport it registers for the "http:" and
 * "https:" schemes, and the AES-128 decrypter of encrypted HLS segments.
 */
#ifndef LS_PLUGIN_H
#define LS_PLUGIN_H

#include <scetypes.h>
#include <sbl/libaes.h>
#include "be_log.h"

/* What the library reports to the host's listener. */
typedef struct LsEvent {
	int id;
	int type;
	int code;
	int reserved;
} LsEvent;

#define LS_EVENT_ERROR			2	/* code: the SceHttp error */
#define LS_EVENT_HTTP_STATUS		7	/* code: the unexpected HTTP status */
#define LS_EVENT_REPEATED_FAILURE	8	/* code: the last error after three failed opens */

class LsEventListener {
public:
	virtual ~LsEventListener();
	virtual void OnEvent(const LsEvent *event) = 0;
};

/* Memory. */
typedef struct LsMemPlugin {
	int (*alloc)(SceSize alignment, SceSize size, void **memory);
	int (*free)(void *memory);
} LsMemPlugin;

/* Threads: the special priorities are relative to the creating thread's. */
#define LS_THREAD_PRIORITY_HIGHER	(-999999999)
#define LS_THREAD_PRIORITY_SAME		(-999999998)
#define LS_THREAD_PRIORITY_LOWER	(-999999997)

#define LS_THREAD_STACK_SIZE_MIN	0x400

typedef int (*LsThreadFunc)(void *arg);

typedef struct LsThread {
	SceUID id;
	LsThreadFunc func;
	void *arg;
	bool started;
} LsThread;

typedef struct LsThreadPlugin {
	int (*create)(LsThreadFunc func, void *arg, int priority, SceSize stackSize, const char *name,
		LsThread **thread);
	int (*join)(LsThread *thread, SceUInt32 timeout);
	int (*isCurrent)(LsThread *thread, char *isCurrent);
	int (*sleep)(SceUInt32 us);
	int (*exit)(void);
	int (*destroy)(LsThread **thread, SceUInt32 timeout);
} LsThreadPlugin;

/* Mutexes: a timeout of 0 waits forever, LS_MUTEX_TRY_LOCK does not wait. */
#define LS_MUTEX_TRY_LOCK	(-1)

typedef struct LsMutex {
	int mutex;
} LsMutex;

typedef struct LsMutexPlugin {
	int (*create)(const char *name, LsMutex **mutex);
	int (*lock)(LsMutex *mutex, int timeoutMs);
	int (*unlock)(LsMutex *mutex);
	int (*destroy)(LsMutex **mutex);
} LsMutexPlugin;

/* Semaphores: a timeout of 0 waits forever. */
typedef struct LsSemaPlugin {
	int (*create)(int maxCount, const char *name, SceUID *sema);
	int (*wait)(SceUID sema, SceUInt32 timeoutMs);
	int (*signal)(SceUID sema);
	int (*destroy)(SceUID *sema);
} LsSemaPlugin;

extern LsMemPlugin g_lsOsMemPlugin;
extern LsThreadPlugin g_lsOsThreadPlugin;
extern LsMutexPlugin g_lsOsMutexPlugin;
extern LsSemaPlugin g_lsOsSemaPlugin;

int lsOsMemAlloc(SceSize alignment, SceSize size, void **memory);
int lsOsMemFree(void *memory);
int lsOsThreadExit(void);
int lsOsThreadDestroy(LsThread **thread, SceUInt32 timeout);
int lsOsSemaDestroy(SceUID *sema);
int lsOsThreadCreate(LsThreadFunc func, void *arg, int priority, SceSize stackSize, const char *name,
	LsThread **thread);
int lsOsThreadJoin(LsThread *thread, SceUInt32 timeout);
int lsOsThreadIsCurrent(LsThread *thread, char *isCurrent);
int lsOsThreadSleep(SceUInt32 us);
int lsOsMutexCreate(const char *name, LsMutex **mutex);
int lsOsMutexLock(LsMutex *mutex, int timeoutMs);
int lsOsMutexUnlock(LsMutex *mutex);
int lsOsMutexDestroy(LsMutex **mutex);
int lsOsSemaCreate(int maxCount, const char *name, SceUID *sema);
int lsOsSemaWait(SceUID sema, SceUInt32 timeoutMs);
int lsOsSemaSignal(SceUID sema);

/* Decryption of encrypted segments, by the playlist's method name. */
typedef struct LsCryptoPlugin {
	int (*getVersion)(void);
	int (*open)(int *handle);
	int (*decrypt)(int handle, const SceUInt8 *source, SceUInt32 size, const void *key, SceUInt32 keySize,
		const SceUInt8 *iv, SceUInt32 nextIvSize, int padding, SceUInt8 *destination, SceUInt32 destinationSize,
		SceUInt32 *decryptedSize, void *nextIv);
	int (*encrypt)(int handle);
	int (*close)(int *handle);
} LsCryptoPlugin;

#define LS_AES_PADDING_NONE	0
#define LS_AES_PADDING_WORDS	1	/* 4, 8, 12 or 16 bytes, each holding the pad length */
#define LS_AES_PADDING_PKCS7	2

/* The key schedule with the chaining block of the running CBC decryption. */
typedef struct LsAesState {
	SceAesContext context;
	SceUInt8 iv[32];
} LsAesState;

/* The library's table of decrypters by method name; a null plugin removes the method. */
int lsCryptoRegisterPlugin(const char *method, const LsCryptoPlugin *plugin);

int lsAesGetVersion(void);
int lsAesOpen(int *handle);
int lsAesDecrypt(int handle, const SceUInt8 *source, SceUInt32 size, const void *key, SceUInt32 keySize,
	const SceUInt8 *iv, SceUInt32 nextIvSize, int padding, SceUInt8 *destination, SceUInt32 destinationSize,
	SceUInt32 *decryptedSize, void *nextIv);
int lsAesEncrypt(int handle);
int lsAesClose(int *handle);
int lsAesPluginRegister(void);
int lsAesPluginUnregister(void);

/* The HTTP transport. */
typedef struct LsHttpHandle {
	SceUInt64 remaining;
	SceUInt64 contentLength;
	SceInt32 templateId;
	SceInt32 connectionId;
	SceInt32 requestId;
	SceInt32 lastError;
	SceUInt8 chunked;	/* the response has no content length */
	SceUInt8 active;
} LsHttpHandle;

typedef struct LsHttpPlugin {
	int (*open)(const char *url, SceUInt64 offset, SceUInt32 timeoutMs, LsHttpHandle **handle);
	int (*getContentLength)(LsHttpHandle *handle, SceUInt64 *length);
	int (*read)(LsHttpHandle *handle, void *buffer, SceUInt32 size, SceUInt32 timeoutMs,
		SceUInt32 *readSize);
	int (*abort)(LsHttpHandle *handle);
	int (*close)(LsHttpHandle **handle);
	int (*getLastError)(LsHttpHandle *handle, int *error);
} LsHttpPlugin;

typedef struct LsHttpPluginConfig {
	int flags;
} LsHttpPluginConfig;

/* The library's table of transports by URL scheme; a null plugin removes the scheme. */
int lsIoRegisterPlugin(const char *scheme, const LsHttpPlugin *plugin);

void lsHttpSetTimeout(LsHttpHandle *handle, SceUInt32 timeoutMs);
int lsHttpOpenWithEncoding(const char *url, SceUInt64 offset, SceUInt32 timeoutMs, LsHttpHandle **handle,
	const char *acceptEncoding);
int lsHttpOpen(const char *url, SceUInt64 offset, SceUInt32 timeoutMs, LsHttpHandle **handle);
int lsHttpGetContentLength(LsHttpHandle *handle, SceUInt64 *length);
int lsHttpRead(LsHttpHandle *handle, void *buffer, SceUInt32 size, SceUInt32 timeoutMs, SceUInt32 *readSize);
int lsHttpAbort(LsHttpHandle *handle);
int lsHttpClose(LsHttpHandle **handle);
int lsHttpGetLastError(LsHttpHandle *handle, int *error);
int lsHttpPluginInit(int *version);
void lsHttpPluginUnregister(void);
int lsHttpPluginRegister(const LsHttpPluginConfig *config);
int lsHttpGetFile(const char *url, SceUInt32 maxSize, char **buffer, SceUInt32 *size, const char *acceptEncoding,
	SceUInt32 timeoutMs);
int lsHttpSetUserAgent(const char *userAgent);
int lsHttpSetEventListener(LsEventListener *listener);
int lsHttpSetCustomPlugin(const LsHttpPlugin *plugin);
void lsHttpSetResolveConfig(SceUInt32 timeoutMs, SceUInt32 retry);

#endif
