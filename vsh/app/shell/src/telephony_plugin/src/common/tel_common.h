/*
 * tel_common.h: shared base types, observer/observable, attribute storage,
 * INI/registry accessors, threading, timers, and domain model objects for
 * telephony_plugin (vsh/app/shell/src/telephony_plugin/src/common/).
 */
#ifndef TELEPHONY_COMMON_H
#define TELEPHONY_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/list>
#include <std/map>
#include <common/shared_ptr.h>
#include <datetime/datetime.h>
#include <thread/thread.h>
#include <allocator/heap_allocator.h>
#include <vsh/app/common/include/ini_file_processor/ini_file_processor.h>
#include <kernel/threadmgr.h>
#include "plugins.h"

namespace paf {
class Plugin;
}

#ifdef TEL_RESULT_OUT_OF_LINE
/* SceTelReg copies the reason codes out of line (0x810460FC) */
PAF_VECTOR_NOINLINE_COPY(int)
#endif

namespace telephony {

/* Error codes returned in TelephonyResult */
enum TelErrorCode {
	TEL_OK = 0,
	TEL_ERR_NO_MEMORY = -2146424831,		/* 0x80102801 */
	TEL_ERR_NOT_SUPPORTED = -2146424830,		/* 0x80102802 */
	TEL_ERR_NOT_FOUND = -2146424829,		/* 0x80102803 */
	TEL_ERR_NOT_ALLOWED = -2146424828,		/* 0x80102804 */
	TEL_ERR_NOT_INITIALIZED = -2146424827,		/* 0x80102805 */
	TEL_ERR_IO_FAILED = -2146424826,		/* 0x80102806 */
	TEL_ERR_BUFFER_TOO_SMALL = -2146424825,		/* 0x80102807 */
	TEL_ERR_INVALID_ARG = -2146424824,		/* 0x80102808 */
	TEL_ERR_FAILED = -2146424822,			/* 0x8010280A */
	TEL_ERR_ALREADY_INIT = -2146424820,		/* 0x8010280C */
	TEL_ERR_THREAD_START = -2146424819,		/* 0x8010280D */
	TEL_ERR_DB_FAILED = -2146424814,		/* 0x80102812 */
	TEL_ERR_MODEM_BUSY = -2146424799,		/* 0x80102821 */
	TEL_ERR_NOT_AVAILABLE = -2146424798,		/* 0x80102822 */
	TEL_ERR_BBMC_DRIVER = -2146424797,		/* 0x80102823 */
	TEL_ERR_SCAN_ABORTED = -2146424796,		/* 0x80102824 */
	TEL_ERR_INVALID_PIN = -2146424795,		/* 0x80102825 */
	TEL_ERR_INVALID_PUK = -2146424794,		/* 0x80102826 */
	TEL_ERR_NO_SIM = -2146424793,			/* 0x80102827 */
	TEL_ERR_SIM_INIT_FAILED = -2146424792,		/* 0x80102828 */
	TEL_ERR_MODEM_OFF = -2146424791,		/* 0x80102829 */
	TEL_ERR_MODEM_FATAL = -2146424790,		/* 0x8010282A */
	TEL_ERR_SIM_REMOVED = -2146424789,		/* 0x8010282B */
	/* the PIN is blocked: the PUK unlocks it */
	TEL_ERR_PUK_REQUIRED = -2146424788,		/* 0x8010282C */
	TEL_ERR_PIN_LOCKED = -2146424787,		/* 0x8010282D */
	TEL_ERR_TIMEOUT = -2146424786,			/* 0x8010282E */
	TEL_ERR_BBMC_REJECTED = -2146424785,		/* 0x8010282F */
	TEL_ERR_SMS_SEND = -2146424784,			/* 0x80102830 */
	TEL_ERR_SMS_LIST = -2146424783,			/* 0x80102831 */
	TEL_ERR_SMS_READ = -2146424782,			/* 0x80102832 */
	TEL_ERR_SMS_DELETE = -2146424781,		/* 0x80102833 */
	TEL_ERR_INVALID_CK = -2146424780,		/* 0x80102834 */
	TEL_ERR_APN_VERIFY = -2146424779,		/* 0x80102835 */
	TEL_ERR_SMS_ACK = -2146424778,			/* 0x80102836 */
	TEL_ERR_POWER_ON_FAILED = -2146424777,		/* 0x80102837 */
	TEL_ERR_LOW_BATTERY = -2146424776,		/* 0x80102838 */
	TEL_ERR_HIGH_TEMP = -2146424775,		/* 0x80102839 */
	TEL_ERR_SIM_INVALID = -2146424774,		/* 0x8010283A */
	TEL_ERR_PACKET_RESTRICTED = -2146424773,	/* 0x8010283B */
	TEL_ERR_NOT_IMPLEMENTED = -2146424771,		/* 0x8010283D */
	TEL_ERR_PDP_RELEASE_BUSY = -2146424772,		/* 0x8010283C */
	TEL_ERR_PDP_RELEASE_STATE = -2146424771,	/* 0x8010283D */
	TEL_ERR_PROFILE_NOT_FOUND = -2146424671		/* 0x801028A1 */
};

/* Common event IDs used by TelMessageThread and TelAttributeManager */
enum TelCommonEventId {
	TEL_EVENT_NONE = 0,
	TEL_EVENT_THREAD_START = 257,
	TEL_EVENT_THREAD_STOP = 258,
	TEL_EVENT_ATTRIBUTE_CHANGED = 1793,
	TEL_EVENT_TIMER_TIMEOUT = 1794,
	TEL_EVENT_ATTRIBUTE_ERROR = 1795
};

/* Plugin allocator and string formatting utilities (0x8124E580..0x8124E795) */
paf::memory::HeapAllocator *telSetPluginAllocator(paf::Plugin *plugin);
paf::memory::HeapAllocator *telGetAllocator(void);
void *telMalloc(SceSize size);
void telFree(void *ptr);
paf::string telFormatString(const char *format, ...);
paf::wstring telFormatWString(const wchar_t *format, ...);

/* paf::allocator over the telephony heap, which reports no failure itself: the message
   queues keep their events in it (name ours) */
template <class T>
class TelAllocator : public paf::allocator<T> {
public:
	T *allocate(size_t count)
	{
		return (T *)telMalloc(count * sizeof(T));
	}

	void deallocate(T *ptr, size_t)
	{
		telFree(ptr);
	}

	void report_failure()
	{
	}
};

/* Trace output, compiled out of the release build */
#define TEL_TRACE(...) do { } while (0)

/* Trace setup from a configuration file; the release build reads nothing (SceTelReg
   3.650.011-CEX: 0x810299E6, 0x81029A2C) */
void telTraceInitialize(const paf::string &configFile);
void telTraceTerminate(void);

/* Vector-backed TelObject list container */
#ifdef TEL_RESULT_OUT_OF_LINE
/* SceTelReg's copy: the list is the vector itself (a base that the TelObject primary base
   puts at +4, so it is destroyed after TelObject), its objects come
   from the telephony heap
   (TelObjectList<TelOperatorApnInfo>: vtable 0x81065EB0, 0x810471E0..0x81047320) */
template <typename T>
class TelObjectList : public paf::vector<T>, public TelObject {
public:
	TelObjectList() {}
	virtual ~TelObjectList() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelObjectList<T>(*this)));
	}
	virtual bool IsValid() const
	{
		paf::vector<T> *items = const_cast<TelObjectList<T> *>(this);

		for (typename paf::vector<T>::iterator it = items->begin(); it != items->end(); ++it) {
			if (!it->IsValid())
				return false;
		}
		return true;
	}

	const paf::vector<T> &GetItems() const { return *this; }
	paf::vector<T> &GetItems() { return *this; }
};
#else
template <typename T>
class TelObjectList : public paf::vector<T>, public TelObject {
public:
	TelObjectList() {}
	explicit TelObjectList(const paf::vector<T> &items) : paf::vector<T>(items) {}
	virtual ~TelObjectList() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelObjectList<T>(*this)));
	}
	virtual bool IsValid() const
	{
		paf::vector<T> *items = const_cast<TelObjectList<T> *>(this);
		for (SceSize i = 0; i < items->size(); ++i) {
			if (!(*items)[i].IsValid())
				return false;
		}
		return true;
	}

	const paf::vector<T> &GetItems() const { return *this; }
	paf::vector<T> &GetItems() { return *this; }
};
#endif

