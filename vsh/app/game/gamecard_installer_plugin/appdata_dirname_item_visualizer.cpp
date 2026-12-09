/*
 * SceGameCardInstallerPlugin: appdata_dirname_item_visualizer, the item of one of the card's
 * applications, and the factory of the items (0x81006590..0x810077F4).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <appmgr.h>
#include <regmgr/regmgr.h>
#include <std/new>
#include <std/string.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <common/char_encoding.h>
#include <file/localfile.h>
#include <file/openurl.h>
#include <graphics/surface/surface.h>
#include <timer/timer.h>
#include <plugin.h>
#include <widget/w_appicon_simple.h>
#include <widget/w_image_button.h>
#include <widget/w_list_item.h>
#include "../../shell/src/livespace_db/livespace_db_internal.h"
#include "../../shell/src/livespace_db/lsdb_keys.h"
#include "appdata_dirname.h"
#include "gamecard_installer_sfo.h"

using namespace paf;

extern "C" {
/* nonzero when the database has the application */
int SceLsdb_9B5ABE3E(AppInfoQClient *client, const paf::string *titleId);
}

#define WIDGET_ID_ICON			0xB88BCE53u
#define TEXTURE_ID_DEFAULT_ICON		0x264C5084u

#define ICON_FADE_TIME			400.0f
#define LONG_PRESS_SCROLL_TIME		500

static const char s_typeName[] = "appdata_dirname_item_visualizer";

/* the item's template and the widget made from it */
static const char s_templateId[] = "template_listitem";
static const char s_itemId[] = "listitem_target_application";

/* the size of an item */
static math::v4 s_itemSize(80.0f, 80.0f, 80.0f, 80.0f);

/* the widget of the parent with the ID, when it is of the type */
#define FIND_WIDGET_BY_HASH(parent, type, id)						\
	((parent)->FindChild(IDParam(id), 0) != NULL &&					\
	 (parent)->FindChild(IDParam(id), 0)->IsInherit(type::TypeName()) ?		\
	 (type *)(parent)->FindChild(IDParam(id), 0) : NULL)

static inline ui::Widget *FindWidget(ui::Widget *parent, const char *id)
{
	return parent->FindChild(IDParam(id), 0);
}

/* a UTF-8 string as the UTF-16 a widget takes */
static inline wstring ToWString(const string &text)
{
	wstring wtext;

	common::Utf8ToUtf16(text, &wtext, 8);
	return wtext;
}

#define FIND_WIDGET(parent, type, id)							\
	(FindWidget((parent), (id)) != NULL &&						\
	 FindWidget((parent), (id))->IsInherit(type::TypeName()) ?			\
	 (type *)FindWidget((parent), (id)) : NULL)

/* reads an application's title, and whether the system knows the application */
class Job_GetAppInfo : public common::SlotJobItem {
public:
	Job_GetAppInfo(Plugin *plugin, const char *path, const char *name, SceInt32 language)
		: common::SlotJobItem("Job_GetAppInfo", NULL), m_plugin(plugin), m_path(path),
		  m_name(name), m_language(language), m_installed(0), m_result(0)
	{
	}

	virtual ~Job_GetAppInfo()
	{
	}

	/* the title of the application mounted there, in the system language or the default */
	int ReadTitle(const char *mountPoint)
	{
		int ret;
		{
			string path = string(mountPoint) + "/" + "sce_sys/param.sfo";
			GameCardSfoFile sfo;

			sce_paf_memset(&sfo, 0, sizeof(sfo));
			ret = gameCardSfoOpen(path.c_str(), &sfo, false);
			if (ret < 0) {
				sceAppMgrUmount(mountPoint);
				return ret;
			}

			const char *title = NULL;
			SceSize len = 0;
			SceSize maxLen = 0;

			ret = gameCardSfoGetParam(&sfo, gameCardSfoTitleKey(m_language),
						  (const void **)&title, &len, &maxLen);
			if (ret < 0)
				ret = gameCardSfoGetParam(&sfo, gameCardSfoTitleKey(-1),
							  (const void **)&title, &len, &maxLen);
			if (ret >= 0)
				m_title = string(title);

			int closeRet = gameCardSfoClose(&sfo);

			if (closeRet >= 0)
				ret = 0;
			else if (ret >= 0)
				ret = closeRet;
		}
		sceAppMgrUmount(mountPoint);
		return ret;
	}

	/* whether the system's database has the application */
	void CheckInstalled(const char *name)
	{
		AppInfoQClient client;

		SceLsdb_A6D8772C(&client);
		if (SceLsdb_E90B81CD(&client) == 0)
			m_installed = SceLsdb_9B5ABE3E(&client, &string(name));
		SceLsdb_E2101B03(&client);
	}

	virtual int Run()
	{
		CheckInstalled(m_name.c_str());

		char mountPoint[16];

		sce_paf_memset(mountPoint, 0, sizeof(mountPoint));

		int ret = gameCardInstallerMountGameData(m_path.c_str(), m_name.c_str(), mountPoint);

		if (ret >= 0)
			ret = ReadTitle(mountPoint);
		m_result = ret;
		return ret;
	}

