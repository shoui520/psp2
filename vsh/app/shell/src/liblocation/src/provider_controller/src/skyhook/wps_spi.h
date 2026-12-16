#ifndef SKYHOOK_WPS_SPI_H
#define SKYHOOK_WPS_SPI_H

#include "snc_placement.h"
#include <cstdarg>
#include <cstddef>
#include <cfloat>
#include <deque>
#include <memory>
#include <stdint.h>
#include <list>
#include <string>
#include <vector>
#include <rtc.h>
#include <scetypes.h>

namespace WPS {

namespace SPI {

enum LogLevel {
	LOG_OFF = -1,
	LOG_FATAL = 0,
	LOG_ALERT = 1,
	LOG_CRITICAL = 2,
	LOG_ERROR = 3,
	LOG_WARN = 4,
	LOG_NOTICE = 5,
	LOG_INFO = 6,
	LOG_DEBUG = 7,
	LOG_ON = 8
};

class LoggerImpl {
public:
	virtual ~LoggerImpl() {}
	virtual bool isEnabled(const char *tag, LogLevel level) = 0;
	virtual void log(const char *tag, LogLevel level, const char *fmt, va_list args) = 0;
};

int abs(int value);
double fabs(double value);
double pow(double base, double exp);
double sqrt(double value);
double sin(double value);
double cos(double value);
double atan2(double y, double x);
double atan(double value);
bool isnan(double value);
bool isinf(double value);

LoggerImpl &getLogger();

int vsnprintf(char *buf, size_t size, const char *fmt, va_list args);
inline int snprintf(char *buf, size_t size, const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	int ret = vsnprintf(buf, size, fmt, args);
	va_end(args);
	return ret;
}

unsigned long strtoul(const std::string &str);
double strtod(const std::string &str);
std::string ltoa(long value, int base);

bool convertDateTimeToMs(const SceDateTime *dt, uint64_t *outMs);
unsigned long getTickCountMs();
void getCurrentUtcTimeMs(uint64_t *outMs);

unsigned long currentThreadId();

/* 0x81039894 */
inline std::string makeKernelObjectName(const void *obj, const char *suffix)
{
	return std::string("SceLocationXps") + suffix + "_" + ltoa((long)obj, 16);
}

/* vtable 0x81080330 */
class Event {
public:
	virtual void signal() = 0;
	virtual void clear() = 0;
	virtual int wait(unsigned long timeoutMs) = 0;
	virtual ~Event() {}

	static Event *newInstance();
};

/* vtable 0x810811bc */
class Mutex {
public:
	virtual void lock() = 0;
	virtual void unlock() = 0;
	virtual ~Mutex() {}

	static Mutex *newInstance();
};

class MutexLock {
public:
	/* 0x8102fc00 */
	explicit MutexLock(Mutex *mutex) : _mutex(mutex) { _mutex->lock(); }
	/* 0x8102fc3c */
	~MutexLock() { _mutex->unlock(); }

private:
	Mutex *_mutex;
};

/* vtable 0x81080f40 */
class FileView {
public:
	virtual ~FileView() {}
	virtual unsigned char *read(size_t offset, size_t len) = 0;
	virtual void release(const unsigned char *buf) = 0;
	virtual size_t size() const = 0;
};

/* vtable 0x81080f5c */
class File {
public:
	virtual ~File() {}
	virtual bool isFile(const std::string &path) = 0;
	virtual int open(const std::string &path, int mode) = 0;
	virtual void close() = 0;
	virtual size_t read(void *buf, size_t len) = 0;
	virtual size_t write(const void *buf, size_t len) = 0;
	virtual FileView *map(size_t offset, size_t len) = 0;
	virtual int remove(const std::string &path) = 0;
	virtual int size(const std::string &path) = 0;
	virtual bool exists(const std::string &path) = 0;

	static File *newInstance();
};

struct AccelerationSample {
	float x;
	float y;
	float z;
	double magnitude;
	unsigned long timestamp;

	/* 0x81039528 */
	AccelerationSample(float ax, float ay, float az, const unsigned long &ts)
		: x(ax)
		, y(ay)
		, z(az)
		, magnitude(sqrt((double)(ay * ay + ax * ax + az * az)))
		, timestamp(ts)
	{
	}
};

/* vtable 0x810801ec */
class AccelerometerAdapter {
public:
	virtual ~AccelerometerAdapter() {}
	virtual std::string description() = 0;
	virtual int open() = 0;
	virtual void close() = 0;
	virtual int getSamples(std::vector<AccelerationSample> &outSamples) = 0;

