/*
 * paf::Framework: the one instance that owns the widget environment, the
 * heaps, the plugins and the main loop.
 */
#ifndef PAF_FRAMEWORK_H
#define PAF_FRAMEWORK_H

#include <stdint.h>
#include <scetypes.h>
#include <std/vector>
#include <plugin.h>
#include <thread/thread.h>
#include <allocator/heap_allocator.h>
#include <widget/core/environment.h>
#include <src/paf_types.h>

namespace paf {
class Framework;
class IDParam;
namespace ui {
class Widget;
}
}

/* Exports with no name found for their NIDs. */
extern "C" {
/* runs the frames until the framework may end; nested, it goes on from the step it was called in */
int32_t ScePafToplevel_1EEFAECD(paf::Framework *framework, bool **done);
/* plays a sound through the framework's Output for the widgets (the Environment's callback) */
#ifdef PAF_BUILD_2014
int32_t ScePafToplevel_85EF6EC0(const char *buffer1, uint32_t size1, const char *buffer2,
				uint32_t size2, int32_t samplerate, bool ignore_init, void *data);
#else
int32_t ScePafToplevel_85EF6EC0(const char *buffer1, uint32_t size1, const char *buffer2,
				uint32_t size2, int32_t samplerate, float vol, bool ignore_init,
				void *data);
#endif
/* makes a widget from the common resource (the Environment's callback) */
paf::ui::Widget *ScePafToplevel_E37EC9D8(paf::ui::Widget *parent, const char *type,
					 const paf::IDParam &id, const paf::IDParam &style,
					 void *data);
/* reads the system parameters SystemParam keeps again; true when they changed */
bool ScePafToplevel_072EE507(void);
/* loads the effects whose bits are set, from dir or vs0:data/effects */
int32_t ScePafToplevel_397DD062(paf::Framework *framework, const char *dir, uint32_t effects);
/* the common resource's unload callback: frees its surface pool */
void ScePafToplevel_C9C02705(void *userdata);
/* a sound of the common resource; -1 without one */
int32_t ScePafToplevel_95CF05AC(paf::Framework *framework, const paf::IDParam &id,
				const char **buffer1, uint32_t *size1, const char **buffer2,
				uint32_t *size2, int32_t *samplerate, uint32_t *type);
/* a sound parameter of the common resource's; -1 without one */
int32_t ScePafToplevel_C04E8309(paf::Framework *framework, const paf::IDParam &id,
				paf::ui::WidgetSoundParam::Sound **sounds, uint32_t *num);
/* the Locale for a system language */
int32_t ScePafToplevel_1AEDE4E0(int32_t language);
/* true for 1 only */
bool ScePafToplevel_CFF44F67(uint32_t value);
}

namespace paf {

namespace graph {
class SurfacePool;
}

namespace sound {
class Output;
}

namespace ui {
class Resolution;
class Screen;
}

class Framework {
public:
	typedef void (*LoadCRFinishCallback)();
	typedef void (*UnloadCRFinishCallback)();
	typedef void (*ShutdownCallback)(void *data);

	/* how the framework shares the display */
	enum Mode {
		Mode_Normal = 0,
		Mode_Shell = 1,
		Mode_Application = 2,
		Mode_ApplicationB = 3,
		Mode_ApplicationC = 4,
		Mode_CommonDialog = 5
	};

	/* m_option bits */
	enum Option {
		Option_OneFrameMode = 1,
		Option_DisableInternalCallbackChecks = 2,
		Option_4 = 4,
		Option_UseDisplayAreaSettings = 8
	};

	/* the heap the framework's image decoders allocate from */
	memory::HeapAllocator *GetDecodeHeap()
	{
		return m_decode_heap;
	}

	/* what the framework is made with; the defaults read the system's settings */
	class InitParam {
	public:
		InitParam();