/* Event payload passed through TelObservable and TelMessageThread (0x813DD648) */
class TelEventInfo : public TelObject {
public:
#ifdef TEL_RESULT_OUT_OF_LINE
	/*
	 * SceTelReg calls these out of line (0x81027FF0..0x8102808B): the
	 * TelCommonEventId overload (0x81027FF0) serves the message thread, the
	 * timer manager and the shell-service relay; every other event uses the
	 * int one (0x8102800C, base 0x81028028)
	 */
	TelEventInfo(TelCommonEventId eventId, int eventArg, int eventResult);
	TelEventInfo(int eventId, int eventArg, int eventResult);
	virtual ~TelEventInfo();
	virtual paf::common::SharedPtr<TelObject> Clone() const;
	virtual bool IsValid() const;

	int GetEventId() const;
	int GetEventArg() const;
	void SetEventArg(int arg);
	int GetEventResult() const;
	void SetEventResult(int result);
	void SetTimerHandle(SceUID timerId);
#else
	TelEventInfo(TelCommonEventId eventId, int eventArg, int eventResult)
		: m_timerHandle(0), m_eventId(eventId), m_eventArg(eventArg),
		  m_eventResult(eventResult)
	{
	}
	TelEventInfo(int eventId, int eventArg, int eventResult)
		: m_timerHandle(0), m_eventId(eventId), m_eventArg(eventArg),
		  m_eventResult(eventResult)
	{
	}
	virtual ~TelEventInfo() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const;
	virtual bool IsValid() const { return true; }

	int GetEventId() const { return m_eventId; }
	int GetEventArg() const { return m_eventArg; }
	void SetEventArg(int arg);
	int GetEventResult() const { return m_eventResult; }
	void SetEventResult(int result);
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
	void SetTimerHandle(SceUID timerId);
#else
	void SetTimerHandle(SceUID timerId) { m_timerHandle = timerId; }
#endif
#endif
	SceUID GetTimerHandle() const { return m_timerHandle; }
#if defined(TEL_RESULT_OUT_OF_LINE) || defined(SHELL_TEL_RESULT_OUT_OF_LINE)
	/* SceTelReg & SceShell set the category through the same out-of-line setter */
	void SetCategory(int category) { SetTimerHandle((SceUID)category); }
#else
	void SetCategory(int category) { m_timerHandle = (SceUID)category; }
#endif
	int GetCategory() const { return (int)m_timerHandle; }

protected:
	SceUID m_timerHandle;
	int m_eventId;
	int m_eventArg;
	int m_eventResult;
};

/* Observer interface (notified by TelObservable::NotifyObservers) */
class TelObserver {
public:
	virtual ~TelObserver() = 0;
	virtual void OnNotify(const TelEventInfo &event) = 0;
};

inline TelObserver::~TelObserver() {}

/* Pure abstract base interface for observable telephony subjects (vtable 0x81525000) */
class TelObservableInterface {
public:
	virtual ~TelObservableInterface() = 0;
	virtual void AddObserver(TelObserver *observer) = 0;
	virtual void RemoveObserver(TelObserver *observer) = 0;
	virtual void NotifyObservers(const TelEventInfo &event) = 0;
};

inline TelObservableInterface::~TelObservableInterface() {}

/* Thread-safe observable base class */
#ifdef TEL_NETCTL_INLINE_OBSERVER_VEC_DTOR
} /* namespace telephony */
PAF_VECTOR_INLINE_DTOR(telephony::TelObserver *)
namespace telephony {
#endif
class TelObservable : public TelObservableInterface {
public:
	TelObservable();
	inline __attribute__((always_inline)) TelObservable(const char *mutexName)
		: m_observerMutex(mutexName, 0), m_notifying(false)
	{
		if (m_observers.capacity() < 16)
			m_observers.reserve(16);
	}
	virtual ~TelObservable() {}
	virtual void AddObserver(TelObserver *observer);
	virtual void RemoveObserver(TelObserver *observer);
	virtual void NotifyObservers(const TelEventInfo &event);

protected:
	paf::vector<TelObserver *> m_observers;
	paf::thread::RMutex m_observerMutex;
	bool m_notifying;
};

/* Thread-safe observable base for SMS mediator (vtable 0x81536384, 9 slots) */
class TelSmsObservable : public TelObservable {
public:
	inline TelSmsObservable() : TelObservable("SceTelCmnObservable") {}
	__attribute__((noinline)) explicit TelSmsObservable(const char *mutexName)
		: TelObservable(mutexName)
	{
	}
	virtual ~TelSmsObservable() {}
	virtual TelephonyResult Initialize() = 0;
	virtual TelephonyResult Terminate() = 0;
	virtual TelephonyResult PostNormalEvent(const TelEventInfo &event) = 0;
	virtual TelephonyResult PostUrgentEvent(const TelEventInfo &event) = 0;
};

/* Attribute value types and descriptor table entries */
enum TelAttributeValueType {
	TEL_ATTR_VAL_NONE = 0,
	TEL_ATTR_VAL_INT = 1,
	TEL_ATTR_VAL_BOOL = 2,
	TEL_ATTR_VAL_FLOAT = 3,
	TEL_ATTR_VAL_STRING = 4
};

enum TelAttributeStorageType {
	TEL_ATTR_STORE_INT = 0,
	TEL_ATTR_STORE_FLOAT = 2,
	TEL_ATTR_STORE_STRING = 3
};

struct TelAttributeEntry {
	const char *categoryOrPath;
	int attributeId;
	const char *keyName;
	int storageType;
	SceSize maxStringSize;
};

struct TelAttributeValue {
	int attributeId;
	int valueType;
	bool boolValue;
	int intValue;
	float floatValue;
	paf::string stringValue;

	TelAttributeValue()
		: attributeId(0), valueType(TEL_ATTR_VAL_NONE), boolValue(false),
		  intValue(0), floatValue(0.0f), stringValue("")
	{
	}

	explicit TelAttributeValue(int id)
		: attributeId(id), valueType(TEL_ATTR_VAL_NONE), boolValue(false),
		  intValue(0), floatValue(0.0f), stringValue("")
	{
	}

	void SetInt(int val)
	{
		valueType = TEL_ATTR_VAL_INT;
		boolValue = (val != 0);
		intValue = val;
		floatValue = (float)val;
		stringValue = "";
	}

	void SetBool(bool val)
	{
		valueType = TEL_ATTR_VAL_BOOL;
		boolValue = val;
		intValue = val ? 1 : 0;
		floatValue = val ? 1.0f : 0.0f;
		stringValue = "";
	}

	void SetFloat(float val)
	{
		valueType = TEL_ATTR_VAL_FLOAT;
		boolValue = (val != 0.0f);
		intValue = (int)val;
		floatValue = val;
		stringValue = "";
	}

