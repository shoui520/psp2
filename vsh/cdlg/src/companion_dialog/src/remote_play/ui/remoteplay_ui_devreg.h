/*
 * SceCompanionDialogPlugin: RemotePlay device registration UI, worker thread,
 * and 33-dot CompanionSpinnerAnimator.
 */
#ifndef COMPANION_REMOTEPLAY_UI_DEVREG_H
#define COMPANION_REMOTEPLAY_UI_DEVREG_H

#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/core/event.h>
#include <widget/core/animlistener.h>
#include <thread/thread.h>
#include "../remoteplay_regist.h"
#include "../../furl_stack.h"

typedef void (*RemotePlayRegistCallback)(SceInt32 result, const RemotePlayRecord *record, const uint8_t *mac);

/* 33-dot bidirectional fade animation controller (24 bytes, 0x18). */
class CompanionSpinnerAnimator {
public:
	CompanionSpinnerAnimator();
	~CompanionSpinnerAnimator();

	void Start(paf::ui::Widget *root);
	bool IsWaitingReverse() const;
	void Stop();

private:
	static void OnTick(void *userData);
	static void OnFadeInComplete(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *widget, void *userData, void *unused);
	static void OnFadeOutComplete(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *widget, void *userData, void *unused);
	static void OnReverseDelayElapsed(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);

	paf::ui::Widget *m_root;
	uint8_t *m_dotStates;
	bool m_paused;
	bool m_active;
	SceInt32 m_curIdx;
	SceInt32 m_direction;
	bool m_waitingReverse;
};

class RemotePlayDeviceRegisterThread : public paf::thread::Thread {
public:
	RemotePlayDeviceRegisterThread(SceUInt32 pin, RemotePlayRegistCallback cb);
	virtual ~RemotePlayDeviceRegisterThread();
	virtual void EntryFunction();

	void RequestAbort();

private:
	SceUInt32 m_pin;
	RemotePlayRegistCallback m_callback;
	RemotePlaySession m_session;
};

class RemotePlayAppBase {
public:
	virtual ~RemotePlayAppBase() {}
	virtual SceInt32 OnLoad(paf::Plugin *plugin) = 0;
	virtual void OnStart(paf::Plugin *plugin) = 0;
	virtual void OnStop(paf::Plugin *plugin) = 0;
	virtual SceInt32 OnUnload(paf::Plugin *plugin) = 0;
};

class RemotePlayApp : public RemotePlayAppBase {
public:
	RemotePlayApp();
	virtual ~RemotePlayApp();

	virtual SceInt32 OnLoad(paf::Plugin *plugin);
	virtual void OnStart(paf::Plugin *plugin);
	virtual void OnStop(paf::Plugin *plugin);
	virtual SceInt32 OnUnload(paf::Plugin *plugin);

	void StartDeviceRegister(RemotePlayRegistCallback cb);
	void AbortDeviceRegister();
	void JoinDeviceRegister();
	void SetPin(SceUInt32 pin) { m_pin = pin; }
	SceUInt32 GetPin() const { return m_pin; }
	paf::Plugin *GetPlugin() const { return m_plugin; }

private:
	static void OnMainThreadTick(void *userData);

	paf::Plugin *m_plugin;
	paf::thread::Mutex m_mutex;
	SceUInt32 m_pin;
	RemotePlayDeviceRegisterThread *m_worker;
};

SceInt32 RemotePlayUiStart(paf::Plugin *plugin);
void RemotePlayUiStop(paf::Plugin *plugin);
SceInt32 RemotePlayUiGetPinState();
SceInt32 RemotePlayUiGetRegistState();
void RemotePlayUiInitPinPage(SceInt32 eventId, paf::ui::Widget *pageWidget);
void RemotePlayUiInitWaitPage(SceInt32 eventId, paf::ui::Widget *pageWidget);
void RemotePlayUiShowErrorDialog(SceInt32 errorCode);
SceInt32 RemotePlayUiSaveRegistration(const char *ps4Mac, const char *ps4RegistKey,
	const char *apSsid, const char *apBssid, const char *apKey, const uint8_t *rpKey);
void RemotePlayDumpFreeMemory(const char *file, SceInt32 line);

#endif /* COMPANION_REMOTEPLAY_UI_DEVREG_H */