	static AccelerometerAdapter *newInstance();
};

/* vtable 0x81081470 */
class Preferences {
public:
	virtual ~Preferences() {}
	virtual int open(const std::string &name) = 0;
	virtual void close() = 0;
	virtual int set(const std::string &key, const std::string &value) = 0;
	virtual int get(const std::string &key, std::string &outValue) = 0;

	static Preferences *newInstance();
};

/* vtable 0x81080f90 */
class Directory {
public:
	virtual ~Directory() {}
	virtual bool exists(const std::string &path) = 0;
	virtual int create(const std::string &path) = 0;
	virtual int open(const std::string &path) = 0;
	virtual void close() = 0;
	virtual int list(std::list<std::string> &entries) = 0;

	static Directory *newInstance();
	static std::string getDefaultDirectory();
};

/* vtable 0x810813b8 */
class PowerStatus {
public:
	enum State {
		POWER_EXTERNAL = 0,
		POWER_BATTERY = 1,
		POWER_UNKNOWN = 2
	};

	virtual ~PowerStatus() {}
	virtual State getPowerStatus() = 0;

	static PowerStatus *newInstance();
};

class PeriodicTimerListener {
public:
	virtual bool onStarting() = 0;
	virtual void onStopping() = 0;
	virtual bool onTimerTick() = 0;
	virtual ~PeriodicTimerListener() {}
};

/* vtable 0x810811f0 */
class PeriodicTimer {
public:
	virtual void start(unsigned long periodMs) = 0;
	virtual void stop() = 0;
	virtual bool isRunning() = 0;
	virtual void setPeriod(unsigned long periodMs) = 0;
	virtual unsigned long getPeriod() = 0;
	virtual ~PeriodicTimer() {}

	static PeriodicTimer *newInstance(PeriodicTimerListener *listener);
};

/* vtable 0x81083378 */
class Compression {
public:
	enum Type {
		TYPE_GZIP = 0
	};

	enum Level {
		LEVEL_DEFAULT = 0,
		LEVEL_FAST = 1,
		LEVEL_BEST = 2,
		LEVEL_NONE = 3
	};

	virtual ~Compression() {}
	virtual int compress(const unsigned char *src, size_t srcLen,
		unsigned char *dst, size_t *dstLen, Level level) = 0;
	virtual int decompress(const unsigned char *src, size_t srcLen,
		unsigned char *dst, size_t *dstLen) = 0;

	static Compression *newInstance(Type type);
};

class DOMNodeList;

/* vtable 0x81083510 */
class DOMNode {
public:
	virtual std::string getName() const = 0;
	virtual std::string getValue() const = 0;
	virtual std::string getNamespace() const = 0;
	virtual std::string getPrefix() const = 0;
	virtual std::string getLocalName() const = 0;
	virtual DOMNodeList *getChildren() const = 0;
	virtual std::string getAttribute(const std::string &ns, const std::string &name) const = 0;
	virtual DOMNodeList *getAttributes() const = 0;
	virtual ~DOMNode() {}
};

/* vtable 0x81083540 */
class DOMNodeList {
public:
	virtual DOMNode *item(unsigned int index) = 0;
	virtual unsigned int size() = 0;
	virtual ~DOMNodeList() {}
};

/* vtable 0x81083558 */
class DOMDocument {
public:
	virtual DOMNode *getRoot() = 0;
	virtual ~DOMDocument() {}
};

/* vtable 0x8108356c */
class DOMParser {
public:
	virtual ~DOMParser() {}
	virtual DOMDocument *parse(const char *xml, size_t len) = 0;

	static DOMParser *newInstance();
};

/* Shared refcounted pointer used by CallbackTarget for its global mutex */
template <typename T>
class SharedPtr {
public:
	struct Control {
		int refCount;
		T *ptr;
	};

	/* 0x81037abc */
	inline __attribute__((always_inline)) explicit SharedPtr(T *p = NULL)
		: _ctrl(NULL)
	{
		_ctrl = new Control;
		if (_ctrl != NULL) {
			_ctrl->refCount = 1;
			_ctrl->ptr = p;
		}
	}

	inline __attribute__((always_inline)) SharedPtr(const SharedPtr &other)
		: _ctrl(other._ctrl)
	{
		if (_ctrl != NULL)
			++_ctrl->refCount;
	}

