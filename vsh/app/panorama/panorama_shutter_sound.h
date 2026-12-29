/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): camera shutter sound playback job.
 */
#ifndef PANORAMA_SHUTTER_SOUND_H
#define PANORAMA_SHUTTER_SOUND_H

#include <common/job_slots.h>
#include <plugin.h>
#include <thread/thread.h>

class PanoramaShutterSoundJob : public paf::common::SlotJobItem {
public:
	PanoramaShutterSoundJob(paf::Plugin *plugin)
		: paf::common::SlotJobItem("ScePanoramaShutterSoundJobItem", NULL),
		  m_plugin(plugin),
		  m_mutex("SceShutterSoundJob", 0),
		  m_cond(m_mutex, "SceShutterSoundJob", 0)
	{
	}
	virtual ~PanoramaShutterSoundJob();

	virtual int Run();
	virtual void Finish(int result);

	static bool CancelCheck(void *userdata);

private:
	paf::Plugin *m_plugin;
	paf::thread::Mutex m_mutex;
	paf::thread::Cond m_cond;
};

#endif /* PANORAMA_SHUTTER_SOUND_H */