	void SetString(const paf::string &val)
	{
		valueType = TEL_ATTR_VAL_STRING;
		boolValue = false;
		intValue = 0;
		floatValue = 0.0f;
		stringValue = val;
	}
};

/* Abstract backend store for TelAttributeManager */
class TelAttributeStore {
public:
	TelAttributeStore();
	virtual ~TelAttributeStore() = 0;
	virtual TelephonyResult Initialize()
	{
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		return TelephonyResult();
#else
		return TelephonyResult();
#endif
	}
	virtual TelephonyResult Terminate()
	{
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		return TelephonyResult();
#else
		return TelephonyResult();
#endif
	}
	virtual int GetMask() const = 0;
	virtual TelephonyResult SetAttribute(const TelAttributeValue &attr)
	{
		(void)attr;
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		TelephonyResult result;
		result.SetCode(TEL_ERR_NOT_SUPPORTED);
		return result;
#else
		return TelephonyResult(TEL_ERR_NOT_SUPPORTED);
#endif
	}
	virtual TelephonyResult GetAttribute(TelAttributeValue *outAttr)
	{
		(void)outAttr;
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		TelephonyResult result;
		result.SetCode(TEL_ERR_NOT_SUPPORTED);
		return result;
#else
		return TelephonyResult(TEL_ERR_NOT_SUPPORTED);
#endif
	}
	virtual TelephonyResult AddAttribute(const TelAttributeValue &delta)
	{
		(void)delta;
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		TelephonyResult result;
		result.SetCode(TEL_ERR_NOT_SUPPORTED);
		return result;
#else
		return TelephonyResult(TEL_ERR_NOT_SUPPORTED);
#endif
	}
	virtual TelephonyResult SetInt(int attrId, int value)
	{
		(void)attrId;
		(void)value;
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		TelephonyResult result;
		result.SetCode(TEL_ERR_NOT_SUPPORTED);
		return result;
#else
		return TelephonyResult(TEL_ERR_NOT_SUPPORTED);
#endif
	}
	virtual TelephonyResult GetInt(int attrId, int *outValue)
	{
		(void)attrId;
		(void)outValue;
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		TelephonyResult result;
		result.SetCode(TEL_ERR_NOT_SUPPORTED);
		return result;
#else
		return TelephonyResult(TEL_ERR_NOT_SUPPORTED);
#endif
	}
	virtual TelephonyResult AddInt(int attrId, int delta)
	{
		(void)attrId;
		(void)delta;
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		TelephonyResult result;
		result.SetCode(TEL_ERR_NOT_ALLOWED);
		return result;
#else
		return TelephonyResult(TEL_ERR_NOT_ALLOWED);
#endif
	}
	virtual TelephonyResult SetFloat(int attrId, float value)
	{
		(void)attrId;
		(void)value;
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		TelephonyResult result;
		result.SetCode(TEL_ERR_NOT_SUPPORTED);
		return result;
#else
		return TelephonyResult(TEL_ERR_NOT_SUPPORTED);
#endif
	}
	virtual TelephonyResult GetFloat(int attrId, float *outValue)
	{
		(void)attrId;
		(void)outValue;
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		TelephonyResult result;
		result.SetCode(TEL_ERR_NOT_SUPPORTED);
		return result;
#else
		return TelephonyResult(TEL_ERR_NOT_SUPPORTED);
#endif
	}
	virtual TelephonyResult AddFloat(int attrId, float delta)
	{
		(void)attrId;
		(void)delta;
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		TelephonyResult result;
		result.SetCode(TEL_ERR_NOT_SUPPORTED);
		return result;
#else
		return TelephonyResult(TEL_ERR_NOT_SUPPORTED);
#endif
	}
	virtual TelephonyResult SetString(int attrId, const paf::string &value)
	{
		(void)attrId;
		(void)value;
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		TelephonyResult result;
		result.SetCode(TEL_ERR_NOT_SUPPORTED);
		return result;
#else
		return TelephonyResult(TEL_ERR_NOT_SUPPORTED);
#endif
	}
	virtual TelephonyResult GetString(int attrId, paf::string *outValue)
	{
		(void)attrId;
		(void)outValue;
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		TelephonyResult result;
		result.SetCode(TEL_ERR_NOT_SUPPORTED);
		return result;
#else
		return TelephonyResult(TEL_ERR_NOT_SUPPORTED);
#endif
	}
	virtual TelephonyResult SetBool(int attrId, bool value)
	{
		(void)attrId;
		(void)value;
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		TelephonyResult result;
		result.SetCode(TEL_ERR_NOT_SUPPORTED);
		return result;
#else
		return TelephonyResult(TEL_ERR_NOT_SUPPORTED);
#endif
	}
	virtual TelephonyResult GetBool(int attrId, bool *outValue)
	{
		(void)attrId;
		(void)outValue;
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		TelephonyResult result;
		result.SetCode(TEL_ERR_NOT_SUPPORTED);
		return result;
#else
		return TelephonyResult(TEL_ERR_NOT_SUPPORTED);
#endif
	}
};

inline TelAttributeStore::~TelAttributeStore() {}

/* Factory interface that populates TelAttributeManager's store list */
class TelAttributeFactory {
public:
	virtual ~TelAttributeFactory() {}
	virtual TelephonyResult CreateStores(paf::vector<TelAttributeStore *> *stores) = 0;
	virtual TelephonyResult DestroyStores(paf::vector<TelAttributeStore *> *stores) = 0;
};

/* Singleton attribute manager (0x813DCC20..0x813DD097) */
class TelAttributeManager : public TelObservable {
public:
	explicit TelAttributeManager(TelAttributeFactory *factory);
	virtual ~TelAttributeManager();

	static TelephonyResult Initialize(TelAttributeFactory *factory);
	static TelephonyResult Terminate();
	static TelAttributeManager *GetInstance();

	TelephonyResult InitStores();
	TelephonyResult TermStores();
	TelephonyResult SetAttribute(const TelAttributeValue &attr);
	TelephonyResult GetAttribute(TelAttributeValue *outAttr);

private:
	paf::vector<TelAttributeStore *> m_stores;
	TelAttributeFactory *m_factory;
};

/* Wrapper around SceIniFileProcessor (0x813DD774..0x813DDF35) */
class TelIniFileAccessor {
public:
	TelIniFileAccessor();
	virtual ~TelIniFileAccessor();

	virtual TelephonyResult Initialize();
	virtual TelephonyResult Terminate();
	virtual TelephonyResult Open(const paf::string &path, bool writable);
	virtual TelephonyResult Close();
	virtual TelephonyResult Flush();
	virtual TelephonyResult GetString(const paf::string &key, paf::string *outValue);
	virtual TelephonyResult GetInt(const paf::string &key, int *outValue);
	virtual TelephonyResult GetFloat(const paf::string &key, float *outValue);
	virtual TelephonyResult SetString(const paf::string &key, const paf::string &value);
	virtual TelephonyResult SetInt(const paf::string &key, int value);
	virtual TelephonyResult SetFloat(const paf::string &key, float value);
	virtual TelephonyResult GetNextString(const paf::string &key, paf::string *outValue);
	virtual TelephonyResult GetNextInt(const paf::string &key, int *outValue);
	virtual TelephonyResult GetNextFloat(const paf::string &key, float *outValue);
	virtual TelephonyResult RemoveKey(const paf::string &key);

protected:
	bool m_isOpen;
	IniFileProcessor m_processor;
	IniAllocatorOps *m_allocatorOps;
};

/* Scoped APN list INI file accessor (0x813DDF36..0x813DE1E7) */
class TelApnIniFileAccessor : public TelIniFileAccessor {
public:
	TelApnIniFileAccessor();
	virtual ~TelApnIniFileAccessor();

	virtual TelephonyResult Open(const paf::string &path, bool writable);
	TelephonyResult OpenForMcc(SceUInt16 mcc);
};

/* INI-backed attribute store base class (0x813DE1E8..0x813DF26F) */
class TelIniFileAttributeBase : public TelAttributeStore {
public:
	TelIniFileAttributeBase();
	virtual ~TelIniFileAttributeBase() = 0;

