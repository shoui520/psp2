#ifndef SCE_SECOND_SCREEN_H
#define SCE_SECOND_SCREEN_H

#include <scetypes.h>

namespace paf { class Plugin; namespace graph { class SurfacePool; } }

class SecondScreenSurfacePool {
public:
	SecondScreenSurfacePool();
	~SecondScreenSurfacePool();
	paf::graph::SurfacePool *Initialize();
	void Terminate();
	paf::graph::SurfacePool *GetSurfacePool() const;

private:
	void *m_memory;
	paf::graph::SurfacePool *m_pool;
};

class SecondScreen {
public:
	enum State {
		Idle, Initializing, Loading, Active, Closing, Unloading, Finished
	};

	virtual ~SecondScreen();
	static void OnWebUIUnload(void *userdata);
	static void OnUnload(void *userdata);
	static void OnStop(paf::Plugin *plugin);
	static void OnExit(paf::Plugin *plugin);
	void SetAddress(const unsigned char *address, unsigned short port);
	paf::graph::SurfacePool *GetSurfacePool() const;
	bool IsAbortRequested() const;

	SecondScreenSurfacePool m_surfacePool;
	State m_state;
	SceUID m_companionModule;
	class CompanionManager *m_companion;
	struct {
		unsigned char address[4];
		unsigned short port;
		unsigned short reserved;
	} m_peer;
	bool m_abortRequested;
};

extern SecondScreen *g_secondScreen;

#endif