		uint32_t display_list_size;
		uint32_t parameter_buffer_size;
		uint32_t parameter_buffer_location;
		uint32_t surface_pool_size;
		uint32_t graph_heap_size_on_main_memory;
		uint32_t graph_heap_size_on_video_memory;
		uint32_t text_surface_pool_size;
		void *surf_dev_mem_addr;
		uint32_t surf_dev_mem_size;
		void *mem_pvf_japanese_addr;
		uint32_t mem_pvf_japanese_size;
		void *mem_pvf_latin_addr;
		uint32_t mem_pvf_latin_size;
		void *mem_pvf_hangul_addr;
		uint32_t mem_pvf_hangul_size;
		void *mem_pvf_chinese_addr;
		uint32_t mem_pvf_chinese_size;
#ifndef PAF_BUILD_2014
		/* the ARIB music symbols font (names ours, after FontRasterizerPvf's use; were
		   ScePaf-RE's path_pvf_japanese and path_pvf_latin) */
		void *mem_pvf_arib_addr;
		uint32_t mem_pvf_arib_size;
#endif
		/* the emoji font already in memory, the text system's in place of its file (names ours) */
		void *mem_emoji_font_addr;
		uint32_t mem_emoji_font_size;
#ifndef PAF_BUILD_2014
		uint32_t pvf_option;
#endif
		uint32_t pvf_heap_size;
		uint32_t decode_heap_size;
		uint32_t plugin_heap_size;
		/* the ImageMode */
		int32_t image_mode;
		uint32_t screen_width;
		uint32_t screen_height;
		int32_t mode;
		uint32_t option;
		/* the Locale */
		int32_t locale;
		uint32_t enter_button_assign;
#ifdef PAF_BUILD_2014
		ui::SceneResolution *env_param;
		int32_t env_param_num;
		int32_t resolution_id;
		void *edit_listener;
		void *web_edit_listener;
		void *message_dialog_listener;
		void *webview_listener;
		uint32_t sound_mode;
#else
		bool allow_button_control;
		bool show_focus;
		bool ext_control;
		bool reserved;
		ui::Resolution *env_param;
		int32_t screen_orientation_mode;
		/* the text style SystemParam keeps, TEXT_STYLE_UNSET for its own */
		int32_t text_style;
		/* the listeners wutil hands out, in its order */
		void *edit_listener;
		void *web_edit_listener;
		void *message_dialog_listener;
		void *listener_A55215E5;
		void *webview_listener;
		void *listener_E638AA1F;
		/* the sound::Output::Mode */
		uint32_t sound_mode;
		/* handed to the Environment */
		bool env_option;
#endif
	};

	enum {
		TEXT_STYLE_UNSET = 0x80
	};

	/* the common resource, when it is not vs0:data/external/common/common_resource.rco */
	class CommonResourceInitParam {
	public:
		CommonResourceInitParam();

		string resource_file;
		uint8_t *resource_data;
		uint32_t resource_data_size;
		uint32_t private_heap_size;
		memory::HeapAllocator *private_heap;
		graph::SurfacePool *surface_pool;
		int32_t draw_priority;
	};

	Framework(const InitParam &init_param);

	static void SampleInit(InitParam *init_param);

	int32_t GetMode();
	bool IsShutdownDone();
	bool IsShutdownRequested() const { return m_shutdown_requested; }
	void RequestShutdown();
	~Framework();
	int32_t Run();
	void Update(void *param);
	graph::SurfacePool *GetSurfacePool() const;
	void SetLocale(Locale locale);
	Locale GetLocale() const { return static_cast<Locale>(m_locale); }	/* inline: SceShell reads Framework+92 itself */
	void LoadCommonResourceSync(LoadCRFinishCallback callback);
	void LoadCommonResourceAsync(LoadCRFinishCallback callback);
	void LoadCommonResourceSync(CommonResourceInitParam &param, LoadCRFinishCallback callback);
	void LoadCommonResourceAsync(CommonResourceInitParam &param, LoadCRFinishCallback callback);
	void UnLoadCommonResourceAsync(UnloadCRFinishCallback callback);
	/* L"" without the common resource */
	const wchar_t *GetCommonString(const IDParam &id) const;
#ifdef PAF_BUILD_2014
	inline __attribute__((always_inline)) intrusive_ptr<graph::Surface> GetCommonTexture(
		const IDParam &id)
	{
		if (m_common_resource_plugin != NULL)
			return m_common_resource_plugin->GetTexture(id);
		return intrusive_ptr<graph::Surface>();
	}
#else
	intrusive_ptr<graph::Surface> GetCommonTexture(const IDParam &id);
#endif
	int32_t GetCommonResourceStyles(const char *name, vector<string> *styles);
	int32_t GetCommonResourceTextures(vector<string> *textures);
	int32_t GetCommonResourceLocale() const;
	int32_t SetCommonResourceLocale(Locale locale);
	/* the common sounds, numbered from 1 */
	int32_t InitCommonSE();
	int32_t PlayCommonSE(int32_t no, float vol, bool ignore_init);
	int32_t StopCommonSE(int32_t no);
	/* Mode_ApplicationC only: the frame buffer shared or off screen */
	int32_t SetMode(uint32_t mode);
	int32_t GetMode_ApplicationC();

	/* what a plugin load job carries from its request to its finish */
	class ConstructPluginData {
	public:
		Framework *framework;
		Plugin *plugin;
		Plugin::InitParam *init_param;
		Plugin::LoadFinishCallback finish_callback;
		int32_t option;
	};

	/* what a plugin unload job carries: the plugin, or its name */
	class DestructPluginData {
	public:
		Framework *framework;
		Plugin *plugin;
		string name;
		Plugin::UnloadFinishCallback finish_callback;
		int32_t option;
	};