	virtual TelephonyResult Initialize();
	virtual TelephonyResult Terminate();
	virtual int GetMask() const = 0;
	virtual TelephonyResult SetAttribute(const TelAttributeValue &attr);
	virtual TelephonyResult GetAttribute(TelAttributeValue *outAttr);
	virtual TelephonyResult SetInt(int attrId, int value);
	virtual TelephonyResult GetInt(int attrId, int *outValue);
	virtual TelephonyResult SetFloat(int attrId, float value);
	virtual TelephonyResult GetFloat(int attrId, float *outValue);
	virtual TelephonyResult SetString(int attrId, const paf::string &value);
	virtual TelephonyResult GetString(int attrId, paf::string *outValue);
	virtual const TelAttributeEntry *FindEntry(int attrId) const = 0;

protected:
	TelIniFileAccessor m_accessor;
	paf::map<int, TelAttributeValue> m_cache;
	paf::thread::Mutex m_mutex;
};

inline TelIniFileAttributeBase::~TelIniFileAttributeBase() {}

/* Wrapper around sceRegMgr*ForUser (0x813E2590..0x813E284B) */
class TelRegistoryAccessor {
public:
	TelRegistoryAccessor();
	virtual ~TelRegistoryAccessor();

#ifdef TEL_RESULT_OUT_OF_LINE
	virtual TelephonyResult Initialize() { return TelephonyResult(); }
	virtual TelephonyResult Terminate() { return TelephonyResult(); }
#else
	__attribute__((noinline)) virtual TelephonyResult Initialize() { return TelephonyResult(); }
	__attribute__((noinline)) virtual TelephonyResult Terminate() { return TelephonyResult(); }
#endif
	virtual TelephonyResult Open(const paf::string &category);
	virtual TelephonyResult Close();
	virtual TelephonyResult GetInt(const paf::string &key, int *outValue);
	virtual TelephonyResult GetFloat(const paf::string &key, float *outValue);
	virtual TelephonyResult GetString(const paf::string &key, paf::string *outValue);
	virtual TelephonyResult GetBinary(const paf::string &key, void *outBuf, SceSize size);
	virtual TelephonyResult SetInt(const paf::string &key, int value);
	virtual TelephonyResult SetFloat(const paf::string &key, float value);
	virtual TelephonyResult SetString(const paf::string &key, const paf::string &value,
					  SceSize maxSize);
	virtual TelephonyResult SetBinary(const paf::string &key, const void *buf, SceSize size);
	virtual TelephonyResult RemoveKey(const paf::string &key)
	{
		(void)key;
#ifdef SHELL_TEL_RESULT_OUT_OF_LINE
		TelephonyResult res;
		res.SetCode(TEL_ERR_NOT_SUPPORTED);
		return res;
#else
		return TelephonyResult(TEL_ERR_NOT_SUPPORTED);
#endif
	}

protected:
	paf::string m_category;
};

/* Registry-backed attribute store base class (0x813E284C..0x813E36AF) */
class TelRegistoryAttributeBase : public TelAttributeStore {
public:
	TelRegistoryAttributeBase();
	virtual ~TelRegistoryAttributeBase() = 0;

	virtual TelephonyResult Initialize();
	virtual TelephonyResult Terminate();
	virtual int GetMask() const = 0;
	virtual TelephonyResult SetAttribute(const TelAttributeValue &attr);
	virtual TelephonyResult GetAttribute(TelAttributeValue *outAttr);
	virtual TelephonyResult SetInt(int attrId, int value);
	virtual TelephonyResult GetInt(int attrId, int *outValue);
	virtual TelephonyResult SetFloat(int attrId, float value);
	virtual TelephonyResult GetFloat(int attrId, float *outValue);
	virtual TelephonyResult SetString(int attrId, const paf::string &value);
	virtual TelephonyResult GetString(int attrId, paf::string *outValue);
	virtual const TelAttributeEntry *FindEntry(int attrId) const = 0;

protected:
	TelRegistoryAccessor m_accessor;
	paf::thread::Mutex m_mutex;
};

inline TelRegistoryAttributeBase::~TelRegistoryAttributeBase() {}

/* In-memory temporary attribute store base class (0x813E3714..0x813E446F) */
class TelTemporaryAttributeBase : public TelAttributeStore {
public:
	TelTemporaryAttributeBase();
	virtual ~TelTemporaryAttributeBase() = 0;

	virtual TelephonyResult Initialize() { return TelephonyResult(); }
	virtual TelephonyResult Terminate();
	virtual int GetMask() const = 0;
	virtual TelephonyResult SetAttribute(const TelAttributeValue &attr);
	virtual TelephonyResult GetAttribute(TelAttributeValue *outAttr);
	virtual TelephonyResult AddAttribute(const TelAttributeValue &delta);
	virtual TelephonyResult SetInt(int attrId, int value);
	virtual TelephonyResult GetInt(int attrId, int *outValue);
	virtual TelephonyResult AddInt(int attrId, int delta);
	virtual TelephonyResult SetFloat(int attrId, float value);
	virtual TelephonyResult GetFloat(int attrId, float *outValue);
	virtual TelephonyResult AddFloat(int attrId, float delta);
	virtual TelephonyResult SetString(int attrId, const paf::string &value);
	virtual TelephonyResult GetString(int attrId, paf::string *outValue);
	virtual TelephonyResult SetBool(int attrId, bool value);
	virtual TelephonyResult GetBool(int attrId, bool *outValue);

protected:
	paf::map<int, TelAttributeValue> m_values;
	paf::thread::Mutex m_mutex;
};

inline TelTemporaryAttributeBase::~TelTemporaryAttributeBase() {}

/* Calendar DateTime wrapper (0x813DD098..0x813DD647) */
class TelDateTime {
public:
	TelDateTime();
	TelDateTime(SceUInt16 year, SceUInt16 month, SceUInt16 day, SceUInt16 hour,
		    SceUInt16 minute, SceUInt16 second, SceUInt16 millisecond);
	virtual ~TelDateTime();

	paf::wstring FormatLocaleString() const;
	paf::string FormatIsoString() const;
	void ParseIsoString(const paf::string &isoStr);
	void ApplyQuarterHourTimezone(int quarterHoursEast);
	void ConvertUtcToLocal();

	paf::datetime::DateTime &GetDateTime() { return m_dateTime; }
	const paf::datetime::DateTime &GetDateTime() const { return m_dateTime; }

private:
	paf::datetime::DateTime m_dateTime;
};

/* IMEI string wrapper (0x813DD678..0x813DD773) */
class TelImeiInfo {
public:
	TelImeiInfo();
	virtual ~TelImeiInfo();
	virtual bool IsValid() const;

	TelephonyResult SetImei(const paf::string &imei);
	TelephonyResult GetImei(paf::string *outImei) const;
	const paf::string &GetValue() const { return m_imei; }

private:
	paf::string m_imei;
};

/* Thread base class wrapping paf::thread::Thread (0x813E4470..0x813E4575) */
class TelThread : public paf::thread::Thread {
public:
	TelThread(const char *name, int priority, SceSize stackSize);
	virtual ~TelThread();

	virtual void EntryFunction();
	virtual TelephonyResult StartThread(void *userArg);
	virtual TelephonyResult StopThread();
	virtual void CancelThread();
	virtual void JoinThread();
	virtual int IsThreadAlive() { return m_exitResult; }
	virtual int Run(void *userArg) = 0;

	static void SleepMs(SceUInt32 msec);
	bool IsThreadCanceled();

protected:
	const char *m_threadName;
	void *m_userArg;
	int m_exitResult;
};

/* events kept by value; the list lives on the telephony heap (name ours) */
typedef paf::vector<paf::common::SharedPtr<TelEventInfo>, TelAllocator<paf::common::SharedPtr<TelEventInfo> > >
	TelEventList;

/* Two-priority thread-safe event queue (0x81454104..0x814544FF) */
class TelMessageQueue {
public:
	TelMessageQueue(const char *name, SceSize maxCount);
	~TelMessageQueue();

	TelephonyResult Activate();
	TelephonyResult Deactivate();
	TelephonyResult Push(const TelEventInfo &event, int priority);
	TelephonyResult WaitForMessage();
	bool Pop(paf::common::SharedPtr<TelEventInfo> *outEvent, int priority);

private:
	SceSize m_maxCount;
	bool m_active;
	TelEventList m_queues[2];
	paf::thread::Mutex m_mutex;
	paf::thread::Cond m_notFullCond;
	paf::thread::Cond m_notEmptyCond;
};

/* Message-queue receiver interface for TelMessageThread */
class TelMessageReceiver {
public:
	virtual ~TelMessageReceiver() {}
	virtual void OnHandleEvent(const TelEventInfo &event) = 0;
	virtual TelephonyResult PostMessage(const TelEventInfo &event) = 0;
	virtual TelephonyResult PostUrgentMessage(const TelEventInfo &event) = 0;
};

/* Event-driven worker thread (0x813DF9B8..0x813DFDF7) */
class TelMessageThread : public TelThread, public TelMessageReceiver {
public:
	TelMessageThread(const char *name, int priority, SceSize stackSize);
	virtual ~TelMessageThread();

