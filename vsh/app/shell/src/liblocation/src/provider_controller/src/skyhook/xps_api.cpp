#include "xps_api.h"
#include "wps_api.h"

#include "config.h"
#include "md4.h"
#include "tiling.h"
#include "wps_spi.h"

#include <memory>
#include <string>
#include <utility>

namespace WPS {

namespace {

const char *kDefaultUsername = "dru28huqeget";
const char *kRealm = "Sony";
const char *kTileDir = "ur0:liblocation/";
extern const unsigned int kMaxTileSession = 0x400000;
extern const unsigned int kMaxTileTotal = 0xA00000;

/* 0x810304b4 */
__attribute__((noinline)) SPI::Event *createSignaledEvent()
{
	SPI::Event *ev = SPI::Event::newInstance();
	ev->signal();
	return ev;
}

class LazyMutex {
public:
	inline __attribute__((always_inline)) LazyMutex() : _mutex(NULL) {}

	/* 0x81030484 */
	~LazyMutex()
	{
		if (_mutex != NULL)
			delete _mutex;
		_mutex = NULL;
	}

	/* 0x8102fbf0 */
	SPI::Mutex *get()
	{
		if (_mutex == NULL)
			_mutex = SPI::Mutex::newInstance();
		return _mutex;
	}

private:
	SPI::Mutex *_mutex;
};

class LazyEvent {
public:
	inline __attribute__((always_inline)) LazyEvent() : _event(NULL) {}

	/* 0x8103049c */
	~LazyEvent()
	{
		if (_event != NULL)
			delete _event;
		_event = NULL;
	}

	/* 0x8102fc4c */
	SPI::Event *get()
	{
		if (_event == NULL)
			_event = createSignaledEvent();
		return _event;
	}

private:
	SPI::Event *_event;
};

class AtomicBool {
public:
	inline __attribute__((always_inline)) explicit AtomicBool(LazyMutex &mutex, bool initial = false)
		: _mutex(&mutex), _value(initial)
	{}

	/* 0x8102fc14 */
	bool get()
	{
		SPI::Mutex *m = _mutex->get();
		m->lock();
		bool v = _value;
		m->unlock();
		return v;
	}

	/* 0x8102ff54 */
	bool exchange(bool newValue)
	{
		SPI::Mutex *m = _mutex->get();
		m->lock();
		bool old = _value;
		_value = newValue;
		m->unlock();
		return old;
	}

private:
	LazyMutex *_mutex;
	bool _value;
};

class BusyFlagGuard {
public:
	/* 0x81030294 */
	__attribute__((noinline)) explicit BusyFlagGuard(AtomicBool &flag)
		: _flag(&flag), _acquired(!flag.exchange(true))
	{}

	/* 0x81030280 */
	~BusyFlagGuard()
	{
		if (_acquired)
			_flag->exchange(false);
	}

	bool acquired() const { return _acquired; }

private:
	AtomicBool *_flag;
	bool _acquired;
};

/* 0x8102ff84 */
int convertReturnCode(int code)
{
	switch (code) {
	case WPS_OK:
		return XPS_OK;
	case WPS_ERROR_NO_RADIO_AVAILABLE:
		return XPS_ERROR_NO_RADIO_AVAILABLE;
	case WPS_ERROR_NO_WIFI_IN_RANGE:
		return XPS_ERROR_NO_WIFI_IN_RANGE;
	case WPS_ERROR_SERVER_UNAVAILABLE:
	case WPS_ERROR_PROXY_UNAUTHORIZED:
	case WPS_ERROR_TIMEOUT:
		return XPS_ERROR_SERVER_UNAVAILABLE;
	case WPS_ERROR_PERMISSION_DENIED:
		return XPS_ERROR_PERMISSION_DENIED;
	case WPS_ERROR:
		return XPS_ERROR;
	default:
		return XPS_ERROR_LOCATION_CANNOT_BE_DETERMINED;
	}
}

/* 0x8103018c */
const XPS_Location *convertLocation(const WPS_Location *wpsLoc, XPS_Location *xpsLoc)
{
	if (wpsLoc == NULL)
		return NULL;
	xpsLoc->latitude = wpsLoc->latitude;
	xpsLoc->longitude = wpsLoc->longitude;
	xpsLoc->hpe = wpsLoc->hpe;
	xpsLoc->altitude = wpsLoc->altitude;
	xpsLoc->age = wpsLoc->age;
	xpsLoc->speed = wpsLoc->speed;
	xpsLoc->bearing = wpsLoc->bearing;
	return xpsLoc;
}

/* 0x8100ba24 */
__attribute__((noinline))
Logger &getLogger();
/* 0x8100c024 */
std::string formatWpsLocation(const WPS_Location &loc);

struct LocationCallbackBinding {
	XPS_LocationCallback fn;
	void *arg;