	/* 0x8103f050 */
	~SharedPtr()
	{
		if (_ctrl != NULL) {
			if (--_ctrl->refCount == 0) {
				delete _ctrl->ptr;
				delete _ctrl;
			}
		}
	}

	inline __attribute__((always_inline)) T *get() const { return _ctrl != NULL ? _ctrl->ptr : NULL; }
	T *operator->() const { return get(); }

private:
	SharedPtr &operator=(const SharedPtr &);
	Control *_ctrl;
};

#include <memory>

} /* namespace SPI */
} /* namespace WPS */

namespace std {
template <>
inline __attribute__((always_inline))
auto_ptr<WPS::SPI::SharedPtr<WPS::SPI::Mutex> >::auto_ptr(
	WPS::SPI::SharedPtr<WPS::SPI::Mutex> *p) _THROW0()
	: _Myptr(p)
{
}

template <>
inline __attribute__((always_inline))
void auto_ptr<WPS::SPI::SharedPtr<WPS::SPI::Mutex> >::reset(
	WPS::SPI::SharedPtr<WPS::SPI::Mutex> *p)
{
	if (_Myptr != p)
		delete _Myptr;
	_Myptr = p;
}
} /* namespace std */

namespace WPS {
namespace SPI {

/* vtable 0x81081abc */
class CallbackTarget {
public:
	/* 0x8103666c */
	__attribute__((noinline))
	CallbackTarget()
		: _handle(0)
		, _refCount(1)
		, _mutex(*initGlobalMutex())
	{
	}
	/* 0x8104caa8 */
	__attribute__((noinline))
	explicit CallbackTarget(const char *)
		: _handle(0)
		, _refCount(1)
		, _mutex(*initGlobalMutexInline())
	{
	}
	/* 0x81011e44, 0x81011e8c, 0x81011ea0 */
	virtual ~CallbackTarget();

	/* 0x81011ea8 */
	void addRef();
	/* 0x81011ed6 */
	uint32_t registerCallback();
	/* 0x81011f5c */
	void unregisterCallback(bool keepHandle);
	/* 0x81011f98 */
	static void init();
	/* 0x81011fd0 */
	static void term();
	/* 0x8101200e */
	void release();
	/* 0x810120c8 */
	static CallbackTarget *lookup(uint32_t handle);

private:
	static SharedPtr<Mutex> *getGlobalMutex();
	static SharedPtr<Mutex> *createGlobalMutex();
	static inline __attribute__((always_inline)) SharedPtr<Mutex> *initGlobalMutex()
	{
		SharedPtr<Mutex> *m = s_callbackMutex.get();
		if (m == NULL) {
			m = createGlobalMutex();
			s_callbackMutex.reset(m);
		}
		return m;
	}
	static inline __attribute__((always_inline)) SharedPtr<Mutex> *initGlobalMutexInline()
	{
		SharedPtr<Mutex> *m = s_callbackMutex.get();
		if (m == NULL) {
			m = new SharedPtr<Mutex>(Mutex::newInstance());
			s_callbackMutex.reset(m);
		}
		return m;
	}

	static std::auto_ptr<SharedPtr<Mutex> > s_callbackMutex;

	uint32_t _handle;
	int _refCount;
	SharedPtr<Mutex> _mutex;
};

struct GPSFix {
	uint8_t quality;
	double latitude;
	double longitude;
	double height;
	double altitude;
	double speed;
	double bearing;
	float hdop;
	float vdop;
	unsigned long tickMs;
	uint64_t timestampMs;
	uint32_t timestampSec;
	uint8_t numSatellites;
	uint8_t satelliteIds[12];

	/* 0x81039ac0 */
	GPSFix()
		: quality(0)
		, latitude(0.0)
		, longitude(0.0)
		, height(DBL_MAX)
		, altitude(DBL_MAX)
		, speed(DBL_MAX)
		, bearing(DBL_MAX)
		, hdop(0.0f)
		, vdop(0.0f)
		, tickMs(getTickCountMs())
		, timestampMs(0)
		, numSatellites(0)
	{
		for (int i = 0; i < 12; ++i)
			satelliteIds[i] = 0;
	}

	/* 0x8100ee8c */
	int compare(const GPSFix &other) const;

	/* 0x8100f14c */
	std::string toString() const;