	virtual TelephonyResult StartThread(void *userArg);
	virtual TelephonyResult StopThread();
	virtual int Run(void *userArg);
	virtual TelephonyResult DispatchEvent(const TelEventInfo &event);
	virtual TelephonyResult PostMessage(const TelEventInfo &event);
	virtual TelephonyResult PostUrgentMessage(const TelEventInfo &event);
	/* slot 12: returns 0; no subclass overrides it and nothing calls it, so Sony's name is unknown */
	virtual int Reserved() { return 0; }
	virtual void OnHandleEvent(const TelEventInfo &event) { (void)event; }
	virtual void OnStart() { TelephonyResult ret; }
	virtual void OnStop();

protected:
	TelMessageQueue *m_queue;
};

/* Timer manager backed by sceKernelCreateTimer + MainThreadCallList (0x813E4576..0x813E4C2F) */
struct TelTimerEntry {
	paf::common::SharedPtr<TelEventInfo> event;
	TelObserver *observer;
};

class TelTimerManager {
public:
	TelTimerManager();
	~TelTimerManager();

	static TelephonyResult Initialize();
	static TelephonyResult Terminate();
	static TelTimerManager *GetInstance();

	TelephonyResult StartTimer(SceUInt32 msec, TelObserver *observer, SceUID *outTimerId,
				   const TelEventInfo &event);
#ifdef TEL_RESULT_OUT_OF_LINE
	/* a timer that sends the plain timeout event */
	TelephonyResult StartTimer(SceUInt32 msec, TelObserver *observer, SceUID *outTimerId);
#endif
	TelephonyResult CancelTimer(SceUID timerId);
	TelephonyResult CancelAllTimers();
	void OnTimerFired(SceUID timerId);

private:
	static int TimerCallback(int notifyId, int notifyCount, int notifyArg, void *common);
	static inline void MainThreadPoll(void *arg)
	{
		(void)arg;
		sceKernelCheckCallback();
	}

	paf::map<SceUID, TelTimerEntry> m_timers;
	SceUID m_callbackId;
	paf::thread::RMutex m_mutex;
};

/* Roaming indicator (0x813E36B0..0x813E3713) */
class TelRoamingInfo {
public:
	TelRoamingInfo();
	virtual ~TelRoamingInfo();
	virtual bool IsValid() const { return true; }

	TelephonyResult SetState(int state);
	int GetState() const { return m_state; }

private:
	int m_state;
};

/* Packet bearer capability (0x813E22E0..0x813E235F) */
class TelPacketBearerInfo {
public:
	TelPacketBearerInfo();
	virtual ~TelPacketBearerInfo();
	virtual bool IsValid() const { return true; }

	TelephonyResult SetBearerType(int bearerType);
	TelephonyResult GetMappedBearerType(int *outMappedType) const;
	int GetBearerType() const { return m_bearerType; }

private:
	int m_bearerType;
};

/* Call end reason filter entry (0x813E2360..0x813E24B3) */
class TelCallEndReasonInfo {
public:
	TelCallEndReasonInfo();
	TelCallEndReasonInfo(int callEndType, const paf::vector<int> &reasonCodes);
#ifdef TEL_RESULT_OUT_OF_LINE
	/* SceTelReg emits these with its operator profile filter (0x81028EC4..0x81028F27) */
	virtual ~TelCallEndReasonInfo() {}
	virtual bool IsValid() const { return m_callEndType > 0 && m_reasonCodes.size() != 0; }
#else
	virtual ~TelCallEndReasonInfo();
	virtual bool IsValid() const;
#endif

	TelephonyResult SetSingleReason(int callEndType, int reasonCode);
	TelephonyResult GetFirstReason(int *outCallEndType, int *outReasonCode) const;
	bool Matches(int callEndType, int reasonCode) const;

private:
	int m_callEndType;
	paf::vector<int> m_reasonCodes;
};

/* Antenna signal threshold list & factory (0x813DBD48..0x813DC28F) */
class TelAntennaLevelThreshold {
public:
	TelAntennaLevelThreshold();
	virtual ~TelAntennaLevelThreshold();
	virtual bool IsValid() const { return true; }

	TelephonyResult SetThreshold(int threshold);
	int GetThreshold() const { return m_threshold; }

private:
	int m_threshold;
};

class TelAntennaThresholdInfo {
public:
	TelAntennaThresholdInfo();
	virtual ~TelAntennaThresholdInfo();
	virtual bool IsValid() const { return true; }

	TelephonyResult SetThresholds(const paf::vector<int> &thresholds);
	TelephonyResult GetThresholds(paf::vector<int> *outThresholds) const;

private:
	paf::vector<int> m_thresholds;
};

class TelAntennaThresholdInfoFactory {
public:
	virtual ~TelAntennaThresholdInfoFactory();
	virtual TelephonyResult Create(int radioType, TelAntennaThresholdInfo *outInfo);
};

class TelAntennaThresholdInfoUtil {
public:
	virtual ~TelAntennaThresholdInfoUtil();
	virtual TelephonyResult LoadFromIni(int radioType, TelAntennaThresholdInfo *outInfo);
};

/* Operator APN info & APN list (0x813DC290..0x813DCC1F) */
struct TelOperatorApnRawRecord {
	char apnName[101];
	char contractStringId[128];
	char userId[127];
	char password[128];
	int billingPlan;
	int autoSelectable;
};

#ifdef TEL_RESULT_OUT_OF_LINE
/* SceTelReg's copy (0x810279A0..0x81027DC3, Clone 0x8104C7D0): a clonable TelObject with
   getters only, out of line */
class TelOperatorApnInfo : public TelephonyOperator {
public:
	TelOperatorApnInfo();
	TelOperatorApnInfo(const TelephonyOperator &baseOp);
	virtual ~TelOperatorApnInfo();
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelOperatorApnInfo(*this)));
	}
	virtual bool IsValid() const;

	TelephonyResult SetApnCredentials(const TelephonyOperator &credentials)
	{
		TelephonyResult ret;
		ret = SetCredentials(credentials.GetName(), credentials.GetUserId(),
				     credentials.GetPassword());
		return ret;
	}
	TelephonyResult GetApnCredentials(TelephonyOperator *outCredentials) const;
	paf::string GetContractStringId() const;
	void Dump() const;
	const int &GetBillingPlan() const;
	bool IsAutoSelectable() const;
#else
class TelOperatorApnInfo : public TelephonyOperator {
public:
	TelOperatorApnInfo();
	TelOperatorApnInfo(const TelephonyOperator &baseOp);
	virtual ~TelOperatorApnInfo();
	virtual void *CloneObject() const;
	virtual bool IsValid() const { return true; }

	TelephonyResult SetApnCredentials(const TelephonyOperator &credentials);
	TelephonyResult GetApnCredentials(TelephonyOperator *outCredentials) const;
	TelephonyResult SetContractStringId(const paf::string &contractStringId);
	void SetBillingPlan(int billingPlan);
	const int &GetBillingPlan() const;
	void SetAutoSelectable();
	bool IsAutoSelectable() const { return m_autoSelectable; }
	const paf::string &GetContractStringId() const { return m_contractStringId; }
#endif

	void UnpackFromRaw(const TelOperatorApnRawRecord *raw);
	void PackToRaw(TelOperatorApnRawRecord *raw) const;
	/* the same APN: name, user and password (SceTelReg 0x81027DBA) */
	bool operator==(const TelOperatorApnInfo &other) const;

private:
	paf::string m_contractStringId;
	int m_billingPlan;
	bool m_autoSelectable;
};

} /* namespace telephony */
PAF_VECTOR_INLINE_DTOR(telephony::TelOperatorApnInfo)
namespace telephony {

class TelApnInfoList : public TelObject {
public:
	virtual ~TelApnInfoList() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelApnInfoList(*this)));
	}
	virtual bool IsValid() const
	{
		for (SceSize i = 0; i < m_entries.size(); ++i) {
			if (!m_entries[i].IsValid())
				return false;
		}
		return true;
	}

	paf::vector<TelOperatorApnInfo> &GetEntries() { return m_entries; }
	const paf::vector<TelOperatorApnInfo> &GetEntries() const { return m_entries; }
	bool ContainsApnName(const paf::string &apnName) const;

private:
	paf::vector<TelOperatorApnInfo> m_entries;
};