	Plugin *m_plugin;	/* +0x20 */
	string m_path;		/* +0x24 */
	string m_name;		/* +0x30 */
	SceInt32 m_language;	/* +0x3C */
	string m_title;		/* +0x40 */
	SceUInt8 m_installed;	/* +0x4C: nonzero when the system knows the application */
	SceInt32 m_result;	/* +0x50 */
};

/* an icon file decoded into a surface of the plugin's pool */
static inline int gameCardLoadIconFile(Plugin *plugin, const char *path,
				       intrusive_ptr<graph::Surface> *icon)
{
	OpenUrl url;
	int ret = url.RegisterOpenFunc(LocalFile::OpenUrl);

	if (ret < 0)
		return ret;

	common::SharedPtr<File> file = url.Open(path, SCE_O_RDONLY, 0, &ret);

	if (ret < 0) {
		url.UnregisterOpenFunc(LocalFile::OpenUrl);
		return ret;
	}

	graph::Surface::LoadOption option;

	option.decode_heap = plugin->m_private_heap;
	option.data_load_heap = plugin->m_private_heap;
	option.direct_load = true;
	*icon = graph::Surface::Load(plugin->m_surface_pool, file, &option);
	if (icon->get() == NULL) {
		url.UnregisterOpenFunc(LocalFile::OpenUrl);
		return option.error;
	}
	ret = url.UnregisterOpenFunc(LocalFile::OpenUrl);
	if (ret < 0)
		return ret;
	return 0;
}

/* decodes an application's icon */
class Job_IconDecode : public common::SlotJobItem {
public:
	Job_IconDecode(Plugin *plugin, const string &path, const string &name)
		: common::SlotJobItem("Job_IconDecode", NULL), m_path(path), m_name(name),
		  m_plugin(plugin), m_result(0)
	{
	}

	virtual ~Job_IconDecode()
	{
	}

	virtual int Run()
	{
		char mountPoint[16];

		sce_paf_memset(mountPoint, 0, sizeof(mountPoint));

		int ret = gameCardInstallerMountGameData(m_path.c_str(), m_name.c_str(), mountPoint);

		if (ret < 0) {
			m_result = ret;
			return ret;
		}

		string path = string(mountPoint) + "/" + "sce_sys/icon0.png";

		ret = gameCardLoadIconFile(m_plugin, path.c_str(), &m_icon);
		sceAppMgrUmount(mountPoint);
		m_result = ret;
		return ret;
	}

	string m_path;				/* +0x20 */
	string m_name;				/* +0x2C */
	intrusive_ptr<graph::Surface> m_icon;	/* +0x38 */
	Plugin *m_plugin;			/* +0x3C */
	SceInt32 m_result;			/* +0x40 */
};

bool AppdataDirnameItemVisualizer::IsInherit(const char *type) const
{
	if (type == s_typeName)
		return true;
	return filelist::BasicVisualizer::IsInherit(type);
}

const char *AppdataDirnameItemVisualizer::GetTypeName() const
{
	return s_typeName;
}

AppdataDirnameItemVisualizer::AppdataDirnameItemVisualizer(
	ui::Widget *parent, Plugin *plugin, job::JobQueue *jobQueue, const IDParam &templateId,
	const IDParam &itemId, const string &dir, const string &name, SceInt32 index,
	SceInt32 language, LoadedCallback callback, void *callbackArg)
	: filelist::BasicVisualizer(parent, plugin, templateId, itemId), m_buttonSize(0.0f, 0.0f),
	  m_name(name), m_callback(callback), m_callbackArg(callbackArg), m_jobQueue(jobQueue)
{
	m_path = dir + '/' + m_name;

	ui::ListItem *item = GetListItem();

	if (item != NULL) {
		item->SetTexture(m_plugin->GetTexture(IDParam("tex_list_80px")), 0, 0);

		ui::AppIconSimple *icon = FIND_WIDGET_BY_HASH(item, ui::AppIconSimple, WIDGET_ID_ICON);

		if (icon != NULL)
			icon->Hide(0xff, NULL, NULL, 0.0f);

		ui::ImageButton *button = FIND_WIDGET(item, ui::ImageButton, "imgbtn_item_button");

		if (button != NULL) {
			button->Disable(false);
			button->SetTexture(intrusive_ptr<graph::Surface>(), 3, 0);

			graph::DrawObj *obj = button->GetDrawObj(3);

			if (obj != NULL)
				m_buttonSize = math::v2(obj->m_size.getImpl().getXY());
			button->EnableLongPressTextAutoScroll(LONG_PRESS_SCROLL_TIME);
			item->m_text_auto_scroll_target = IDParam("imgbtn_item_button");
		}
	}

	sce_paf_memset(&m_info, 0, sizeof(m_info));
	m_info.index = index;

	m_slots.SetRemovedFunction(OnSlotRemoved, this);

	common::SharedPtr<job::JobItem> job(
		new Job_GetAppInfo(m_plugin, m_path.c_str(), m_name.c_str(), language));

	m_slots.Enqueue(SLOT_APP_INFO, m_jobQueue, job);
}