	/* 0x8103339c */
	GPSFix(const GPSFix &other)
		: quality(other.quality)
		, latitude(other.latitude)
		, longitude(other.longitude)
		, height(other.height)
		, altitude(other.altitude)
		, speed(other.speed)
		, bearing(other.bearing)
		, hdop(other.hdop)
		, vdop(other.vdop)
		, tickMs(other.tickMs)
		, timestampMs(other.timestampMs)
		, timestampSec(other.timestampSec)
		, numSatellites(other.numSatellites)
	{
		for (int i = 0; i < 12; ++i)
			satelliteIds[i] = other.satelliteIds[i];
	}

	/* 0x81048844 */
	__attribute__((noinline)) GPSFix &operator=(const GPSFix &other)
	{
		quality = other.quality;
		latitude = other.latitude;
		longitude = other.longitude;
		height = other.height;
		altitude = other.altitude;
		speed = other.speed;
		bearing = other.bearing;
		hdop = other.hdop;
		vdop = other.vdop;
		tickMs = other.tickMs;
		timestampMs = other.timestampMs;
		timestampSec = other.timestampSec;
		numSatellites = other.numSatellites;
		for (int i = 0; i < 12; ++i)
			satelliteIds[i] = other.satelliteIds[i];
		return *this;
	}
};

struct GPSSatellite {
	uint8_t prn;
	double timestamp;
	uint16_t azimuth;
	int16_t elevation;
	uint8_t snr;

	std::string toString() const
	{
		char buf[32];
		snprintf(buf, sizeof(buf), "%hhu:%hhd,%d,%u",
			prn, snr, (int)elevation, (unsigned int)azimuth);
		return std::string(buf);
	}
};

} /* namespace SPI */
} /* namespace WPS */

namespace std {
template <>
inline __attribute__((noinline)) void
_Destroy_range<allocator<WPS::SPI::GPSSatellite> >(
	WPS::SPI::GPSSatellite *, WPS::SPI::GPSSatellite *,
	allocator<WPS::SPI::GPSSatellite> &)
{
}

template <>
inline __attribute__((noinline)) void
vector<WPS::SPI::GPSSatellite>::_Tidy()
{
	if (this->_Myfirst != 0) {
		this->_Getal().deallocate(this->_Myfirst, this->_Myend - this->_Myfirst);
		this->_Myfirst = 0;
		this->_Mylast = 0;
		this->_Myend = 0;
	}
}

template <>
inline __attribute__((noinline)) void
vector<WPS::SPI::GPSSatellite>::clear() _NOEXCEPT
{
	this->_Mylast = this->_Myfirst;
}
} /* namespace std */

namespace WPS {
namespace SPI {

struct GPSData {
	std::auto_ptr<GPSFix> fix;
	std::vector<GPSSatellite> satellites;

	/* 0x81039ab4 */
	GPSData()
		: fix(NULL)
		, satellites()
	{
	}

	/* 0x81039a88 */
	explicit GPSData(const GPSFix &f)
		: fix(new GPSFix(f))
		, satellites()
	{
	}

	/* 0x810334bc */
	GPSData(const GPSData &other)
		: fix((other.fix.get() != NULL) ? new GPSFix(*other.fix) : NULL)
		, satellites(other.satellites)
	{
	}

	/* 0x810304f0 */
	__attribute__((noinline)) ~GPSData()
	{
	}

	/* 0x810316b4 */
	__attribute__((noinline)) void clear()
	{
		fix.reset(NULL);
		satellites.clear();
	}

	/* 0x81037050 */
	GPSData &operator=(const GPSData &rhs)
	{
		if (&rhs != this) {
			fix.reset((rhs.fix.get() != NULL) ? new GPSFix(*rhs.fix) : NULL);
			satellites = rhs.satellites;
		}
		return *this;
	}
};

/* vtable 0x81080380 */
class GPSAdapter {
public:
	/* 0x81039b24, 0x81039b34 */
	virtual ~GPSAdapter() {}
	virtual std::string description() = 0;
	virtual int open() = 0;
	virtual void close() = 0;
	virtual int getData(GPSData &outData) = 0;

	/* 0x8100f78c */
	static GPSAdapter *newInstance();
};

/* 0x81031ac4 */
inline std::string timestampToString(const unsigned long &ts)
{
	char buf[16];
	snprintf(buf, sizeof(buf), "%lu", ts);
	return std::string(buf);
}

struct CellId {
	enum Type {
		TYPE_UNKNOWN = 0,
		TYPE_GSM = 1,
		TYPE_UMTS = 2,
		TYPE_LTE = 3
	};

	Type type;
	uint16_t mcc;
	uint16_t mnc;
	int32_t cellId;
	int32_t lac;
	int32_t psc;