class TelApnInfoListFactory {
public:
	virtual ~TelApnInfoListFactory();
	virtual TelephonyResult Create(const TelephonyPlmn &plmn, TelApnInfoList *outList);
};

class TelApnInfoListUtil {
public:
	virtual ~TelApnInfoListUtil();
	virtual TelephonyResult LoadForPlmn(const TelephonyPlmn &plmn, TelApnInfoList *outList);
#ifdef TEL_RESULT_OUT_OF_LINE
	static void FilterByBillingPlan(const int &billingPlan,
					TelObjectList<TelOperatorApnInfo> *items,
					TelObjectList<TelOperatorApnInfo> *outItems);
	/* an APN's contract name: the plugin's string of its contract string ID, else the ID
	   itself; the APN's name without one */
	static paf::wstring GetContractName(const TelOperatorApnInfo &apnInfo,
					    const paf::Plugin *plugin);
#endif
};

/* APN list background downloader (0x813DCBEA, 0x813E6264..0x813E75BF) */
TelephonyResult telStartApnInfoListDownloader(void);

/* MCC/MNC utilities (0x813DF270..0x813DF9B7) */
class TelMccMncUtil {
public:
	TelMccMncUtil();
	virtual ~TelMccMncUtil();

	bool HasApnEntry(const paf::string &plmnDigits, SceSize prefixLen);
	TelephonyResult ResolveFromImsi(TelephonyPlmn *outPlmn, const paf::string &imsi);
	TelephonyResult ResolveFromNumeric(TelephonyPlmn *outPlmn, SceUInt16 mcc, SceUInt16 mnc);

private:
	bool m_initialized;
};

/* Network scan & network state objects (0x813DFDF8..0x813E0C77) */
struct TelNetScanRawRecord {
	int mcc;
	int mnc;
	int status;
	int accessTech;
	int roamingState;
	int signalQuality;
	int radioCapability;
	wchar_t operatorName[32];
};

class TelNetScanInfo : public TelObject {
public:
	TelNetScanInfo();
	TelNetScanInfo(const TelNetScanInfo &src);
	TelNetScanInfo &operator=(const TelNetScanInfo &src);
	virtual ~TelNetScanInfo();
	virtual bool IsValid() const { return true; }

	TelephonyResult SetPlmnCodes(SceUInt16 mcc, SceUInt16 mnc);
	TelephonyResult GetPlmn(TelephonyPlmn *outPlmn) const;
	TelephonyResult SetOperatorNameUtf8(const paf::string &nameUtf8);
	TelephonyResult SetOperatorName(const paf::wstring &name);
	TelephonyResult GetOperatorName(paf::wstring *outName) const;
	TelephonyResult SetStatus(int status);
	TelephonyResult SetAccessTech(int accessTech);
	TelephonyResult SetRoamingState(int roamingState);
	TelephonyResult SetSignalQuality(int quality);
	TelephonyResult SetRadioCapability(int capability);
	int GetRadioCapability() const;

	void PackToRaw(TelNetScanRawRecord *outRaw) const;
	void UnpackFromRaw(const TelNetScanRawRecord *raw);

private:
	TelephonyPlmn m_plmn;
	paf::wstring m_operatorName;
	int m_status;
	int m_accessTech;
	TelRoamingInfo m_roamingInfo;
	int m_signalQuality;
	int m_radioCapability;
};

class TelNetworkInfo {
public:
	TelNetworkInfo();
	virtual ~TelNetworkInfo();
#ifdef TEL_RESULT_OUT_OF_LINE
	/* SceTelReg: IsValid out of line (0x8104125A), Reset folded into the constructor */
	virtual bool IsValid() const;

	TelephonyResult Reset()
	{
		TelephonyResult ret;
		m_networkType = 0;
		m_registrationState = 0;
		m_signalRssi = 0;
		m_operatorName = "";
		m_roamingState = 0;
		m_mcc = 0;
		m_signalLevel = -1;
		m_mnc = 0;
		return ret;
	}
	int GetRegistrationState() const;
#else
	virtual bool IsValid() const { return true; }

	TelephonyResult Reset();
	int GetRegistrationState() const { return m_registrationState; }
#endif
	TelephonyResult SetNetworkType(int networkType);
	TelephonyResult GetMappedNetworkType(int *outType) const;
#ifdef TEL_RESULT_OUT_OF_LINE
	/* SceTelReg's copy takes the values by reference (0x81041208, 0x8104124A) */
	TelephonyResult SetRegistrationState(const int &regState);
#else
	TelephonyResult SetRegistrationState(int regState);
#endif
	TelephonyResult SetPlmnCodes(SceUInt16 mcc, SceUInt16 mnc);
	TelephonyResult GetPlmn(TelephonyPlmn *outPlmn) const;
#ifdef TEL_RESULT_OUT_OF_LINE
	TelephonyResult SetSignalRssi(const int &rssi);
#else
	TelephonyResult SetSignalRssi(int rssi);
#endif
	TelephonyResult GetSignalRssi(int *outRssi) const;
	TelephonyResult SetSignalLevel(int level);
	TelephonyResult GetSignalLevel(int *outLevel) const;
	TelephonyResult SetRoamingState(int roamingState);
	TelephonyResult GetMappedRoamingState(int *outState) const;
	void SetOperatorName(const paf::string &name);

private:
	int m_networkType;
	int m_registrationState;
	SceUInt16 m_mcc;
	SceUInt16 m_mnc;
	int m_signalRssi;
	int m_signalLevel;
	int m_roamingState;
	paf::string m_operatorName;
};

/* Network code -> localized operator display name lookup (0x813E0240..0x813E09DB) */
class TelNetworkCodeUtil {
public:
	static paf::string FormatPlmnFallbackName(const TelephonyPlmn &plmn);
	static TelephonyResult LookupOperatorNames(const TelephonyPlmn &plmn,
						   paf::wstring *outFullName,
						   paf::wstring *outShortName);
};

/* Operator profile & factory (0x813E0C78..0x813E22DF) */
struct TelOperatorProfileRawRecord {
	int mcc;
	int mnc;
	int needSimEnable;
	int networkType;
	int billingPlan;
	char operatorName[32];
	char registrationUrl[256];
	char iconPath[64];
	char apnName[32];
	char apnUserId[32];
	char apnPassword[32];
};

/* how an operator profile connects */
enum TelOperatorNetworkType {
	/* through an APN of the profile's */
	TEL_NETWORK_SETTING_APN = 1,
	/* through the operator's web page */
	TEL_NETWORK_SETTING_WEB = 3
};

#ifdef TEL_RESULT_OUT_OF_LINE
/* SceTelReg's copies (0x810289C0..0x81028E53): accessors out of line, profile read only */
class TelOperatorNetworkSetting {
public:
	TelOperatorNetworkSetting();
	virtual ~TelOperatorNetworkSetting();

	void SetNetworkType(int type);
	int GetNetworkType() const;
	void SetApnCredentials(const paf::string &apn, const paf::string &userId,
			       const paf::string &password);
	void GetApnCredentials(paf::string *outApn, paf::string *outUserId,
			       paf::string *outPassword) const;
	const TelephonyOperator &GetApn() const;
	void SetBillingPlan(const int &billingPlan);
	const int &GetBillingPlan() const;

private:
	int m_networkType;
	TelephonyOperator m_apn;
	int m_billingPlan;
};

class TelOperatorProfile : public TelObject {
public:
	TelOperatorProfile();
	virtual ~TelOperatorProfile();
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(static_cast<TelObject *>(
			new (telGetAllocator()) TelOperatorProfile(*this)));
	}
	virtual bool IsValid() const;

	void GetRegistrationUrl(paf::string *outUrl) const;
	void GetIconPath(paf::string *outIconPath) const;
	TelephonyResult GetApnCredentials(paf::string *outApn, paf::string *outUserId,
					  paf::string *outPassword) const;
	TelephonyResult GetNetworkSetting(TelOperatorNetworkSetting *outSetting) const;
	const TelOperatorNetworkSetting &GetNetworkSetting() const;
	void UnpackFromRaw(const TelOperatorProfileRawRecord *raw);

