#include <kernel.h>
#include <std/string.h>
#include "media_detect.h"

extern "C" {
int vshIoUmount(int id, int force, SceUInt32 reservedLow, SceUInt32 reservedHigh);
SceUID vshIoCreateMountEvent(int id, int events);
int vshIoDeleteMountEvent(SceUID eventId);
SceUID vshIoCreateErrorEvent(int id, int events, void *info);
int vshIoDeleteErrorEvent(SceUID eventId);
int vshPowerRequestColdReset(void);
int sceKernelPowerUnlock(int type);
int sceKernelPowerTick(int type);
int sceKernelRegisterCallbackToEvent(SceUID eventId, SceUID callbackId);
int sceKernelUnregisterCallbackFromEvent(SceUID eventId, SceUID callbackId);
int vshSblSsGetNvsData(int index, void *data, SceSize size);
int vshSblSsSetNvsData(int index, const void *data, SceSize size);
}

using namespace paf;

#define MEDIA_DETECT_ERROR_NOT_CREATED	((int)0x80AF0001)
#define MEDIA_DETECT_ERROR_EXISTS	((int)0x80AF0020)
#define MEDIA_DETECT_ERROR_NO_MEMORY	((int)0x80AF0022)

#define MOUNT_ID_UX0			0x800
#define MOUNT_ID_GRO0			0x900
#define MOUNT_ID_INTERNAL		0xE00

#define MOUNT_EVENT_MOUNTED		0x001
#define MOUNT_EVENT_INSERTED		0x100
#define MOUNT_EVENT_REMOVED		0x200

/* the NVS byte whose bit 0 keeps ux0: on the memory card */
#define NVS_INDEX_STORAGE		5
#define NVS_STORAGE_CARD		1

static MediaDetectMgr *s_mediaDetectMgr = NULL;