	inline __attribute__((always_inline)) CellId() : type(TYPE_UNKNOWN), mcc(0), mnc(0), cellId(-1), lac(-1), psc(-1) {}

	/* 0x81052a94 */
	__attribute__((noinline)) CellId &operator=(const CellId &other)
	{
		if (this != &other) {
			type = other.type;
			mcc = other.mcc;
			mnc = other.mnc;
			cellId = other.cellId;
			lac = other.lac;
			psc = other.psc;
		}
		return *this;
	}

	/* 0x81047e54 */
	uint64_t toUint64() const
	{
		if (type == TYPE_GSM || type == TYPE_UMTS) {
			return (static_cast<uint64_t>(mcc) << 42) |
			       (static_cast<uint64_t>(mnc) << 32) |
			       (static_cast<uint64_t>(static_cast<int64_t>(lac)) << 16) |
			       static_cast<uint16_t>(cellId);
		}
		if (type == TYPE_LTE) {
			return (static_cast<uint64_t>(mcc) << 38) |
			       (static_cast<uint64_t>(mnc) << 28) |
			       static_cast<uint64_t>(static_cast<int64_t>(cellId));
		}
		return 0;
	}

	/* 0x8103ad10 */
	static bool isValidGsmUmts(uint16_t mccVal, uint16_t mncVal, int lacVal)
	{
		return mncVal <= 999 &&
			mccVal >= 200 &&
			(mccVal < 800 || mccVal >= 900) &&
			mccVal <= 999 &&
			(lacVal >> 16) == 0 &&
			lacVal != 0 &&
			lacVal != 65534;
	}

	/* 0x8103ad4c */
	static CellId makeGsm(uint16_t mccVal, uint16_t mncVal, int cellVal, int lacVal)
	{
		CellId id;
		if (isValidGsmUmts(mccVal, mncVal, lacVal) && (cellVal >> 16) == 0) {
			id.type = TYPE_GSM;
			id.mcc = mccVal;
			id.mnc = mncVal;
			id.cellId = cellVal;
			id.lac = lacVal;
			id.psc = -1;
		} else {
			id.type = TYPE_UNKNOWN;
			id.mcc = 0;
			id.mnc = 0;
			id.cellId = -1;
			id.lac = -1;
			id.psc = -1;
		}
		return id;
	}

	/* 0x8103ad9c */
	static CellId makeUmts(uint16_t mccVal, uint16_t mncVal, int cellVal, int lacVal)
	{
		CellId id;
		if (isValidGsmUmts(mccVal, mncVal, lacVal) && (cellVal >> 28) == 0) {
			id.type = TYPE_UMTS;
			id.mcc = mccVal;
			id.mnc = mncVal;
			id.cellId = cellVal;
			id.lac = lacVal;
			id.psc = -1;
		} else {
			id.type = TYPE_UNKNOWN;
			id.mcc = 0;
			id.mnc = 0;
			id.cellId = -1;
			id.lac = -1;
			id.psc = -1;
		}
		return id;
	}

	/* 0x81031904 */
	static std::string typeToString(Type t)
	{
		switch (t) {
		case TYPE_UNKNOWN: return "UNKNOWN";
		case TYPE_GSM: return "GSM";
		case TYPE_UMTS: return "UMTS";
		case TYPE_LTE: return "LTE";
		default: return "";
		}
	}

	/* 0x81031cc0 */
	int compare(const CellId &other) const
	{
		if (type != other.type)
			return (int)type - (int)other.type;
		if (mcc != other.mcc)
			return (int)mcc - (int)other.mcc;
		if (mnc != other.mnc)
			return (int)mnc - (int)other.mnc;
		if (cellId != other.cellId)
			return cellId - other.cellId;
		if (type == TYPE_LTE)
			return 0;
		return lac - other.lac;
	}

	/* 0x81031964 */
	std::string toString() const
	{
		char buf[32];
		snprintf(buf, sizeof(buf), "%s-%03u-%03u-%d-%d-%d",
			typeToString(type).c_str(),
			(unsigned int)mcc,
			(unsigned int)mnc,
			cellId,
			lac,
			psc);
		return std::string(buf);
	}
};

struct CellTower {
	CellId id;
	int32_t timing;
	int16_t rssi;
	unsigned long timestamp;

	/* 0x8103adec */
	CellTower(const CellId &cellId, int timingVal, int16_t rssiVal, const unsigned long &ts)
		: id(cellId)
		, timing(timingVal)
		, rssi(rssiVal)
		, timestamp(ts)
	{
	}