	/* 0x810301d0 */
	void invoke(int wpsCode, const WPS_Location *loc, const WPS_IPLocation *ipLoc) const
	{
		int xpsCode = convertReturnCode(wpsCode);
		if (xpsCode == XPS_OK) {
			if (getLogger().isInfoEnabled()) {
				std::string formatted = formatWpsLocation(*loc);
				getLogger().info("invoking callback: %s", formatted.c_str());
			}
		} else {
			loc = NULL;
			getLogger().debug("invoking callback(%d)", xpsCode);
		}
		if (fn != NULL) {
			XPS_Location xpsLoc;
			fn(arg, xpsCode, convertLocation(loc, &xpsLoc), ipLoc);
		}
	}
};

struct CancelCallbackBinding {
	XPS_CancelCallback fn;
	void *arg;

	/* 0x810304cc */
	/* 0x810304cc */
	__attribute__((noinline)) void invoke() const
	{
		if (fn != NULL)
			fn(arg);
	}
};

/* 0x810863b0 */
LazyMutex s_mutex;
/* 0x810863b4 */
LazyEvent s_taskDoneEvent;
/* 0x810863b8 */
unsigned long s_regRetryTick = kInvalidTimestamp;
/* 0x8108585c */
WPS_SimpleAuthentication s_auth = { NULL, kRealm };
/* 0x810863c0..0x810863e4 */
AtomicBool s_loaded(s_mutex);
AtomicBool s_loadUnloadBusy(s_mutex);
AtomicBool s_offlineBusy(s_mutex);
AtomicBool s_cellBusy(s_mutex);
AtomicBool s_tuneBusy(s_mutex);

/* 0x81085838..0x81085858 */
SceUID s_taskId = -1;
bool s_cancelling = false;
unsigned long s_periodMs = 0;
LocationCallbackBinding s_locationCb = { NULL, NULL };
LocationCallbackBinding s_offlineCb = { NULL, NULL };
CancelCallbackBinding s_cancelCb = { NULL, NULL };

int periodicCallback(void *arg, int code, const WPS_Location *loc, const WPS_IPLocation *ipLoc);
int periodicCancelCallback(void *arg, int code, const WPS_Location *loc, const WPS_IPLocation *ipLoc);
int offlineCallback(void *arg, int code, const WPS_Location *loc, const WPS_IPLocation *ipLoc);
void registrationCallback(void *arg, int code);
int tilingCallback(void *arg, unsigned int tilesDone, unsigned int tilesTotal);
void *xpsTaskEntry(void *arg);

/* 0x8100ba24 */
Logger &getLogger()
{
	static Logger logger("Skyhook_XPS");
	return logger;
}

/* 0x8100ba8c */
bool checkLoaded()
{
	SPI::MutexLock lock(s_mutex.get());
	if (!s_loaded.get()) {
		getLogger().error("XPS not loaded");
		return false;
	}
	if (s_loadUnloadBusy.get()) {
		getLogger().error("XPS is busy loading");
		return false;
	}
	return true;
}

/* 0x8100bb32 */
bool isCancelling()
{
	SPI::MutexLock lock(s_mutex.get());
	return s_cancelling;
}

/* 0x8100bb6e */
bool isTaskStopped()
{
	SPI::MutexLock lock(s_mutex.get());
	return s_taskId == -1;
}

/* 0x8100bef8 */
__attribute__((noinline))
std::pair<unsigned char *, size_t> getOfflineTokenPair(const unsigned char *key, size_t keyLen)
{
	unsigned char *token = NULL;
	size_t tokenLen = 0;
	SPI::MutexLock lock(s_mutex.get());
	if (checkLoaded()) {
		int rc = WPS_get_offline_token(&s_auth, key, keyLen, &token, &tokenLen);
		if (rc != WPS_OK) {
			getLogger().warn("unable to retrieve token: %d", rc);
			token = NULL;
			tokenLen = 0;
		}
	}
	return std::make_pair(token, tokenLen);
}

/* 0x8100c024 */
std::string formatWpsLocation(const WPS_Location &loc)
{
	char buf[64];
	SPI::snprintf(buf, sizeof(buf),
		"%f, %f +/-%.1fm (%d+%d+%d) %.2fkm/h %.2f %lums",
		loc.latitude, loc.longitude, loc.hpe,
		loc.nap, loc.ncell, loc.nsat,
		loc.speed, loc.bearing, loc.age);
	return std::string(buf);
}

/* 0x8100c29a */
std::string loadSavedUsername(SPI::Preferences *prefs)
{
	if (prefs == NULL) {
		getLogger().warn("unable to create preferences");
		return "";
	}
	if (prefs->open(s_auth.realm) != 0) {
		getLogger().warn("unable to open preferences: %s", s_auth.realm);
		return "";
	}
	std::string username;
	if (prefs->get(kDefaultUsername, username) != 0) {
		getLogger().warn("username not found in preferences: %s", kDefaultUsername);
		return "";
	}
	getLogger().debug("found saved username: %s", username.c_str());
	return username;
}

/* 0x8100c3de */
std::string generateBackwardsCompatUsername()
{
	std::auto_ptr<SPI::GSMAdapter> adapter(SPI::GSMAdapter::newInstance());
	if (adapter.get() == NULL) {
		getLogger().warn("unable to create adapter to retrieve device ID");
		return "";
	}
	std::string deviceId;
	if (adapter->getDeviceUniqueId(deviceId) != 0) {
		getLogger().warn("unable to retrieve device ID");
		return "";
	}
	if (deviceId.size() < 12) {
		getLogger().warn("invalid device ID: %s", deviceId.c_str());
		return "";
	}
	getLogger().debug("device ID = %s", deviceId.c_str());

	MD4_CTX ctx;
	unsigned char digest[16];
	MD4Init(&ctx);
	MD4Update(&ctx, reinterpret_cast<const unsigned char *>(deviceId.c_str()),
		static_cast<unsigned int>(deviceId.size()));
	MD4Final(digest, &ctx);

	char buf[64];
	SPI::snprintf(buf, sizeof(buf),
		"%.8s-%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
		deviceId.c_str(),
		digest[0], digest[1], digest[2], digest[3],
		digest[4], digest[5], digest[6], digest[7],
		digest[8], digest[9], digest[10], digest[11],
		digest[12], digest[13], digest[14], digest[15]);
	return std::string(buf);
}

/* 0x8100c5b0 */
bool initAuth()
{
	if (s_auth.username != NULL)
		return s_auth.username != kDefaultUsername;

	static std::string savedUsername = loadSavedUsername(
		std::auto_ptr<SPI::Preferences>(SPI::Preferences::newInstance()).get());

	std::string generated = generateBackwardsCompatUsername();
	if (generated.empty()) {
		getLogger().warn("cannot generate username");
		savedUsername.clear();
		s_auth.username = kDefaultUsername;
		return false;
	}
	getLogger().debug("backwards compatible generated username: %s", generated.c_str());
	if (generated != savedUsername) {
		getLogger().debug("backwards compatible username doesn't match");
		savedUsername.clear();
		s_auth.username = kDefaultUsername;
		return false;
	}
	getLogger().debug("using backwards compatible username");
	s_auth.username = savedUsername.c_str();
	return true;
}

/* 0x8100cd34 */
void maybeRetryRegistration(bool force)
{
	if (s_regRetryTick == kInvalidTimestamp)
		return;
	if (!force) {
		if (SPI::getTickCountMs() - s_regRetryTick < 5000)
			return;
	}
	s_regRetryTick = kInvalidTimestamp;
	s_mutex.get()->unlock();
	getLogger().debug("time to retry registration...");
	getLogger().debug("registering...");
	WPS_register_user(&s_auth, NULL, registrationCallback, NULL);
	s_mutex.get()->lock();
}

/* 0x8100cdfa */
int tilingCallback(void *arg, unsigned int tilesDone, unsigned int tilesTotal)
{
	(void)arg;
	getLogger().debug("tiling_callback(%d/%d)", tilesDone, tilesTotal);
	{
		SPI::MutexLock lock(s_mutex.get());
		if (s_regRetryTick != kInvalidTimestamp && tilesTotal != 0) {
			getLogger().debug("no need to register user because remote tiling succeeded");
			s_regRetryTick = kInvalidTimestamp;
		}
		if (!s_loaded.get()) {
			getLogger().debug("tiling callback invoked while XPS is unloading");
			return WPS_STOP;
		}
		if (isCancelling() || isTaskStopped()) {
			getLogger().debug("tiling callback invoked while task is cancelling or not running");
			return (tilesDone == 0) ? WPS_CONTINUE : WPS_STOP;
		}
	}
	return SPI::skyhook_network_allows_tiling(tilesDone, tilesTotal) ? WPS_CONTINUE : WPS_STOP;
}

/* 0x8100cf02 */
int periodicCallback(void *arg, int code, const WPS_Location *loc, const WPS_IPLocation *ipLoc)
{
	(void)arg;
	getLogger().debug("periodic_callback(%d)", code);
	LocationCallbackBinding cb;
	{
		SPI::MutexLock lock(s_mutex.get());
		if (s_regRetryTick != kInvalidTimestamp && code == WPS_OK && loc->ncell > 0) {
			getLogger().debug("no need to register user because remote cell location succeeded");
			s_regRetryTick = kInvalidTimestamp;
		}
		if (!s_loaded.get()) {
			getLogger().debug("stopping since unloading in periodic callback");
			return WPS_STOP;
		}
		maybeRetryRegistration(false);
		if (isCancelling() || isTaskStopped()) {
			getLogger().debug("stopping since cancelling in periodic callback");
			return WPS_STOP;
		}
		cb = s_locationCb;
	}
	cb.invoke(code, loc, ipLoc);
	return WPS_CONTINUE;
}

/* 0x8100d02a */
int periodicCancelCallback(void *arg, int code, const WPS_Location *loc, const WPS_IPLocation *ipLoc)
{
	(void)arg;
	(void)code;
	(void)loc;
	(void)ipLoc;
	getLogger().debug("periodic_cancel_callback");
	return WPS_STOP;
}

/* 0x8100d040 */
int offlineCallback(void *arg, int code, const WPS_Location *loc, const WPS_IPLocation *ipLoc)
{
	(void)arg;
	getLogger().debug("offline_callback(%d)", code);
	LocationCallbackBinding cb;
	{
		SPI::MutexLock lock(s_mutex.get());
		cb = s_offlineCb;
	}
	cb.invoke(code, loc, ipLoc);
	return WPS_STOP;
}

/* 0x8100d0cc */
void registrationCallback(void *arg, int code)
{
	(void)arg;
	getLogger().debug("registration_callback(%d)", code);
	SPI::MutexLock lock(s_mutex.get());
	if (code == WPS_OK) {
		getLogger().info("registered successfully");
	} else {
		getLogger().error("registration failed: %d", code);
		if (!s_loaded.get()) {
			getLogger().debug("registration callback invoked while XPS is unloading");
		} else {
			getLogger().debug("waiting %dsec before trying again...", 5);
			s_regRetryTick = SPI::getTickCountMs();
		}
	}
}

/* 0x8100d19c */
void runPeriodicLocation()
{
	if (isCancelling())
		return;
	getLogger().debug("starting WPS_periodic_location...");
	unsigned long period;
	{
		SPI::MutexLock lock(s_mutex.get());
		maybeRetryRegistration(true);
		period = s_periodMs;
	}
	WPS_stop_background_scanning();
	int rc = WPS_periodic_location(&s_auth, LOOKUP_NONE,
		period, 0, periodicCallback, NULL);
	getLogger().debug("WPS_periodic_location returned: %d", rc);
	if (checkLoaded() && WPS_start_background_scanning() != WPS_OK)
		getLogger().warn("async background scanning failed");
}

/* 0x8100d250 */
void *xpsTaskEntry(void *arg)
{
	(void)arg;
	getLogger().debug("XPS task started");
	runPeriodicLocation();

	bool cancelling;
	CancelCallbackBinding cancelCb;
	{
		SPI::MutexLock lock(s_mutex.get());
		cancelling = isCancelling();
		cancelCb = s_cancelCb;
	}
	if (cancelling) {
		getLogger().debug("invoking cancel callback");
		cancelCb.invoke();
	}

	SceUID taskId;
	{
		SPI::MutexLock lock(s_mutex.get());
		taskId = s_taskId;
		s_taskId = -1;
		s_taskDoneEvent.get()->signal();
		s_cancelling = false;
		s_cancelCb.fn = NULL;
		s_cancelCb.arg = NULL;
	}
	getLogger().debug("deleting task %x...", taskId);
	SPI::skyhook_task_delete(taskId);
	return NULL;
}

} /* namespace */

extern "C" {

/* 0x8100bbb4 */
void *XPS_location(unsigned long periodMs, XPS_LocationCallback callback, void *arg)
{
	getLogger().debug("XPS location");
	SPI::MutexLock lock(s_mutex.get());
	if (!checkLoaded())
		return NULL;
	if (isCancelling()) {
		getLogger().error("XPS task (%x) cancelling...", s_taskId);
		return NULL;
	}
	if (periodMs == 0) {
		getLogger().error("invalid millisecs (0)");
		return NULL;
	}
	if (callback == NULL) {
		getLogger().error("invalid callback (NULL)");
		return NULL;
	}

	s_periodMs = periodMs;
	s_locationCb.fn = callback;
	s_locationCb.arg = arg;

	if (!isTaskStopped()) {
		getLogger().debug("XPS task (%x) already running", s_taskId);
		int rc = WPS_reset_periodic_location(&s_auth, LOOKUP_NONE,
			s_periodMs, 0, periodicCallback, NULL);
		getLogger().debug("WPS_reset_periodic_location() returned %d", rc);
		return (rc == WPS_OK) ? static_cast<void *>(&s_locationCb) : NULL;
	}

	getLogger().debug("starting XPS task...");
	s_taskDoneEvent.get()->clear();
	std::string name = "XpsMain_" + SPI::ltoa(
		reinterpret_cast<long>(&XPS_location), 16);
	s_taskId = SPI::skyhook_task_create(name.c_str(), xpsTaskEntry, NULL);
	if (s_taskId == -1) {
		getLogger().error("unable to create task");
		s_taskDoneEvent.get()->signal();
		return NULL;
	}
	getLogger().debug("XPS task (%x) created", s_taskId);
	return static_cast<void *>(&s_locationCb);
}

/* 0x8100bde8 */
void *XPS_cancel(void *handle, XPS_CancelCallback callback, void *arg)
{
	(void)handle;
	getLogger().debug("XPS cancel");
	{
		SPI::MutexLock lock(s_mutex.get());
		if (isTaskStopped()) {
			getLogger().info("Skyhook task not running.");
			return NULL;
		}
		if (isCancelling()) {
			getLogger().info("cancel already in progress for task %x", s_taskId);
			return NULL;
		}
		s_cancelCb.fn = callback;
		s_cancelCb.arg = arg;
		s_cancelling = true;
		getLogger().debug("cancelling XPS task (%x)...", s_taskId);
	}
	int rc = WPS_reset_periodic_location(&s_auth, LOOKUP_NONE,
		0, 0, periodicCancelCallback, NULL);
	getLogger().debug("WPS_reset_periodic_location() returned %d", rc);
	return (rc == WPS_OK) ? reinterpret_cast<void *>(callback) : NULL;
}

/* 0x8100bfb4 */
void XPS_get_offline_token(const unsigned char *key, size_t keyLen,
	XPS_OfflineTokenCallback callback, void *arg)
{
	getLogger().debug("XPS retrieving offline token");
	if (callback == NULL) {
		getLogger().error("invalid callback (NULL)");
		return;
	}
	std::pair<unsigned char *, size_t> token = getOfflineTokenPair(key, keyLen);
	callback(arg, token.first, token.second);
	WPS_free_offline_token(token.first);
}

/* 0x8100c0a2 */
void XPS_get_offline_location(const unsigned char *key, size_t keyLen,
	const unsigned char *token, size_t tokenLen,
	XPS_LocationCallback callback, void *arg)
{
	getLogger().debug("XPS offline location");
	if (callback == NULL) {
		getLogger().error("invalid callback (NULL)");
		return;
	}
	LocationCallbackBinding cb = { callback, arg };
	BusyFlagGuard guard(s_offlineBusy);
	if (!guard.acquired()) {
		getLogger().error("offline location is busy");
		cb.invoke(WPS_ERROR, NULL, NULL);
		return;
	}
	if (!checkLoaded()) {
		cb.invoke(WPS_ERROR, NULL, NULL);
		return;
	}
	int rc = WPS_abort_offline_location();
	if (rc != WPS_OK) {
		getLogger().error("failed to abort offline location: %d", rc);
		cb.invoke(WPS_ERROR, NULL, NULL);
		return;
	}
	s_offlineCb = cb;
	WPS_get_offline_location(&s_auth, key, keyLen, token, tokenLen, offlineCallback, NULL);
}

/* 0x8100c1d0 */
int XPS_cancel_offline_location()
{
	getLogger().debug("XPS cancel offline location");
	BusyFlagGuard guard(s_offlineBusy);
	if (!guard.acquired()) {
		getLogger().error("offline location is busy");
		return 0;
	}
	if (!checkLoaded())
		return 0;
	int rc = WPS_abort_offline_location();
	if (rc != WPS_OK) {
		getLogger().error("failed to abort offline location: %d", rc);
		return 0;
	}
	getLogger().debug("done cancelling offline location");
	return 1;
}

/* 0x8100c740 */
int XPS_load()
{
	getLogger().debug("XPS load");
	BusyFlagGuard offlineGuard(s_offlineBusy);
	if (!offlineGuard.acquired()) {
		getLogger().error("offline location is busy");
		return 0;
	}
	BusyFlagGuard cellGuard(s_cellBusy);
	if (!cellGuard.acquired()) {
		getLogger().error("cell location is busy");
		return 0;
	}
	BusyFlagGuard tuneGuard(s_tuneBusy);
	if (!tuneGuard.acquired()) {
		getLogger().error("tune location is busy");
		return 0;
	}
	BusyFlagGuard loadGuard(s_loadUnloadBusy);
	if (!loadGuard.acquired()) {
		getLogger().error("load or unload currently in progress");
		return 0;
	}
	if (s_loaded.exchange(true)) {
		getLogger().debug("already loaded");
		return 1;
	}

	std::auto_ptr<SPI::Directory> dir(SPI::Directory::newInstance());
	std::string tileDir(kTileDir);
	tileDir.resize(tileDir.size() - 1);
	if (!dir->exists(tileDir)) {
		getLogger().debug("creating tile directory: \"%s\"", tileDir.c_str());
		if (dir->create(tileDir) != 0)
			getLogger().error("can't create \"%s\". Tiling disabled!", tileDir.c_str());
	}

	int rc = WPS_load();
	if (rc != WPS_OK) {
		getLogger().error("WPS_load() failed: %d", rc);
		s_loaded.exchange(false);
		return 0;
	}

	if (Config::instance->cellTileSizeRatio > 0.0) {
		tileDir += "/cell";
		if (!dir->exists(tileDir)) {
			getLogger().debug("creating cell tile directory: \"%s\"", tileDir.c_str());
			if (dir->create(tileDir) != 0)
				getLogger().error("can't create \"%s\". Cell tiling disabled!", tileDir.c_str());
		}
	}

	s_regRetryTick = kInvalidTimestamp;
	if (!initAuth()) {
		getLogger().debug("registering...");
		WPS_register_user(&s_auth, NULL, registrationCallback, NULL);
	}

	getLogger().debug("setting tiling up...");
	int tileRc = WPS_tiling(&s_auth, kTileDir, kMaxTileSession, kMaxTileTotal, tilingCallback, NULL);
	if (tileRc != WPS_OK)
		getLogger().warn("WPS_set_tiling() failed: %d", tileRc);

	return 1;
}

/* 0x8100cabc */
int XPS_unload()
{
	getLogger().debug("XPS unload");
	BusyFlagGuard offlineGuard(s_offlineBusy);
	if (!offlineGuard.acquired()) {
		getLogger().error("offline location is busy");
		return 0;
	}
	BusyFlagGuard cellGuard(s_cellBusy);
	if (!cellGuard.acquired()) {
		getLogger().error("cell location is busy");
		return 0;
	}
	BusyFlagGuard tuneGuard(s_tuneBusy);
	if (!tuneGuard.acquired()) {
		getLogger().error("tune location is busy");
		return 0;
	}
	BusyFlagGuard loadGuard(s_loadUnloadBusy);
	if (!loadGuard.acquired()) {
		getLogger().error("load or unload currently in progress");
		return 0;
	}
	if (!s_loaded.exchange(false)) {
		getLogger().debug("already unloaded");
		return 1;
	}

	XPS_cancel(NULL, NULL, NULL);
	getLogger().debug("waiting for task to complete...");
	int waitRc = s_taskDoneEvent.get()->wait(120000);
	getLogger().debug("done waiting");
	if (waitRc != 0)
		getLogger().warn("problem or timeout when waiting: %d", waitRc);

	int abortOffRc = WPS_abort_offline_location();
	if (abortOffRc != WPS_OK) {
		getLogger().error("failed to abort offline location: %d", abortOffRc);
		s_loaded.exchange(true);
		return 0;
	}

	getLogger().debug("cancelling tiling");
	WPS_tiling(NULL, NULL, 0, kMaxTileTotal, NULL, NULL);

	int abortRegRc = WPS_abort_register_user();
	if (abortRegRc != WPS_OK) {
		getLogger().error("failed to abort registration: %d", abortRegRc);
		s_loaded.exchange(true);
		return 0;
	}

	WPS_unload();
	return 1;
}

} /* extern "C" */

} /* namespace WPS */
