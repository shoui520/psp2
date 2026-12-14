/*
 * SceGameCardInstallerPlugin: the list of the card's applications. Its cell source gives one cell
 * for each application under a directory, and a visualizer factory builds each cell's item.
 */
#ifndef GAMECARD_INSTALLER_APPDATA_DIRNAME_H
#define GAMECARD_INSTALLER_APPDATA_DIRNAME_H

#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <math/using_vectormath/v4.h>
#include <timer/timer.h>
#include <plugin.h>
#include <widget/w_file_list.h>
#include "../../shell/src/filelist/filelist_internal.h"
#include "gamecard_installer_plugin.h"

/* what builds a cell's visualizer */
class AppdataDirnameVisualizerFactory {
public:
	/* the visualizer of the application `entry` of the directory, its item under parent */
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, const paf::string &dir, const paf::string &name,
		SceInt32 index) = 0;
	virtual paf::math::v4 GetVisualSize() = 0;
	virtual ~AppdataDirnameVisualizerFactory()
	{
	}
};

/* an application's item: its icon and title, read from the card by two jobs */
class AppdataDirnameItemVisualizer : public filelist::BasicVisualizer {
public:
	/* called once the item's jobs are through */
	typedef void (*LoadedCallback)(AppdataDirnameItemVisualizer *visualizer, void *arg);

	/* what the first job read of the application */
	struct AppInfo {
		char title[0x80];
		SceUInt8 installed;	/* nonzero: the system knows the application already */
		SceInt32 index;
	};

	enum {
		SLOT_APP_INFO = 0,
		SLOT_ICON = 1
	};

	AppdataDirnameItemVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
				     paf::job::JobQueue *jobQueue, const paf::IDParam &templateId,
				     const paf::IDParam &itemId, const paf::string &dir,
				     const paf::string &name, SceInt32 index, SceInt32 language,
				     LoadedCallback callback, void *callbackArg);
	virtual ~AppdataDirnameItemVisualizer()
	{
	}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Stop();
	/* the item's button given the title, and enabled unless the application is installed */
	virtual void SetTitle(const char *title);
	/* the item's icon shown: the application's, or the default one */
	virtual void SetIcon();

	SceInt32 GetIcon(paf::intrusive_ptr<paf::graph::Surface> *icon);
	void OnJobDone(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> item);

	static void OnSlotRemoved(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> item,
				  void *userdata);

	paf::math::v2 m_buttonSize;			/* +0x30 */
	paf::intrusive_ptr<paf::graph::Surface> m_icon;	/* +0x38 */
	paf::string m_path;				/* +0x3C: the application's directory */
	paf::string m_name;				/* +0x48: its title ID */
	paf::string m_reserved;				/* +0x54: never set */
	LoadedCallback m_callback;			/* +0x60 */
	void *m_callbackArg;				/* +0x64 */
	paf::common::JobSlots m_slots;			/* +0x68 */
	paf::job::JobQueue *m_jobQueue;			/* +0x80 */
	AppInfo m_info;					/* +0x84 */
};

/* what the factory makes its visualizers with */
struct AppdataDirnameVisualizerParam {
	/* called with each visualizer made */
	typedef void (*CreatedCallback)(AppdataDirnameItemVisualizer *visualizer, void *arg);

	AppdataDirnameVisualizerParam(paf::Plugin *plugin, paf::job::JobQueue *jobQueue,
				      CreatedCallback created, void *createdArg,
				      AppdataDirnameItemVisualizer::LoadedCallback loaded,
				      void *loadedArg);

	paf::Plugin *plugin;				/* +0x00 */
	paf::IDParam templateId;			/* +0x04 */
	paf::IDParam itemId;				/* +0x14 */
	paf::math::v4 size;				/* +0x28 */
	SceInt32 reserved;				/* +0x38 */
	CreatedCallback created;			/* +0x3C */
	AppdataDirnameItemVisualizer::LoadedCallback loaded;	/* +0x40 */
	paf::job::JobQueue *jobQueue;			/* +0x44 */
	void *createdArg;				/* +0x48 */
	void *loadedArg;				/* +0x4C */
};

class AppdataDirnameItemVisualizerFactory : public AppdataDirnameVisualizerFactory {
public:
	AppdataDirnameItemVisualizerFactory(const AppdataDirnameVisualizerParam &param);
	virtual ~AppdataDirnameItemVisualizerFactory()
	{
	}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, const paf::string &dir, const paf::string &name,
		SceInt32 index);
	virtual paf::math::v4 GetVisualSize();

	AppdataDirnameVisualizerParam m_param;		/* +0x08 */
	SceInt32 m_language;				/* +0x58 */
};

class AppdataDirnameCellSource : public paf::ui::filelist::CellSource {
public:
	/* called once the applications are listed, with the query's result and their number */
	typedef void (*QueryCallback)(SceInt32 result, SceUInt32 count, void *arg);

	AppdataDirnameCellSource(paf::common::SharedPtr<AppdataDirnameVisualizerFactory> factory,
				 const paf::string &dir, const paf::vector<GameCardAppEntry> &apps);
	virtual ~AppdataDirnameCellSource();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual bool IsDirty();
	virtual void Update(paf::ui::filelist::CellListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param);
	virtual paf::math::v4 GetVisualSize();
	virtual void Stop();

	static const char *TypeName();

	/* the applications listed again, on the file list's job queue (0x81005FD8) */
	void Query();

	static void OnQueryRemoved(uint32_t index, paf::common::SharedPtr<paf::job::JobItem> item,
				   void *userdata);

	paf::common::SharedPtr<AppdataDirnameVisualizerFactory> m_factory;	/* +0x08 */
	paf::string m_dir;				/* +0x10 */
	paf::string m_name;				/* +0x1C: never set */
	bool m_dirty;					/* +0x28 */
	paf::vector<GameCardAppEntry> m_unused;		/* +0x2C */
	paf::vector<GameCardAppEntry> m_entries;	/* +0x3C: the cells */
	paf::vector<GameCardAppEntry> m_pending;	/* +0x4C: what the last query gave */
	paf::common::JobSlots m_slots;			/* +0x5C */
	QueryCallback m_callback;			/* +0x74 */
	void *m_callbackArg;				/* +0x78 */
	paf::vector<GameCardAppEntry> m_apps;		/* +0x7C: the card's applications */
};

#endif