	/* 0x81031c98 */
	__attribute__((noinline)) CellTower(const CellTower &other)
		: id(other.id)
		, timing(other.timing)
		, rssi(other.rssi)
		, timestamp(other.timestamp)
	{
	}

	/* 0x81031d44 */
	__attribute__((noinline)) CellTower &operator=(const CellTower &other)
	{
		if (this != &other) {
			id = other.id;
			timing = other.timing;
			rssi = other.rssi;
			timestamp = other.timestamp;
		}
		return *this;
	}

	/* 0x81031d04 */
	int compare(const CellTower &other) const
	{
		int cmp = id.compare(other.id);
		if (cmp != 0)
			return cmp;
		if (timestamp != other.timestamp)
			return ((int)(timestamp - other.timestamp) > 0) ? -1 : 1;
		if (rssi != other.rssi)
			return (int)rssi - (int)other.rssi;
		return timing - other.timing;
	}

	/* 0x81031b04 */
	std::string toString() const
	{
		return id.toString() + "," + ltoa(rssi, 10) + "," + timestampToString(timestamp);
	}
};

/* vtable 0x81080b18 */
class GSMAdapter {
public:
	/* 0x8103ae14, 0x8103ae24 */
	virtual ~GSMAdapter() {}
	virtual std::string description() = 0;
	virtual int open() = 0;
	virtual void close() = 0;
	virtual int getScannedCellTowers(std::vector<CellTower> &outCells) = 0;
	virtual int getDeviceUniqueId(std::string &outId) = 0;

	/* 0x8100f7a8 */
	static GSMAdapter *newInstance();
};

/* 0x81085008 */
extern int g_skyhookTaskPriority;

/* 0x81017eb8 */
SceUID skyhook_task_create(const char *name, void *(*entry)(void *), void *arg);
/* 0x81017ffa */
void skyhook_task_delete(SceUID thid);
/* 0x81018070 */
void skyhook_task_wait(SceUID thid);
/* 0x810180fc */
bool skyhook_network_allows_tiling(unsigned int tileCount, unsigned int maxTiles);

template <typename T>
class BlockingQueue {
public:
	/* 0x8103d484 */
	/* 0x8103d484 */
	__attribute__((noinline)) explicit BlockingQueue(size_t maxSize)
		: _queue()
		, _mutex(Mutex::newInstance())
		, _notFull(Event::newInstance())
		, _notEmpty(Event::newInstance())
		, _maxSize(maxSize)
	{
	}

	/* 0x8103d594 */
	~BlockingQueue() {}

	/* 0x8103d9fc */
	void push(const T &item)
	{
		MutexLock lock(_mutex.get());
		while (_queue.size() >= _maxSize) {
			_mutex->unlock();
			_notFull->wait(0xFFFFFFFFUL);
			_mutex->lock();
		}
		_queue.push_back(item);
		if (_queue.size() == 1)
			_notEmpty->signal();
		if (_queue.size() >= _maxSize)
			_notFull->clear();
	}

	/* 0x8103da84 */
	T pop()
	{
		MutexLock lock(_mutex.get());
		while (_queue.empty()) {
			_mutex->unlock();
			_notEmpty->wait(0xFFFFFFFFUL);
			_mutex->lock();
		}
		T item = _queue.front();
		_queue.pop_front();
		if (_queue.size() == _maxSize - 1)
			_notFull->signal();
		if (_queue.empty())
			_notEmpty->clear();
		return item;
	}

private:
	std::deque<T> _queue;
	std::auto_ptr<Mutex> _mutex;
	std::auto_ptr<Event> _notFull;
	std::auto_ptr<Event> _notEmpty;
	size_t _maxSize;
};

template <typename T>
class RunQueue : public BlockingQueue<T> {
public:
	/* 0x8103d4ac */
	RunQueue(size_t maxQueueSize, size_t numThreads, const T &sentinel)
		: BlockingQueue<T>(maxQueueSize)
		, _numThreads(numThreads)
		, _threads()
		, _sentinel(sentinel)
	{
	}

	/* 0x8103db64 */
	~RunQueue()
	{
		stop();
	}