/* where ux0: is, switched and the console restarted when the memory card came or went */
MediaDetectMgr::MediaDetectMgr(bool checkMediaSwitch)
	: m_mutex("SceShellMediaDetectMgr", 0), m_uxMountCallback(-1), m_cardMountCallback(-1),
	  m_ioErrorCallback(-1), m_uxMountEvent(-1), m_cardMountEvent(-1),
	  m_hasInternalStorage(false), m_useInternalStorage(false), m_uxState(-1), m_xmcState(-1),
	  m_cardState(-1), m_eventMask(0)
{
	m_ioErrorEvent[0] = -1;
	m_ioErrorEvent[1] = -1;
	m_ioErrorEvent[2] = -1;
	m_ioErrorEvent[3] = -1;
	m_ioErrorEvent[4] = -1;
	m_ioErrorInfo[0] = 0;
	m_ioErrorInfo[1] = 0;
	m_ioErrorInfo[2] = 0;
	m_ioErrorInfo[3] = 0;
	m_ioErrorInfo[4] = 0;
	m_ioErrorInfo[5] = 0;
	m_ioErrorInfo[6] = 0;

	char device[] = "xmc-lp-act-entire";
	if (sceIoDevctl("sdstor0:", 3, device, sizeof(device), NULL, 0) == 0) {
		SceUID fd = sceIoOpen("sdstor0:int-lp-ign-userext", 1, 0);

		if (fd >= 0) {
			SceUInt8 nvs;

			sceIoClose(fd);
			m_hasInternalStorage = true;
			if (vshSblSsGetNvsData(NVS_INDEX_STORAGE, &nvs, sizeof(nvs)) == 0) {
				m_useInternalStorage = (nvs & NVS_STORAGE_CARD) == 0;
				if (checkMediaSwitch) {
					fd = sceIoOpen("sdstor0:xmc-lp-ign-entire", 1, 0);
					if (fd >= 0)
						sceIoClose(fd);
					if ((m_useInternalStorage && fd >= 0) ||
					    (!m_useInternalStorage && fd < 0)) {
						if (m_useInternalStorage) {
							vshIoUmount(MOUNT_ID_UX0, 1, 0, 0);
							nvs |= NVS_STORAGE_CARD;
						} else {
							nvs &= ~NVS_STORAGE_CARD;
						}
						if (vshSblSsSetNvsData(NVS_INDEX_STORAGE, &nvs,
								       sizeof(nvs)) == 0) {
							vshPowerRequestColdReset();
							sceKernelPowerUnlock(0);
							for (;;)
								thread::Sleep(100);
						}
					}
				}
			}
		}
	}

	m_uxMountCallback = sceKernelCreateCallback("SceShellMediaDetectMgrUxMount", 0,
						    EventCallback, this);
	if (m_uxMountCallback >= 0) {
		m_uxMountEvent = vshIoCreateMountEvent(
			m_useInternalStorage ? MOUNT_ID_INTERNAL : MOUNT_ID_UX0,
			MOUNT_EVENT_INSERTED | MOUNT_EVENT_REMOVED);
		if (m_uxMountEvent >= 0 &&
		    sceKernelRegisterCallbackToEvent(m_uxMountEvent, m_uxMountCallback) == 0) {
			SceIoStat stat;

			if (sceIoGetstat("ux0:", &stat) == 0) {
				m_uxState = MEDIA_DETECT_EVENT_UX_MOUNTED;
				if (!m_useInternalStorage)
					m_xmcState = MEDIA_DETECT_EVENT_XMC_MOUNTED;
			}
		}
	}

	m_cardMountCallback = sceKernelCreateCallback("SceShellMediaDetectMgrGroMount", 0,
						      EventCallback, this);
	if (m_cardMountCallback >= 0) {
		m_cardMountEvent = vshIoCreateMountEvent(
			MOUNT_ID_GRO0,
			MOUNT_EVENT_INSERTED | MOUNT_EVENT_REMOVED | MOUNT_EVENT_MOUNTED);
		if (m_cardMountEvent >= 0 &&
		    sceKernelRegisterCallbackToEvent(m_cardMountEvent, m_cardMountCallback) == 0) {
			SceIoStat stat;

			if (sceIoGetstat("gro0:", &stat) == 0)
				m_cardState = MEDIA_DETECT_EVENT_CARD_MOUNTED;
		}
	}

	m_ioErrorCallback = sceKernelCreateCallback("SceShellMediaDetectMgrIoError", 0,
						    EventCallback, this);
	if (m_ioErrorCallback >= 0) {
		m_ioErrorEvent[0] = vshIoCreateErrorEvent(0x200, 1, m_ioErrorInfo);
		if (m_ioErrorEvent[0] >= 0)
			sceKernelRegisterCallbackToEvent(m_ioErrorEvent[0], m_ioErrorCallback);
		m_ioErrorEvent[1] = vshIoCreateErrorEvent(0x300, 1, m_ioErrorInfo);
		if (m_ioErrorEvent[1] >= 0)
			sceKernelRegisterCallbackToEvent(m_ioErrorEvent[1], m_ioErrorCallback);
		m_ioErrorEvent[2] = vshIoCreateErrorEvent(0x400, 1, m_ioErrorInfo);
		if (m_ioErrorEvent[2] >= 0)
			sceKernelRegisterCallbackToEvent(m_ioErrorEvent[2], m_ioErrorCallback);
		m_ioErrorEvent[3] = vshIoCreateErrorEvent(0x600, 1, m_ioErrorInfo);
		if (m_ioErrorEvent[3] >= 0)
			sceKernelRegisterCallbackToEvent(m_ioErrorEvent[3], m_ioErrorCallback);
		m_ioErrorEvent[4] = vshIoCreateErrorEvent(0x800, 1, m_ioErrorInfo);
		if (m_ioErrorEvent[4] >= 0)
			sceKernelRegisterCallbackToEvent(m_ioErrorEvent[4], m_ioErrorCallback);
	}
}

int MediaDetectCreate(bool checkMediaSwitch)
{
	if (s_mediaDetectMgr != NULL)
		return MEDIA_DETECT_ERROR_EXISTS;
	s_mediaDetectMgr = new MediaDetectMgr(checkMediaSwitch);
	if (s_mediaDetectMgr == NULL)
		return MEDIA_DETECT_ERROR_NO_MEMORY;
	return 0;
}

int MediaDetectDestroy()
{
	if (s_mediaDetectMgr == NULL)
		return MEDIA_DETECT_ERROR_NOT_CREATED;
	delete s_mediaDetectMgr;
	s_mediaDetectMgr = NULL;
	return 0;
}

MediaDetectMgr *MediaDetectGetInstance()
{
	return s_mediaDetectMgr;
}