private:
	TelephonyPlmn m_plmn;
	paf::string m_operatorName;
	paf::string m_registrationUrl;
	paf::string m_iconPath;
	TelOperatorNetworkSetting m_networkSetting;
	bool m_needSimEnable;
	TelObjectList<TelCallEndReasonInfo> m_callEndReasons;
	paf::string m_version;
};

class TelOperatorProfileUtil {
public:
	static void FilterByBillingPlan(const int &billingPlan,
					TelObjectList<TelOperatorProfile> *profiles,
					TelObjectList<TelOperatorProfile> *outProfiles);
};
#else
class TelOperatorNetworkSetting {
public:
	TelOperatorNetworkSetting();
	virtual ~TelOperatorNetworkSetting();

	void SetNetworkType(int type) { m_networkType = type; }
	int GetNetworkType() const { return m_networkType; }
	void SetApnCredentials(const paf::string &apn, const paf::string &userId,
			       const paf::string &password);
	void GetApnCredentials(TelephonyOperator *outOp) const;
	void SetBillingPlan(const int &billingPlan);
	const int &GetBillingPlan() const { return m_billingPlan; }

private:
	int m_networkType;
	TelephonyOperator m_apn;
	int m_billingPlan;
};

class TelOperatorProfile : public TelObject {
public:
	TelOperatorProfile();
	virtual ~TelOperatorProfile();
	virtual paf::common::SharedPtr<TelObject> Clone() const;
	virtual bool IsValid() const { return true; }

	void SetPlmn(const TelephonyPlmn &plmn);
	void SetOperatorName(const paf::string &name);
	void SetRegistrationUrl(const paf::string &url);
	void SetIconPath(const paf::string &iconPath);
	void SetNeedSimEnable(bool needEnable);
	TelephonyResult SetNetworkSetting(const TelOperatorNetworkSetting &setting);
	void SetCallEndReasons(const paf::vector<TelCallEndReasonInfo> &reasons);
	const paf::vector<TelCallEndReasonInfo> &GetCallEndReasons() const;
	void SetVersion(const paf::string &version);
	void GetVersion(paf::string *outVersion) const;
	void PackToRaw(TelOperatorProfileRawRecord *outRaw) const;
	void UnpackFromRaw(const TelOperatorProfileRawRecord *raw);

private:
	TelephonyPlmn m_plmn;
	paf::string m_operatorName;
	paf::string m_registrationUrl;
	paf::string m_iconPath;
	TelOperatorNetworkSetting m_networkSetting;
	bool m_needSimEnable;
	TelObjectList<TelCallEndReasonInfo> m_callEndReasons;
	paf::string m_version;
};

#endif

class TelOperatorProfileFactory {
public:
	TelOperatorProfileFactory(int operatorId, const TelephonyPlmn &plmn, SceUInt8 flags);
	virtual ~TelOperatorProfileFactory();

	void ParseReasonList(const paf::string &csvText, paf::vector<int> *outReasons) const;
	bool MatchesPlmnList(const paf::string &csvText, const TelephonyPlmn &plmn) const;
	TelephonyResult LoadProfiles(paf::vector<TelOperatorProfile> *outProfiles);
	TelephonyResult LoadSupportedPlmns(paf::vector<TelephonyPlmn> *outPlmns);

private:
	int m_operatorId;
	TelephonyPlmn m_plmn;
	bool m_checkPlmnMatch;
	int m_urlVariantIndex;
};

/* Phone number & PIN/PUK/CK validation objects (0x813E24B4..0x813E258F, 0x813E5D3C..0x813E61DB) */
class TelPhoneNumber : public TelObject {
public:
	TelPhoneNumber();
	explicit TelPhoneNumber(const char *digits);
#ifdef TEL_RESULT_OUT_OF_LINE
	/* SceTelReg keeps the destructor and GetDigits out of line (0x81028F48, 0x81028F88)
	   and Clone inline (0x8104D57C) */
	virtual ~TelPhoneNumber();
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelPhoneNumber(*this)));
	}
#else
	virtual ~TelPhoneNumber() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const;
#endif
	virtual bool IsValid() const;
	virtual bool IsEmpty() const;

	void SetDigits(const char *digits);
#ifdef TEL_RESULT_OUT_OF_LINE
	const char *GetDigits() const;
#else
	const char *GetDigits() const { return m_digits; }
#endif

	static bool ValidateDigits(const char *digits);

private:
	char m_digits[33];
	char m_secondaryDigits[33];
};

class TelPinCode : public TelObject {
public:
	TelPinCode();
	explicit TelPinCode(const paf::string &code);
	virtual ~TelPinCode();
	virtual bool IsValid() const;
#ifdef TEL_RESULT_OUT_OF_LINE
	/* SceTelReg calls it out of line (0x8104138C) */
	const paf::string &GetCode() const;
#else
	const paf::string &GetCode() const { return m_code; }
#endif
#ifdef TEL_RESULT_OUT_OF_LINE
	bool operator!=(const TelPinCode &other) const;
#endif

private:
	paf::string m_code;
};

class TelPukCode : public TelObject {
public:
	TelPukCode();
	explicit TelPukCode(const paf::string &code);
	virtual ~TelPukCode();
	virtual bool IsValid() const;
#ifdef TEL_RESULT_OUT_OF_LINE
	/* SceTelReg calls it out of line (0x81041498) */
	const paf::string &GetCode() const;
#else
	const paf::string &GetCode() const { return m_code; }
#endif

private:
	paf::string m_code;
};

class TelControlKey : public TelObject {
public:
	TelControlKey();
	explicit TelControlKey(const paf::string &key);
	virtual ~TelControlKey();
	virtual bool IsValid() const;
	const paf::string &GetKey() const { return m_key; }

private:
	paf::string m_key;
};

class TelUnblockPinInfo : public TelObject {
public:
	TelUnblockPinInfo();
	TelUnblockPinInfo(const paf::string &puk, const paf::string &newPin);
	virtual ~TelUnblockPinInfo();
	virtual bool IsValid() const;

	const TelPukCode &GetPuk() const { return m_puk; }
	const TelPinCode &GetNewPin() const { return m_newPin; }

private:
	TelPukCode m_puk;
	TelPinCode m_newPin;
};

class TelCarrierLockKey : public TelControlKey {
public:
	TelCarrierLockKey();
	explicit TelCarrierLockKey(const paf::string &key);
	virtual ~TelCarrierLockKey();
};

/* SMS data models and GSM-7 / carrier SMS helpers (0x813E4C30..0x813E5D3B) */
class TelSmsMessageId : public TelObject {
public:
	TelSmsMessageId();
	explicit TelSmsMessageId(SceUInt64 id);
	TelSmsMessageId(const TelSmsMessageId &src);
#ifdef TEL_RESULT_OUT_OF_LINE
	/* SceTelReg calls the destructor out of line (0x810412AA) */
	virtual ~TelSmsMessageId();
#else
	virtual ~TelSmsMessageId() {}
#endif
	virtual paf::common::SharedPtr<TelObject> Clone() const;
	virtual bool IsValid() const;

	SceUInt64 GetValue() const;
	void SetValue(SceUInt64 id);

private:
	SceUInt64 m_id;
};

class TelSmsAddress : public TelObject {
public:
	TelSmsAddress();
	TelSmsAddress(const TelPhoneNumber &number, const char *alphaLabel);
	virtual ~TelSmsAddress() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const;
	virtual bool IsValid() const;
	virtual bool IsEmpty() const;

	void CopyFrom(const TelPhoneNumber &number, const char *alphaLabel);
	const TelPhoneNumber &GetNumber() const { return m_number; }

private:
	TelPhoneNumber m_number;
};

class TelSmsPeerInfo : public TelObject {
public:
	TelSmsPeerInfo();
	TelSmsPeerInfo(const TelSmsAddress &address, int status, bool unread, int peerFlags,
		       int deliveryResult);
	TelSmsPeerInfo(const TelSmsPeerInfo &src);
	virtual ~TelSmsPeerInfo() {}
	virtual bool IsValid() const;

