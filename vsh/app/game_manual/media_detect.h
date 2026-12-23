/*
 * SceShellMediaDetectMgr: tells its listeners when a memory card or a game card comes and goes.
 * The application links its own copy, a later form of SceShell's: a callback takes a fourth
 * argument, and the manager can be destroyed.
 */
#ifndef GAME_MANUAL_MEDIA_DETECT_H
#define GAME_MANUAL_MEDIA_DETECT_H

#include <stddef.h>
#include <scetypes.h>
#include <std/list>
#include <std/map>
#include <thread/thread.h>

#define MEDIA_DETECT_IO_ERROR_NUM	5

/* the events; a medium goes through the four of its kind in turn */
enum MediaDetectEvent {
	MEDIA_DETECT_EVENT_UX_INSERTED = 0,
	MEDIA_DETECT_EVENT_UX_MOUNTED = 1,
	MEDIA_DETECT_EVENT_UX_UNMOUNTED = 2,
	MEDIA_DETECT_EVENT_UX_REMOVED = 3,
	MEDIA_DETECT_EVENT_XMC_INSERTED = 4,
	MEDIA_DETECT_EVENT_XMC_MOUNTED = 5,
	MEDIA_DETECT_EVENT_XMC_UNMOUNTED = 6,
	MEDIA_DETECT_EVENT_XMC_REMOVED = 7,
	MEDIA_DETECT_EVENT_CARD_INSERTED = 8,
	MEDIA_DETECT_EVENT_CARD_MOUNTED = 9,
	MEDIA_DETECT_EVENT_CARD_REMOVED = 10,
	MEDIA_DETECT_EVENT_CARD_EJECTED = 11,
	MEDIA_DETECT_EVENT_IO_ERROR0 = 12,
	MEDIA_DETECT_EVENT_IO_ERROR1 = 13,
	MEDIA_DETECT_EVENT_IO_ERROR2 = 14,
	MEDIA_DETECT_EVENT_IO_ERROR3 = 15,
	MEDIA_DETECT_EVENT_IO_ERROR4 = 16
};

typedef void (*MediaDetectCallback)(int event, void *arg, int reserved, void *userdata);

class MediaDetectListener {
public:
	MediaDetectListener(MediaDetectCallback callback, void *userdata)
		: m_callback(callback), m_userdata(userdata), m_removed(false)
	{
	}
	virtual ~MediaDetectListener()
	{
	}
	virtual int Invoke(int event, void *arg, int reserved)
	{
		m_callback(event, arg, reserved, m_userdata);
		return 0;
	}

	MediaDetectCallback m_callback;
	void *m_userdata;
	/* unregistered while the events were being told */
	bool m_removed;
};

/* the listeners of an event */
class MediaDetectListenerList {
public:
	MediaDetectListenerList() : m_dispatching(false)
	{
	}
	virtual ~MediaDetectListenerList()
	{
		while (m_list.size() != 0) {
			paf::list<MediaDetectListener *>::iterator it = m_list.begin();

			delete *it;
			m_list.erase(it);
		}
	}

	/* added unless it is in the list */
	inline void Add(MediaDetectListener *listener)
	{
		for (paf::list<MediaDetectListener *>::iterator it = m_list.begin(); it != m_list.end();
		     ++it) {
			if (*it == listener) {
				if (listener != NULL)
					return;
				break;
			}
		}
		m_list.push_back(listener);
	}

	inline MediaDetectListener *Find(MediaDetectCallback callback, void *userdata)
	{
		for (paf::list<MediaDetectListener *>::iterator it = m_list.begin(); it != m_list.end();
		     ++it) {
			if ((*it)->m_callback == callback && (*it)->m_userdata == userdata)
				return *it;
		}
		return NULL;
	}

	/* deleted, or marked to be where the events are being told: -1 when it is not in the list */
	inline int Remove(MediaDetectListener *listener)
	{
		for (paf::list<MediaDetectListener *>::iterator it = m_list.begin(); it != m_list.end();
		     ++it) {
			if (*it == listener) {
				if (m_dispatching) {
					listener->m_removed = true;
				} else {
					m_list.erase(it);
					delete listener;
				}
				return 0;
			}
		}
		return -1;
	}

	paf::list<MediaDetectListener *> m_list;
	bool m_dispatching;
};

class MediaDetectListenerMap {
public:
	virtual ~MediaDetectListenerMap()
	{
		while (m_map.size() != 0) {
			paf::map<int, MediaDetectListenerList *>::iterator it = m_map.begin();

			delete it->second;
			m_map.erase(it);
		}
	}

	paf::map<int, MediaDetectListenerList *> m_map;
};

class MediaDetectMgr : public MediaDetectListenerMap {
public:
	MediaDetectMgr(bool checkMediaSwitch);
	virtual ~MediaDetectMgr();

	int DispatchEvent(int event, void *arg, MediaDetectCallback callback, void *userdata);
	int RegisterCallback(int event, MediaDetectCallback callback, void *userdata);
	int UnregisterCallback(int event, MediaDetectCallback callback, void *userdata);
	int HandleEvent(SceUID eventId, int bits);

	static int EventCallback(int notifyId, int notifyCount, int notifyArg, void *userdata);

	paf::thread::Mutex m_mutex;
	SceUID m_uxMountCallback;
	SceUID m_cardMountCallback;
	SceUID m_ioErrorCallback;
	SceUID m_uxMountEvent;
	SceUID m_cardMountEvent;
	SceUID m_ioErrorEvent[MEDIA_DETECT_IO_ERROR_NUM];
	/* there is storage in the console, and ux0: is on it */
	bool m_hasInternalStorage;
	bool m_useInternalStorage;
	int m_uxState;
	int m_xmcState;
	int m_cardState;
	SceUInt32 m_ioErrorInfo[7];
	/* the events not told */
	SceUInt32 m_eventMask;
};

int MediaDetectCreate(bool checkMediaSwitch);
int MediaDetectDestroy();
MediaDetectMgr *MediaDetectGetInstance();

#endif