MediaDetectMgr::~MediaDetectMgr()
{
	if (m_ioErrorCallback >= 0) {
		if (m_ioErrorEvent[4] >= 0) {
			sceKernelUnregisterCallbackFromEvent(m_ioErrorEvent[4], m_ioErrorCallback);
			vshIoDeleteErrorEvent(m_ioErrorEvent[4]);
		}
		if (m_ioErrorEvent[3] >= 0) {
			sceKernelUnregisterCallbackFromEvent(m_ioErrorEvent[3], m_ioErrorCallback);
			vshIoDeleteErrorEvent(m_ioErrorEvent[3]);
		}
		if (m_ioErrorEvent[2] >= 0) {
			sceKernelUnregisterCallbackFromEvent(m_ioErrorEvent[2], m_ioErrorCallback);
			vshIoDeleteErrorEvent(m_ioErrorEvent[2]);
		}
		if (m_ioErrorEvent[1] >= 0) {
			sceKernelUnregisterCallbackFromEvent(m_ioErrorEvent[1], m_ioErrorCallback);
			vshIoDeleteErrorEvent(m_ioErrorEvent[1]);
		}
		if (m_ioErrorEvent[0] >= 0) {
			sceKernelUnregisterCallbackFromEvent(m_ioErrorEvent[0], m_ioErrorCallback);
			vshIoDeleteErrorEvent(m_ioErrorEvent[0]);
		}
		sceKernelDeleteCallback(m_ioErrorCallback);
	}
	if (m_cardMountCallback >= 0) {
		if (m_cardMountEvent >= 0) {
			sceKernelUnregisterCallbackFromEvent(m_cardMountEvent, m_cardMountCallback);
			vshIoDeleteMountEvent(m_cardMountEvent);
		}
		sceKernelDeleteCallback(m_cardMountCallback);
	}
	if (m_uxMountCallback >= 0) {
		if (m_uxMountEvent >= 0) {
			sceKernelUnregisterCallbackFromEvent(m_uxMountEvent, m_uxMountCallback);
			vshIoDeleteMountEvent(m_uxMountEvent);
		}
		sceKernelDeleteCallback(m_uxMountCallback);
	}
}

/* the event told to the callback given, else to its listeners */
int MediaDetectMgr::DispatchEvent(int event, void *arg, MediaDetectCallback callback, void *userdata)
{
	if ((m_eventMask & (1 << event)) != 0)
		return 0;
	if (callback != NULL) {
		callback(event, arg, 0, userdata);
		return 0;
	}

	map<int, MediaDetectListenerList *>::iterator found = m_map.find(event);
	if (found == m_map.end())
		return 0;

	int type = found->first;
	MediaDetectListenerList *listeners = found->second;
	list<MediaDetectListener *>::iterator it = listeners->m_list.begin();

	listeners->m_dispatching = true;
	for (; it != listeners->m_list.end(); ++it) {
		if (*it != NULL)
			(*it)->Invoke(type, arg, 0);
	}
	listeners->m_dispatching = false;

	for (it = listeners->m_list.begin(); it != listeners->m_list.end();) {
		if (*it != NULL) {
			if (!(*it)->m_removed) {
				++it;
				continue;
			}
			delete *it;
		}
		it = listeners->m_list.erase(it);
	}
	return 0;
}

/* a medium already in the state is told of at once */
int MediaDetectMgr::RegisterCallback(int event, MediaDetectCallback callback, void *userdata)
{
	int ret = 0;

	m_mutex.Lock();
	MediaDetectListener *listener = new MediaDetectListener(callback, userdata);
	map<int, MediaDetectListenerList *>::iterator found = m_map.find(event);
	if (found != m_map.end()) {
		MediaDetectListenerList *listeners = found->second;

		if (listeners != NULL)
			listeners->Add(listener);
	} else {
		MediaDetectListenerList *listeners = new MediaDetectListenerList();

		listeners->Add(listener);
		m_map.insert(pair<int, MediaDetectListenerList *>(event, listeners));
	}

	if (callback != NULL) {
		switch (event) {
		case MEDIA_DETECT_EVENT_UX_INSERTED:
			if (m_uxState == MEDIA_DETECT_EVENT_UX_INSERTED)
				DispatchEvent(MEDIA_DETECT_EVENT_UX_INSERTED, NULL, callback, userdata);
			break;
		case MEDIA_DETECT_EVENT_XMC_INSERTED:
			if (m_xmcState == MEDIA_DETECT_EVENT_XMC_INSERTED)
				DispatchEvent(MEDIA_DETECT_EVENT_XMC_INSERTED, NULL, callback, userdata);
			break;
		case MEDIA_DETECT_EVENT_CARD_MOUNTED:
			if (m_cardState == MEDIA_DETECT_EVENT_CARD_MOUNTED)
				DispatchEvent(MEDIA_DETECT_EVENT_CARD_MOUNTED, NULL, callback, userdata);
			break;
		}
	}
	m_mutex.Unlock();
	return ret;
}