	int GetStatus() const;
	void SetStatus(const int &status);
	int GetDeliveryResult() const { return m_deliveryResult; }
	void SetDeliveryResult(const int &result);
	const TelSmsAddress &GetAddress() const { return m_address; }
	void SetAddress(const TelSmsAddress &address);
	const TelDateTime &GetTimestamp() const { return m_timestamp; }

private:
	TelSmsAddress m_address;
	int m_status;
	int m_peerFlags;
	bool m_unread;
	TelDateTime m_timestamp;
	int m_deliveryResult;
};

class TelSmsMessage : public TelObject {
public:
	TelSmsMessage();
	TelSmsMessage(const TelSmsMessage &src);
	virtual ~TelSmsMessage() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const;
	virtual bool IsValid() const;

	void SetReceivedData(const TelSmsMessageId &msgId, const TelSmsPeerInfo &peer,
			     const paf::wstring &body, const TelDateTime &historyTime);
	void SetSinglePeer(const TelSmsPeerInfo &peer);
	const TelSmsPeerInfo &GetFirstPeer() const;
	void SetPeers(const paf::vector<TelSmsPeerInfo> &peers);
	const paf::vector<TelSmsPeerInfo> &GetPeers() const;
	void SetBody(const paf::wstring &body);
	const paf::wstring &GetBody() const { return m_body; }
	paf::wstring FormatDisplayBody() const;
	void SetHistoryTime(const TelDateTime &dt);
	void SetDeliverTime(const TelDateTime &dt);
	TelDateTime GetDeliverTime() const;
	const TelDateTime &GetHistoryTime() const { return m_historyTime; }
	bool NeedsUcs2Encoding() const;
	bool IsConcatenated() const;
	void SetConcatenated(bool concat);
	void SetMessageKind(int kind) { m_messageKind = kind; }
	int GetMessageKind() const { return m_messageKind; }
	int GetMessageType() const { return m_messageType; }
	void SetProtocolId(int protocolId) { m_protocolId = protocolId; }
	void SetReferenceNumber(int refNum) { m_referenceNumber = refNum; }
	void SetCodingScheme(int codingScheme) { m_codingScheme = codingScheme; }
	int GetReferenceNumber() const { return m_referenceNumber; }
	void SetMessageId(const TelSmsMessageId &id) { m_messageId = id; }
	const TelSmsMessageId &GetMessageId() const { return m_messageId; }

private:
	int m_messageKind;
	int m_messageType;
	int m_protocolId;
	int m_referenceNumber;
	int m_codingScheme;
	TelSmsMessageId m_messageId;
	TelObjectList<TelSmsPeerInfo> m_peers;
	paf::wstring m_body;
	TelDateTime m_historyTime;
	TelDateTime m_deliverTime;
};

/* Builder / helper for carrier SMS formatting and GSM-7 encoding (0x813E5174..0x813E5CBB) */
enum TelGsm7Language {
	TEL_GSM7_LANG_DEFAULT = 0,
	TEL_GSM7_LANG_SPANISH = 1,
	TEL_GSM7_LANG_PORTUGUESE = 2
};

class TelSmsMessageHelper {
public:
	virtual ~TelSmsMessageHelper();

	static void SplitWString(const paf::wstring &input, paf::vector<paf::wstring> *outTokens,
				 const paf::wstring &delimiter);
	paf::wstring FormatCarrierMessage(const paf::wstring &rawMessage,
					  bool *outIsActivationNotice) const;

	static bool RequiresUcs2(const paf::wstring &text, TelGsm7Language lang);
	static bool RequiresUcs2Default(const paf::wstring &text);
	static SceUInt16 GetGsm7EncodedLength(const paf::wstring &text, TelGsm7Language lang);
	static SceUInt16 EncodeUtf16ToGsm7(const paf::wstring &text, TelGsm7Language lang,
					   SceUInt8 *outSeptets);
	static SceUInt16 DecodeGsm7ToUtf16(const SceUInt8 *septets, SceUInt16 septetCount,
					   int lockingShiftLang, int singleShiftLang,
					   wchar_t *outUtf16);
};

class TelSmsMessageBuilder {
public:
	explicit TelSmsMessageBuilder(TelSmsMessage *target);
	virtual ~TelSmsMessageBuilder();

	void SetDirectionOutgoing(bool outgoing);
	void SetConcatenated(bool concat);
	void SetProtocolId(int protocolId);
	void SetReferenceNumber(int refNum);
	void SetCodingScheme(int codingScheme);
	void MarkComplete();

private:
	TelSmsMessage *m_target;
};

/* Raw SMS PDU container (up to 256 bytes, 0x813E5CBC..0x813E5D3B) */
class TelSmsProtocolDataUnit {
public:
	TelSmsProtocolDataUnit() : m_length(0) {}
	TelSmsProtocolDataUnit(const TelSmsProtocolDataUnit &src);
	inline __attribute__((always_inline)) TelSmsProtocolDataUnit &operator=(const TelSmsProtocolDataUnit &src)
	{
		if (this != &src) {
			m_length = src.m_length;
			sce_paf_memcpy(m_bytes, src.m_bytes, src.m_length);
		}
		return *this;
	}

	TelephonyResult SetBytes(const void *bytes, SceSize length);
	TelephonyResult GetBytes(void *outBuf, SceSize maxLength) const;
	SceSize GetLength() const { return m_length; }
	const SceUInt8 *GetRawData() const { return m_bytes; }

private:
	SceSize m_length;
	SceUInt8 m_bytes[256];
};

/* Utility to find lowest set bit in a 32-bit mask (0x813DBD14) */
int telFindFirstSetBit(SceUInt32 mask);

/* Container for scanned operator list returned by TelBbmcAdapter::GetNetworkScanResult */
class TelNetScanInfoList : public paf::vector<TelNetScanInfo>, public TelObject {
public:
	TelNetScanInfoList() {}
	TelNetScanInfoList(const TelNetScanInfoList &src)
		: paf::vector<TelNetScanInfo>(src)
	{
	}
	TelNetScanInfoList &operator=(const TelNetScanInfoList &src)
	{
		if (this != &src)
			GetEntries() = src.GetEntries();
		return *this;
	}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelNetScanInfoList(*this)));
	}
	virtual bool IsValid() const
	{
		paf::vector<TelNetScanInfo> *items = const_cast<TelNetScanInfoList *>(this);
		for (SceSize i = 0; i < items->size(); ++i) {
			if (!(*items)[i].IsValid())
				return false;
		}
		return true;
	}

	paf::vector<TelNetScanInfo> &GetEntries() { return *this; }
	const paf::vector<TelNetScanInfo> &GetEntries() const { return *this; }
};

/* BBMC runtime temporary attribute store singleton (0x81250584, implemented in attribute/) */
class TelSmsManagerMemoryAttribute;
TelSmsManagerMemoryAttribute *TelSmsManagerMemoryAttributeGetInstance(void);
static inline TelAttributeStore *telGetBbmcAttributeStore(void)
{
	return reinterpret_cast<TelAttributeStore *>(TelSmsManagerMemoryAttributeGetInstance());
}

} /* namespace telephony */

PAF_VECTOR_INLINE_DTOR(telephony::TelCallEndReasonInfo)
PAF_VECTOR_INLINE_DTOR(telephony::TelOperatorProfile)

#ifdef TEL_RESULT_OUT_OF_LINE
/* SceTelReg calls these out of line (0x81046F9C, 0x8104D3D8) */
PAF_VECTOR_NOINLINE_PUSH_BACK(telephony::TelOperatorApnInfo,
			      paf::allocator<telephony::TelOperatorApnInfo>)
PAF_VECTOR_NOINLINE_PUSH_BACK(telephony::TelOperatorProfile,
			      paf::allocator<telephony::TelOperatorProfile>)
#endif

/* every user of an event list calls its push_back and clear out of line */
PAF_VECTOR_NOINLINE_PUSH_BACK(paf::common::SharedPtr<telephony::TelEventInfo>, telephony::TelAllocator<paf::common::SharedPtr<telephony::TelEventInfo> >)
PAF_VECTOR_NOINLINE_CLEAR(paf::common::SharedPtr<telephony::TelEventInfo>, telephony::TelAllocator<paf::common::SharedPtr<telephony::TelEventInfo> >)

#endif /* TELEPHONY_COMMON_H */