SceInt32 AppdataDirnameItemVisualizer::GetIcon(intrusive_ptr<graph::Surface> *icon)
{
	*icon = m_icon;
	return 0;
}

void AppdataDirnameItemVisualizer::OnJobDone(uint32_t slot, common::SharedPtr<job::JobItem> item)
{
	switch (slot) {
	case SLOT_APP_INFO: {
		Job_GetAppInfo *info = static_cast<Job_GetAppInfo *>(item.get());

		if (info != NULL) {
			sce_paf_strncpy(m_info.title, info->m_title.c_str(), sizeof(m_info.title));
			m_info.installed = info->m_installed;
			SetTitle(m_info.title);
			if (info->m_result >= 0) {
				m_slots.SetRemovedFunction(OnSlotRemoved, this);

				common::SharedPtr<job::JobItem> job(
					new Job_IconDecode(m_plugin, m_path, info->m_name));

				m_slots.Enqueue(SLOT_ICON, m_jobQueue, job);
			}
		}
		break;
	}
	case SLOT_ICON: {
		Job_IconDecode *decode = static_cast<Job_IconDecode *>(item.get());

		if (decode != NULL) {
			m_icon = decode->m_icon;
			SetIcon();
		}
		break;
	}
	default:
		break;
	}
	if (!m_slots.Contains(SLOT_APP_INFO) && !m_slots.Contains(SLOT_ICON) && m_callback != NULL)
		m_callback(this, m_callbackArg);
}

void AppdataDirnameItemVisualizer::OnSlotRemoved(uint32_t slot,
						 common::SharedPtr<job::JobItem> item,
						 void *userdata)
{
	if (!item->IsCanceled())
		static_cast<AppdataDirnameItemVisualizer *>(userdata)->OnJobDone(slot, item);
}

void AppdataDirnameItemVisualizer::SetTitle(const char *title)
{
	ui::ListItem *item = GetListItem();

	if (item != NULL) {
		ui::Widget *button = FindWidget(item, "imgbtn_item_button");

		if (button != NULL) {
			string text(title);

			/* the title on one line */
			for (int i = 0; text.c_str()[i] != '\0'; i++) {
				if (text.c_str()[i] == '\n')
					text[i] = ' ';
			}
			button->SetString(ToWString(text));
			if (!m_info.installed) {
				ui::ButtonBase *enabled = static_cast<ui::ButtonBase *>(
					FindWidget(item, "imgbtn_item_button"));

				if (enabled != NULL)
					enabled->Enable(false);
			}
		}
	}
}

void AppdataDirnameItemVisualizer::SetIcon()
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;

	ui::AppIconSimple *icon = FIND_WIDGET_BY_HASH(item, ui::AppIconSimple, WIDGET_ID_ICON);

	if (icon == NULL)
		return;

	icon->Hide(0xff, NULL, NULL, 0.0f);
	if (m_icon.get() != NULL)
		static_cast<ui::Widget *>(icon)->SetTexture(m_icon);
	else
		static_cast<ui::Widget *>(icon)->SetTexture(
			m_plugin->GetTexture(IDParam(TEXTURE_ID_DEFAULT_ICON)));
	icon->Show(0xff, new Timer(ICON_FADE_TIME), NULL, 0.0f);
}

void AppdataDirnameItemVisualizer::Stop()
{
	m_slots.CancelAll();
	filelist::BasicVisualizer::Stop();
}

AppdataDirnameItemVisualizerFactory::AppdataDirnameItemVisualizerFactory(
	const AppdataDirnameVisualizerParam &param)
	: m_param(param), m_language(-1)
{
	if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &m_language) < 0)
		m_language = -1;
}

intrusive_ptr<ui::filelist::Visualizer> AppdataDirnameItemVisualizerFactory::Create(
	ui::Widget *parent, const string &dir, const string &name, SceInt32 index)
{
	intrusive_ptr<ui::filelist::Visualizer> visualizer(new AppdataDirnameItemVisualizer(
		parent, m_param.plugin, m_param.jobQueue, m_param.templateId, m_param.itemId, dir,
		name, index, m_language, m_param.loaded, m_param.loadedArg));

	if (visualizer.get() != NULL && m_param.created != NULL)
		m_param.created(static_cast<AppdataDirnameItemVisualizer *>(visualizer.get()),
				m_param.createdArg);
	return visualizer;
}

math::v4 AppdataDirnameItemVisualizerFactory::GetVisualSize()
{
	return m_param.size;
}

AppdataDirnameVisualizerParam::AppdataDirnameVisualizerParam(
	Plugin *plugin, job::JobQueue *jobQueue, CreatedCallback created, void *createdArg,
	AppdataDirnameItemVisualizer::LoadedCallback loaded, void *loadedArg)
	: plugin(plugin), templateId(s_templateId), itemId(s_itemId),
	  size(s_itemSize), reserved(0), created(created), loaded(loaded), jobQueue(jobQueue),
	  createdArg(createdArg), loadedArg(loadedArg)
{
	templateId.SetID("template_listitem");
}