int MediaDetectMgr::UnregisterCallback(int event, MediaDetectCallback callback, void *userdata)
{
	int ret = 0;

	m_mutex.Lock();
	map<int, MediaDetectListenerList *>::iterator found = m_map.find(event);
	if (found == m_map.end() || found->second == NULL)
		ret = -1;
	else
		ret = found->second->Remove(found->second->Find(callback, userdata));
	m_mutex.Unlock();
	return ret;
}

int MediaDetectMgr::HandleEvent(SceUID eventId, int bits)
{
	m_mutex.Lock();
	if (eventId == m_uxMountEvent) {
		int inserted = bits & MOUNT_EVENT_INSERTED;
		int removed = bits & MOUNT_EVENT_REMOVED;

		if (!m_useInternalStorage) {
			if (inserted) {
				sceKernelPowerTick(0);
				switch (m_uxState) {
				case MEDIA_DETECT_EVENT_UX_MOUNTED:
					DispatchEvent(MEDIA_DETECT_EVENT_UX_UNMOUNTED, NULL, NULL, NULL);
				case MEDIA_DETECT_EVENT_UX_INSERTED:
				case MEDIA_DETECT_EVENT_UX_UNMOUNTED:
					DispatchEvent(MEDIA_DETECT_EVENT_UX_REMOVED, NULL, NULL, NULL);
					break;
				}
				DispatchEvent(MEDIA_DETECT_EVENT_UX_INSERTED, NULL, NULL, NULL);
				m_uxState = MEDIA_DETECT_EVENT_UX_INSERTED;
			}
			if (removed) {
				sceKernelPowerTick(0);
				switch (m_uxState) {
				case MEDIA_DETECT_EVENT_UX_MOUNTED:
					DispatchEvent(MEDIA_DETECT_EVENT_UX_UNMOUNTED, NULL, NULL, NULL);
					break;
				case MEDIA_DETECT_EVENT_UX_REMOVED:
					DispatchEvent(MEDIA_DETECT_EVENT_UX_INSERTED, NULL, NULL, NULL);
					break;
				}
				DispatchEvent(MEDIA_DETECT_EVENT_UX_REMOVED, NULL, NULL, NULL);
				m_uxState = MEDIA_DETECT_EVENT_UX_REMOVED;
			}
		}
		if (inserted) {
			sceKernelPowerTick(0);
			switch (m_xmcState) {
			case MEDIA_DETECT_EVENT_XMC_MOUNTED:
				DispatchEvent(MEDIA_DETECT_EVENT_XMC_UNMOUNTED, NULL, NULL, NULL);
			case MEDIA_DETECT_EVENT_XMC_INSERTED:
			case MEDIA_DETECT_EVENT_XMC_UNMOUNTED:
				DispatchEvent(MEDIA_DETECT_EVENT_XMC_REMOVED, NULL, NULL, NULL);
				break;
			}
			DispatchEvent(MEDIA_DETECT_EVENT_XMC_INSERTED, NULL, NULL, NULL);
			m_xmcState = MEDIA_DETECT_EVENT_XMC_INSERTED;
		}
		if (removed) {
			sceKernelPowerTick(0);
			switch (m_xmcState) {
			case MEDIA_DETECT_EVENT_XMC_MOUNTED:
				DispatchEvent(MEDIA_DETECT_EVENT_XMC_UNMOUNTED, NULL, NULL, NULL);
				break;
			case MEDIA_DETECT_EVENT_XMC_REMOVED:
				DispatchEvent(MEDIA_DETECT_EVENT_XMC_INSERTED, NULL, NULL, NULL);
				break;
			}
			DispatchEvent(MEDIA_DETECT_EVENT_XMC_REMOVED, NULL, NULL, NULL);
			m_xmcState = MEDIA_DETECT_EVENT_XMC_REMOVED;
		}
	} else if (eventId == m_cardMountEvent) {
		int removed = bits & MOUNT_EVENT_REMOVED;

		if (bits & MOUNT_EVENT_INSERTED) {
			sceKernelPowerTick(0);
			switch (m_cardState) {
			case MEDIA_DETECT_EVENT_CARD_MOUNTED:
				DispatchEvent(MEDIA_DETECT_EVENT_CARD_REMOVED, NULL, NULL, NULL);
			case MEDIA_DETECT_EVENT_CARD_INSERTED:
			case MEDIA_DETECT_EVENT_CARD_REMOVED:
				DispatchEvent(MEDIA_DETECT_EVENT_CARD_EJECTED, NULL, NULL, NULL);
				break;
			}
			DispatchEvent(MEDIA_DETECT_EVENT_CARD_INSERTED, NULL, NULL, NULL);
			m_cardState = MEDIA_DETECT_EVENT_CARD_INSERTED;
		}
		if (bits & MOUNT_EVENT_MOUNTED) {
			switch (m_cardState) {
			case MEDIA_DETECT_EVENT_CARD_MOUNTED:
				DispatchEvent(MEDIA_DETECT_EVENT_CARD_REMOVED, NULL, NULL, NULL);
			case MEDIA_DETECT_EVENT_CARD_REMOVED:
				DispatchEvent(MEDIA_DETECT_EVENT_CARD_EJECTED, NULL, NULL, NULL);
			default:
				DispatchEvent(MEDIA_DETECT_EVENT_CARD_INSERTED, NULL, NULL, NULL);
			case MEDIA_DETECT_EVENT_CARD_INSERTED:
				break;
			}
			DispatchEvent(MEDIA_DETECT_EVENT_CARD_MOUNTED, NULL, NULL, NULL);
			m_cardState = MEDIA_DETECT_EVENT_CARD_MOUNTED;
		}
		if (removed) {
			sceKernelPowerTick(0);
			switch (m_cardState) {
			case MEDIA_DETECT_EVENT_CARD_MOUNTED:
				DispatchEvent(MEDIA_DETECT_EVENT_CARD_REMOVED, NULL, NULL, NULL);
				break;
			case MEDIA_DETECT_EVENT_CARD_EJECTED:
				DispatchEvent(MEDIA_DETECT_EVENT_CARD_INSERTED, NULL, NULL, NULL);
				break;
			}
			DispatchEvent(MEDIA_DETECT_EVENT_CARD_EJECTED, NULL, NULL, NULL);
			m_cardState = MEDIA_DETECT_EVENT_CARD_EJECTED;
		}
	} else if (eventId == m_ioErrorEvent[0]) {
		SceUInt32 error = m_ioErrorInfo[1];

		DispatchEvent(MEDIA_DETECT_EVENT_IO_ERROR0, &error, NULL, NULL);
	} else if (eventId == m_ioErrorEvent[1]) {
		SceUInt32 error = m_ioErrorInfo[1];

		DispatchEvent(MEDIA_DETECT_EVENT_IO_ERROR1, &error, NULL, NULL);
	} else if (eventId == m_ioErrorEvent[2]) {
		SceUInt32 error = m_ioErrorInfo[1];

		DispatchEvent(MEDIA_DETECT_EVENT_IO_ERROR2, &error, NULL, NULL);
	} else if (eventId == m_ioErrorEvent[3]) {
		SceUInt32 error = m_ioErrorInfo[1];

		DispatchEvent(MEDIA_DETECT_EVENT_IO_ERROR3, &error, NULL, NULL);
	} else if (eventId == m_ioErrorEvent[4]) {
		SceUInt32 error = m_ioErrorInfo[1];

		DispatchEvent(MEDIA_DETECT_EVENT_IO_ERROR4, &error, NULL, NULL);
	}
	m_mutex.Unlock();
	return 0;
}

int MediaDetectMgr::EventCallback(int notifyId, int notifyCount, int notifyArg, void *userdata)
{
	return static_cast<MediaDetectMgr *>(userdata)->HandleEvent(notifyId, notifyArg);
}