	/* 0x8103db90 */
	void start()
	{
		if (!_threads.empty())
			return;
		_threads.reserve(_numThreads);
		for (size_t i = 0; i < _numThreads; ++i) {
			std::string name = std::string("XpsRunQueue_") +
				ltoa((long)this, 16) + "_" + ltoa((long)i, 10);
			SceUID thid = skyhook_task_create(name.c_str(), &RunQueue::workerEntry, this);
			if (thid != -1)
				_threads.push_back(thid);
		}
	}

	/* 0x8103db10 */
	void stop()
	{
		if (_threads.empty())
			return;
		for (size_t i = 0; i < _threads.size(); ++i)
			this->push(_sentinel);
		for (std::vector<SceUID>::iterator it = _threads.begin(); it != _threads.end(); ++it) {
			skyhook_task_wait(*it);
			skyhook_task_delete(*it);
		}
		_threads.clear();
	}

	bool isRunning() const { return !_threads.empty(); }

private:
	/* 0x8103dca8 */
	static void *workerEntry(void *arg)
	{
		RunQueue *self = static_cast<RunQueue *>(arg);
		for (;;) {
			T task = self->pop();
			if (task == self->_sentinel)
				break;
			task();
		}
		return NULL;
	}

	size_t _numThreads;
	std::vector<SceUID> _threads;
	T _sentinel;
};

} /* namespace SPI */

class Logger {
public:
	Logger(const char *name) : _name(name), _impl(&SPI::getLogger()) {}
	/* 0x810304c8 */
	~Logger() {}

	void error(const char *fmt, ...) const;
	void warn(const char *fmt, ...) const;
	void info(const char *fmt, ...) const;
	void debug(const char *fmt, ...) const;

	/* 0x81031868 */
	bool isErrorEnabled() const { return _impl->isEnabled(_name, SPI::LOG_ERROR); }
	/* 0x81039b4c */
	bool isWarnEnabled() const { return _impl->isEnabled(_name, SPI::LOG_WARN); }
	/* 0x81031760 */
	bool isInfoEnabled() const { return _impl->isEnabled(_name, SPI::LOG_INFO); }
	/* 0x81030914 */
	bool isDebugEnabled() const { return _impl->isEnabled(_name, SPI::LOG_DEBUG); }

	static const char *levelToString(SPI::LogLevel level);
	static std::string formatMessage(const char *fmt, va_list args);

private:
	const char *_name;
	SPI::LoggerImpl *_impl;
};

class MAC {
public:
	MAC();
	explicit MAC(const unsigned char *bytes);
	MAC(const MAC &other);
	MAC &operator=(const MAC &other);

	void copyTo(unsigned char *dst) const;
	bool operator==(const MAC &other) const;
	int compare(const MAC &other) const;
	bool operator<(const MAC &other) const;
	std::string toString() const;
	uint64_t toUint64() const;
	/* 0x8100f6c0 */
	const unsigned char *raw() const;

private:
	unsigned char _bytes[6];
};

struct AP {
	MAC mac;
	int16_t rssi;
	unsigned long timestamp;

	/* 0x81035934 */
	AP(const MAC &m, int16_t r, const unsigned long &ts)
		: mac(m)
		, rssi((r < 0 && r > -255) ? r : ((r > 0 && r < 100) ? (int16_t)((r * 69) / 100 - 90) : (int16_t)-255))
		, timestamp(ts)
	{
	}

	/* 0x81034a08 */
	int compare(const AP &other) const
	{
		int cmp = mac.compare(other.mac);
		if (cmp != 0)
			return cmp;
		if (timestamp != other.timestamp)
			return ((int)(timestamp - other.timestamp) > 0) ? -1 : 1;
		return (int)rssi - (int)other.rssi;
	}

	/* 0x8103485c */
	std::string toString() const
	{
		return mac.toString() + "," + SPI::ltoa(rssi, 10) + "," + SPI::timestampToString(timestamp);
	}
};

struct APLess {
	inline __attribute__((always_inline)) bool operator()(const AP &a, const AP &b) const { return a.compare(b) < 0; }
};

struct APMacLess {
	/* 0x81036898 */
	__attribute__((noinline)) bool operator()(const AP &a, const AP &b) const
	{
		return a.mac.compare(b.mac) < 0;
	}
};

struct CellLess {
	bool operator()(const SPI::CellTower &a, const SPI::CellTower &b) const
	{
		return a.compare(b) < 0;
	}
};

struct CellIdLess {
	/* 0x81036d20 */
	__attribute__((noinline)) bool operator()(const SPI::CellTower &a, const SPI::CellTower &b) const
	{
		return a.id.compare(b.id) < 0;
	}
};

/* 0x81031bd4, 0x8103492c */
template <typename InputIt>
inline std::string joinToString(InputIt first, InputIt last)
{
	std::string out;
	for (; first != last; ++first) {
		if (!out.empty())
			out.append("; ");
		out.append(first->toString());
	}
	return out;
}

/* 0x81031c68, 0x810349c0 */
template <typename Container>
inline std::string joinToString(const Container &c)
{
	return joinToString(c.begin(), c.end());
}

namespace SPI {

/* vtable 0x81081628 */
class WifiAdapter {
public:
	typedef void (*ScanCallback)(int status, const std::vector<AP> &aps, void *arg);