	void LoadFinishedAction(ConstructPluginData *data);
	__declspec(dllexport) void LoadRunAction(ConstructPluginData *data);
	__declspec(dllexport) void LoadInitAction(int32_t option);
	/* Plugin::LoadSync: the load job's steps on the calling thread */
	void LoadPluginSync(const Plugin::InitParam &param, Plugin::LoadFinishCallback finish,
			    int32_t option);
	void RequestLoadPlugin(const Plugin::InitParam &param, Plugin::LoadFinishCallback finish,
			       int32_t option);
	/* NULL also for a plugin being unloaded, unless include_unloading */
	Plugin *FindPlugin(const char *name, bool include_unloading);
	__declspec(dllexport) void UnloadInitAction(Plugin *plugin, const char *name, int32_t option);
	/* plugin when it is in the list */
	Plugin *FindPlugin(Plugin *plugin, bool include_unloading);
	/* either the plugin or its name */
	int32_t RequestUnloadPlugin(Plugin *plugin, const char *name,
				    Plugin::UnloadFinishCallback finish, int32_t option);
	void SetLocaleAllPlugin(Locale locale);
	void UnloadRunAction(DestructPluginData *data);
	void UnloadFinishedAction(DestructPluginData *data);

	static Framework *Instance();
	ui::Environment *GetEnvironmentInstance();
	sound::Output *GetSoundInstance();

	/* the plugin of the common resource (inline in its callers; name ours) */
	Plugin *GetCommonResourcePlugin() const
	{
		return m_common_resource_plugin;
	}

	/* the common resource's load finish: its sounds, and the common hooks */
	static void CRLoadFinishCallback(Plugin *plugin);

	static Framework *framework;

private:
	friend class Plugin;
	friend class TemplateCache;
#ifdef PAF_BUILD_2014
	friend int32_t (::ScePafToplevel_85EF6EC0)(const char *buffer1, uint32_t size1,
						    const char *buffer2, uint32_t size2,
						    int32_t samplerate, bool ignore_init,
						    void *data);
#else
	friend int32_t (::ScePafToplevel_85EF6EC0)(const char *buffer1, uint32_t size1,
						    const char *buffer2, uint32_t size2,
						    int32_t samplerate, float vol, bool ignore_init,
						    void *data);
#endif
	friend int32_t (::ScePafToplevel_1EEFAECD)(Framework *framework, bool **done);
	friend void (::ScePafToplevel_C9C02705)(void *userdata);
	friend int32_t (::ScePafToplevel_1AB2DB65)(Plugin *plugin, const IDParam &id, IDParam *alias);
	friend int32_t (::ScePafToplevel_DA3D4AF0)(Plugin *plugin, const IDParam &id,
						    ui::WidgetSoundParam::Sound **sounds,
						    uint32_t *num);
	friend void (::ScePafToplevel_2E1F0393)(Plugin *plugin, const cxml::Element &elm,
						 ui::Widget *widget, const IDParam &id);
	friend void (::ScePafToplevel_3B003F16)(Plugin *plugin, string *id, uint32_t idhash,
						 bool with_common);
	friend int32_t (::ScePafToplevel_95CF05AC)(Framework *framework, const IDParam &id,
						    const char **buffer1, uint32_t *size1,
						    const char **buffer2, uint32_t *size2,
						    int32_t *samplerate, uint32_t *type);
	friend int32_t (::ScePafToplevel_C04E8309)(Framework *framework, const IDParam &id,
						    ui::WidgetSoundParam::Sound **sounds,
						    uint32_t *num);
	friend ui::Widget *(::ScePafToplevel_E37EC9D8)(ui::Widget *parent, const char *type,
						     const IDParam &id, const IDParam &style,
						     void *data);
	friend int32_t PowerCallback(int32_t notify_id, int32_t notify_count, int32_t power_info,
				     void *common);

	static void JobInit();

	/* the common resource's hooks: its templates, strings and textures */
	static int32_t CommonTemplateOpen(ui::Widget *parent, const IDParam &id);
	static const wchar_t *CommonString(const IDParam &id);
	static intrusive_ptr<graph::Surface> CommonTexture(const IDParam &id);
	/* UnloadRunAction's step on the main thread */
	static int32_t UnloadPreactionCall(void *data);

	int32_t UnloadPreaction(Plugin *plugin);
	/* the common resource's surface pool, in shared memory or video memory */
	void CreateCommonResourceSurfacePool();

	uint32_t m_run_loop_count;
	vector<Plugin *> m_plugin_list;
	Plugin *m_active_plugin;
	int32_t m_loading_plugin_count;
	Plugin *m_common_resource_plugin;
	LoadCRFinishCallback m_load_finish_callback;
	UnloadCRFinishCallback m_unload_finish_callback;
#ifndef PAF_BUILD_2014
	ShutdownCallback m_shutdown_callback;
	void *m_shutdown_callback_data;
	bool m_job_ready;
#endif
	memory::HeapAllocator *m_decode_heap;
	bool m_decode_heap_created;
	memory::HeapAllocator *m_plugin_heap;
	bool m_plugin_heap_created;
	void *m_surface_pool_addr;
	graph::SurfacePool *m_surface_pool;
	ui::Environment *m_env;
	ui::Screen *m_scr;
	int32_t m_mode;
	uint32_t m_option;
	int32_t m_locale;
	thread::Mutex *m_update_mutex;
	thread::Cond *m_update_cond;
	thread::RWLock *m_list_lock;
	sound::Output *m_sound_output;
	bool m_shutdown_requested;
	SceUID m_power_cb_id;
#ifndef PAF_BUILD_2014
	ui::Resolution *m_env_param;
#endif
};

}

#endif