	/* 0x8103d9d4, 0x8103d9e4 */
	virtual ~WifiAdapter() {}
	virtual void setListener(ScanCallback cb, void *arg) = 0;
	virtual std::string description() = 0;
	virtual int open() = 0;
	virtual void close() = 0;
	virtual void startScan() = 0;
	virtual int getConnectedAP(MAC &outMac) = 0;
	virtual int getMacAddress(MAC &outMac) = 0;
	virtual int setPowerSavingMode(bool enable) = 0;

	/* 0x8100fa14 */
	static WifiAdapter *newInstance();
};

/* vtable 0x81083628 */
class XmlHttpRequest {
public:
	enum Method {
		METHOD_GET = 0,
		METHOD_POST = 1,
		METHOD_HEAD = 2
	};

	enum ReadyState {
		STATE_UNSENT = 0,
		STATE_OPENED = 1,
		STATE_HEADERS_RECEIVED = 2,
		STATE_LOADING = 3,
		STATE_DONE = 4
	};

	typedef void (*Listener)(ReadyState state, void *arg);

	/* 0x8105765c, 0x81057678, 0x810304c8 */
	virtual __attribute__((noinline)) ~XmlHttpRequest() {}
	virtual void setListener(Listener cb, void *arg) = 0;
	virtual void open(Method method, const std::string &url) = 0;
	virtual void open(Method method, const std::string &url,
		const std::string &proxyHost, uint32_t proxyPort,
		const std::string &proxyUser, const std::string &proxyPassword) = 0;
	virtual void setRequestHeader(const std::string &name, const std::string &value) = 0;
	virtual void send(const std::string &data) = 0;
	virtual void abort() = 0;
	virtual std::string getResponseHeader(const std::string &name) const = 0;
	virtual void getResponseData(const char **outData, size_t *outLen) const = 0;
	virtual int getStatusCode() const = 0;
	virtual std::string getStatusText() const = 0;
	virtual int getErrorCode() const = 0;

	/* 0x81024118 */
	static XmlHttpRequest *newInstance();
};

class Module {
public:
	virtual ~Module() {}
	virtual void init() = 0;
	virtual void deinit() = 0;

	/* 0x810305d8 */
	static std::list<Module *> *modules()
	{
		if (s_modules == NULL)
			s_modules = new std::list<Module *>();
		return s_modules;
	}

	/* 0x81030630 */
	static void initAll()
	{
		for (std::list<Module *>::iterator it = modules()->begin();
			it != modules()->end(); ++it) {
			(*it)->init();
		}
	}

	/* 0x81031504 */
	static void deinitAll()
	{
		for (std::list<Module *>::iterator it = modules()->begin();
			it != modules()->end(); ++it) {
			(*it)->deinit();
		}
	}

private:
	static std::list<Module *> *s_modules;
};

} /* namespace SPI */

} /* namespace WPS */

SKYHOOK_ALWAYS_INLINE_ALLOC(WPS::MAC)
SKYHOOK_INLINE_ALLOC(WPS::AP)
SKYHOOK_INLINE_ALLOC(WPS::SPI::CellId)
SKYHOOK_ALWAYS_INLINE_ALLOC(WPS::SPI::CellTower)
SKYHOOK_INLINE_ALLOC(WPS::SPI::GPSSatellite)
SKYHOOK_ALWAYS_INLINE_ALLOC(WPS::SPI::GPSFix)
SKYHOOK_INLINE_ALLOC(WPS::SPI::AccelerationSample)
SKYHOOK_ALWAYS_INLINE_CONSTRUCT(WPS::AP)
SKYHOOK_INLINE_CONSTRUCT(WPS::SPI::CellTower)
SKYHOOK_INLINE_CONSTRUCT(WPS::SPI::GPSFix)

#endif /* SKYHOOK_WPS_SPI_H */
